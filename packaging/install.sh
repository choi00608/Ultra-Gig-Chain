#!/bin/bash
# Ultra Gig Chain end-user installer. macOS Bash 3.2; no Python, Homebrew or build tools.
set -euo pipefail
umask 022

fail() { printf 'Ultra Gig Chain: %s\n' "$*" >&2; exit 1; }
usage() {
    cat <<'HELP'
Install or update AU, VST3 and Ultra Gig Chain.app together (macOS 12+, no sudo).

  bash install.sh --archive /path/UltraGigChain-VERSION-macOS-Universal.zip
  bash install.sh                         # Latest choi00608/Ultra-Gig-Chain release
  bash install.sh --repo OWNER/REPOSITORY
  bash install.sh --repo OWNER/REPOSITORY --version 1.0.0

Options:
  --archive FILE        Offline release archive; SHA256SUMS.txt must be beside it
  --checksum-file FILE Use this checksum file for an offline archive
  --repo OWNER/REPO    Public GitHub repository; saved for subsequent updates
  --version VERSION   A specific vVERSION release instead of latest
  --check             Verify the release and show destinations without installing
  --allow-downgrade   Explicitly allow replacing a newer installed version
  --user-root DIR     Install into this existing user folder (default: your home)
  --help              Show this help

Online updates require a published GitHub Release with the archive and SHA256SUMS.txt.
Settings and presets are kept. Reopen the app and DAW after updating.
HELP
}
valid_version() { [[ "$1" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; }
valid_repo() { [[ "$1" =~ ^[A-Za-z0-9][A-Za-z0-9-]*/[A-Za-z0-9][A-Za-z0-9_.-]*$ ]]; }
plist() { /usr/libexec/PlistBuddy -c "Print :$2" "$1" 2>/dev/null; }
is_newer() {
    /usr/bin/awk -v a="$1" -v b="$2" 'BEGIN {split(a,x,".");split(b,y,".");for(i=1;i<=3;i++){if(x[i]+0>y[i]+0)exit 0;if(x[i]+0<y[i]+0)exit 1}exit 1}'
}
fetch() {
    /usr/bin/curl -q --fail --location --silent --show-error --retry 2 \
        --connect-timeout 20 --max-time 600 --proto '=https' --proto-redir '=https' \
        --output "$2" "$1" || fail "Download failed. Check the repository, published release and network: $1"
}

archive=''; checksums=''; repository=''; requested_version=''; check_only=0; allow_downgrade=0
user_root="$HOME"
while [ "$#" -gt 0 ]; do
    case "$1" in
        --archive|--checksum-file|--repo|--version|--user-root)
            [ "$#" -ge 2 ] && [ -n "$2" ] || fail "Missing value for $1"
            case "$1" in
                --archive) archive="$2";; --checksum-file) checksums="$2";; --repo) repository="$2";;
                --version) requested_version="$2";; --user-root) user_root="$2";;
            esac
            shift 2;;
        --check) check_only=1; shift;;
        --allow-downgrade) allow_downgrade=1; shift;;
        --help|-h) usage; exit 0;;
        *) fail "Unknown option: $1 (use --help)";;
    esac
done
[ "$(/usr/bin/uname -s)" = Darwin ] || fail 'This release is for macOS.'
[ "$EUID" -ne 0 ] || fail 'Run as your normal user, without sudo.'
os_version=$(/usr/bin/sw_vers -productVersion)
[ "${os_version%%.*}" -ge 12 ] || fail 'macOS 12 or newer is required.'
[ -d "$user_root" ] || fail 'The --user-root folder must already exist.'
user_root=$(cd "$user_root" && pwd -P)
[ "$user_root" != / ] || fail 'The filesystem root is not a user folder.'
[ -z "$requested_version" ] || valid_version "$requested_version" || fail 'Use a numeric version such as 1.0.0.'
state_dir="$user_root/Library/Application Support/UltraGigChain/Installer"
if [ -z "$repository" ] && [ -f "$state_dir/state.plist" ]; then
    repository=$(plist "$state_dir/state.plist" Repository || true)
fi
[ -n "$repository" ] || repository=choi00608/Ultra-Gig-Chain
valid_repo "$repository" || fail 'Use --repo OWNER/REPOSITORY.'
[ -n "$archive" ] || [ -z "$checksums" ] || fail '--checksum-file is for offline archives only.'

work=$(/usr/bin/mktemp -d "${TMPDIR:-/tmp}/ultragigchain-install.XXXXXX")
stages=(); destinations=(); installing=(); lock_owned=0; committed=0
lock_dir="$user_root/Library/Application Support/UltraGigChain/.install-lock"
cleanup() {
    result=$?; trap - EXIT INT TERM; set +e
    for ((i=${#stages[@]}-1; i>=0; i--)); do
        preserve=0
        if [ "$committed" -eq 0 ]; then
            if [ ! -e "${stages[$i]}/new" ] && [ -e "${destinations[$i]}" ] && [ "${installing[$i]}" -eq 1 ]; then
                /bin/mv "${destinations[$i]}" "${stages[$i]}/rejected" || preserve=1
            fi
            if [ -e "${stages[$i]}/previous" ] && [ "$preserve" -eq 0 ]; then
                /bin/mv "${stages[$i]}/previous" "${destinations[$i]}" || preserve=1
            fi
        fi
        if [ "$preserve" -eq 0 ]; then
            /bin/rm -rf "${stages[$i]}"
        else
            printf 'Recovery files retained at: %s\n' "${stages[$i]}" >&2
            result=1
        fi
    done
    [ "$lock_owned" -eq 0 ] || /bin/rm -rf "$lock_dir"
    /bin/rm -rf "$work"
    exit "$result"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

if [ -n "$archive" ]; then
    [ -f "$archive" ] || fail "Archive not found: $archive"
    archive=$(cd "$(dirname "$archive")" && printf '%s/%s' "$(pwd -P)" "$(basename "$archive")")
    archive_name=$(basename "$archive")
    [[ "$archive_name" =~ ^UltraGigChain-([0-9]+\.[0-9]+\.[0-9]+)-macOS-Universal\.zip$ ]] || fail 'Unexpected archive name.'
    version="${BASH_REMATCH[1]}"
    [ -z "$requested_version" ] || [ "$requested_version" = "$version" ] || fail 'Archive and requested version differ.'
    [ -n "$checksums" ] || checksums="$(dirname "$archive")/SHA256SUMS.txt"
else
    if [ -n "$requested_version" ]; then
        version="$requested_version"; tag="v$version"
    else
        fetch "https://api.github.com/repos/$repository/releases/latest" "$work/release.json"
        tag=$(/usr/bin/plutil -extract tag_name raw -o - "$work/release.json") || fail 'Invalid GitHub release response.'
        [[ "$tag" = v* ]] || fail 'Release tag must be v followed by a numeric version.'
        version="${tag#v}"
        valid_version "$version" || fail 'Release tag must look like v1.0.0.'
    fi
    archive_name="UltraGigChain-$version-macOS-Universal.zip"
    archive="$work/$archive_name"; checksums="$work/SHA256SUMS.txt"
    base="https://github.com/$repository/releases/download/$tag"
    fetch "$base/SHA256SUMS.txt" "$checksums"
    fetch "$base/$archive_name" "$archive"
fi
[ -f "$checksums" ] || fail "Checksum file not found: $checksums"
expected=$(/usr/bin/awk -v name="$archive_name" 'length($1)==64 && $2==name {count++; hash=$1} END {if(count!=1)exit 1; print hash}' "$checksums") || fail 'Archive must have exactly one SHA-256 entry.'
[[ "$expected" =~ ^[0-9a-fA-F]{64}$ ]] || fail 'Invalid SHA-256 checksum.'
actual=$(/usr/bin/shasum -a 256 "$archive" | /usr/bin/awk '{print $1}')
[ "$(printf '%s' "$expected" | /usr/bin/tr 'A-F' 'a-f')" = "$actual" ] || fail 'Checksum mismatch; no installed files were changed.'

# Inspect paths and entry types before extraction. Our distribution contains no links.
release_root="UltraGigChain-$version-macOS-Universal"
/usr/bin/tar -tf "$archive" > "$work/members" || fail 'Unreadable release archive.'
[ -s "$work/members" ] || fail 'Empty release archive.'
while IFS= read -r member; do
    case "$member" in "$release_root"|"$release_root/"|"$release_root/"*) ;; *) fail 'Archive entry is outside the release folder.';; esac
    case "/${member%/}/" in *'/../'*|*'/./'*|*'//'*) fail 'Unsafe archive path.';; esac
    case "$member" in *'\'*|*$'\r'*) fail 'Unsupported archive path.';; esac
done < "$work/members"
/usr/bin/tar -tvf "$archive" > "$work/types" || fail 'Could not inspect archive types.'
/usr/bin/awk 'substr($0,1,1)!="-" && substr($0,1,1)!="d" {exit 1}' "$work/types" || fail 'Archive links and special files are not supported.'
/bin/mkdir "$work/unpacked"
/usr/bin/tar -xf "$archive" -C "$work/unpacked" --no-same-owner || fail 'Could not extract release.'
payload="$work/unpacked/$release_root"
[ -f "$payload/install.sh" ] || fail 'Release is missing its update tool.'

sources=("$payload/Ultra Gig Chain.component" "$payload/Ultra Gig Chain.vst3" "$payload/Ultra Gig Chain.app")
targets=("$user_root/Library/Audio/Plug-Ins/Components/Ultra Gig Chain.component" "$user_root/Library/Audio/Plug-Ins/VST3/Ultra Gig Chain.vst3" "$user_root/Applications/Ultra Gig Chain.app")
for ((i=0; i<3; i++)); do
    info="${sources[$i]}/Contents/Info.plist"
    [ "$(plist "$info" CFBundleIdentifier)" = audio.ultragigchain.fx ] || fail 'Unexpected bundle identifier.'
    [ "$(plist "$info" CFBundleExecutable)" = 'Ultra Gig Chain' ] || fail 'Unexpected bundle executable.'
    [ "$(plist "$info" CFBundleShortVersionString)" = "$version" ] && [ "$(plist "$info" CFBundleVersion)" = "$version" ] || fail 'Bundle versions do not match.'
    binary="${sources[$i]}/Contents/MacOS/Ultra Gig Chain"
    [ -x "$binary" ] || fail 'Bundle executable is missing or not executable.'
    description=$(/usr/bin/file -b "$binary")
    [[ "$description" = *'Mach-O universal binary'* && "$description" = *arm64* && "$description" = *x86_64* ]] || fail 'A Universal macOS binary is required.'
    /usr/bin/codesign --verify --deep --strict --all-architectures "${sources[$i]}" || fail 'Bundle signature verification failed.'
done
printf 'Verified Ultra Gig Chain %s: AU, VST3, Standalone\n' "$version"
if [ "$check_only" -eq 1 ]; then
    printf 'Destination: %s\n' "${targets[@]}"
    printf 'Verification complete; nothing installed.\n'; exit 0
fi

/bin/mkdir -p "$(dirname "$lock_dir")"
/bin/mkdir "$lock_dir" 2>/dev/null || fail "Another installation is in progress, or a stale lock remains: $lock_dir"
lock_owned=1
printf '%s\n' "$$" > "$lock_dir/pid"
for ((i=0; i<3; i++)); do
    destination="${targets[$i]}"
    [ ! -L "$destination" ] || fail "Refusing to replace a symlink: $destination"
    if [ -e "$destination" ]; then
        [ -d "$destination" ] && [ "$(plist "$destination/Contents/Info.plist" CFBundleIdentifier)" = audio.ultragigchain.fx ] || fail "Destination is not an existing Ultra Gig Chain bundle: $destination"
        previous=$(plist "$destination/Contents/Info.plist" CFBundleShortVersionString)
        valid_version "$previous" || fail 'Installed version is not recognised.'
        if [ "$allow_downgrade" -eq 0 ] && is_newer "$previous" "$version"; then
            fail "Installed $previous is newer than $version. Use --allow-downgrade only if intended."
        fi
    fi
done
# Bundle and updater stages live next to their destination, allowing rename/rollback.
/bin/mkdir "$work/updater"
/bin/cp "$payload/install.sh" "$work/updater/install.sh"
/bin/chmod 755 "$work/updater/install.sh"
cat > "$work/updater/state.plist" <<STATE
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0"><dict><key>Version</key><string>$version</string><key>Repository</key><string>$repository</string></dict></plist>
STATE
sources+=("$work/updater"); targets+=("$state_dir")
for ((i=0; i<4; i++)); do
    destination="${targets[$i]}"
    [ ! -L "$destination" ] || fail "Refusing to replace a symlink: $destination"
    if [ "$i" -eq 3 ] && [ -e "$destination" ]; then
        [ -d "$destination" ] || fail "Invalid installer folder: $destination"
        for entry in "$destination"/* "$destination"/.[!.]* "$destination"/..?*; do
            [ -e "$entry" ] || [ -L "$entry" ] || continue
            case "${entry##*/}" in
                install.sh|state.plist|.DS_Store) [ -f "$entry" ] && [ ! -L "$entry" ] || fail "Invalid installer file: $entry";;
                *) fail "Unrecognised file in installer folder: $entry";;
            esac
        done
    fi
    if [ -d "$destination" ] && /usr/bin/diff -qr "${sources[$i]}" "$destination" >/dev/null 2>&1; then
        printf 'Already current: %s\n' "$destination"; continue
    fi
    parent=$(dirname "$destination"); /bin/mkdir -p "$parent"
    stage=$(/usr/bin/mktemp -d "$parent/.UltraGigChain-stage.XXXXXX")
    index=${#stages[@]}; stages[$index]="$stage"; destinations[$index]="$destination"; installing[$index]=0
    /usr/bin/ditto "${sources[$i]}" "$stage/new"
    if [ "$i" -lt 3 ]; then /usr/bin/codesign --verify --deep --strict --all-architectures "$stage/new"; fi
done
for ((i=0; i<${#stages[@]}; i++)); do
    destination="${destinations[$i]}"; stage="${stages[$i]}"
    if [ -e "$destination" ]; then /bin/mv "$destination" "$stage/previous"; fi
    installing[$i]=1
    /bin/mv "$stage/new" "$destination"
    printf 'Installed: %s\n' "$destination"
done
committed=1
printf '\nUltra Gig Chain %s is installed. Your presets and settings were kept.\n' "$version"
printf 'Reopen Ultra Gig Chain and your DAW. The package installer uses separate system-wide locations.\n'
printf 'Next update: bash "%s/install.sh"\n' "$state_dir"
