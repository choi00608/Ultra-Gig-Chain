#!/usr/bin/env python3
"""Create and verify local ZIP, updater and macOS installer without installing or publishing."""
import hashlib
import plistlib
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
from xml.etree import ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
RELEASE = ROOT / "build/UltraGigChain_artefacts/Release"
BUNDLES = ("AU/Ultra Gig Chain.component", "VST3/Ultra Gig Chain.vst3", "Standalone/Ultra Gig Chain.app")


def run(*args):
    subprocess.run([str(arg) for arg in args], check=True)


def verify_offline_notices(folder):
    index = (folder / "THIRD_PARTY_NOTICES.md").read_text(encoding="utf-8")
    for name in ("LICENSE", "AGPL-3.0.txt", "THIRD-PARTY-LICENSES.txt"):
        if f"]({name})" not in index or not (folder / name).is_file():
            raise ValueError(f"Missing offline licence link or file in {folder}: {name}")
    if "](packaging/licenses/" in index:
        raise ValueError(f"Repository-only licence path in {folder}")


def build_installer(work, verified, version, package):
    formats = [
        ("au", verified / Path(BUNDLES[0]).name, "/Library/Audio/Plug-Ins/Components", "Audio Unit (AU) — Logic Pro / GarageBand"),
        ("vst3", verified / Path(BUNDLES[1]).name, "/Library/Audio/Plug-Ins/VST3", "VST3 — VST3-compatible DAWs"),
        ("app", verified / Path(BUNDLES[2]).name, "/Applications", "Ultra Gig Chain.app — Standalone"),
    ]
    packages = work / "packages"
    packages.mkdir()
    for key, bundle, directory, _ in formats:
        payload = work / key
        payload.mkdir()
        run("/usr/bin/ditto", "--noextattr", "--norsrc", bundle, payload / bundle.name)
        run("/usr/bin/codesign", "--verify", "--deep", "--strict", "--all-architectures", payload / bundle.name)
        components = work / f"{key}-components.plist"
        with components.open("wb") as stream:
            plistlib.dump([{
                "RootRelativeBundlePath": bundle.name,
                "BundleIsRelocatable": False,
                "BundleIsVersionChecked": True,
                "BundleHasStrictIdentifier": True,
                "BundleOverwriteAction": "upgrade",
            }], stream)
        run("/usr/bin/pkgbuild", "--root", payload,
            "--component-plist", components,
            "--identifier", f"audio.ultragigchain.pkg.{key}", "--version", version,
            "--install-location", directory,
            "--ownership", "recommended", packages / f"{key}.pkg")
    distribution = ET.Element("installer-gui-script", {"minSpecVersion": "2"})
    ET.SubElement(distribution, "title").text = f"Ultra Gig Chain {version}"
    ET.SubElement(distribution, "options", {
        "customize": "always", "require-scripts": "false", "hostArchitectures": "arm64,x86_64"})
    ET.SubElement(distribution, "domains", {
        "enable_localSystem": "true", "enable_currentUserHome": "false", "enable_anywhere": "false"})
    ET.SubElement(distribution, "welcome", {"file": "welcome.html", "mime-type": "text/html"})
    ET.SubElement(distribution, "readme", {"file": "readme.html", "mime-type": "text/html"})
    ET.SubElement(distribution, "conclusion", {"file": "conclusion.html", "mime-type": "text/html"})
    volume = ET.SubElement(distribution, "volume-check")
    ET.SubElement(ET.SubElement(volume, "allowed-os-versions"), "os-version", {"min": "12.0"})
    outline = ET.SubElement(distribution, "choices-outline")
    for key, _, directory, title in formats:
        ET.SubElement(outline, "line", {"choice": key})
        choice = ET.SubElement(distribution, "choice", {
            "id": key, "title": title, "start_selected": "true",
            "description": f"Universal (Apple Silicon + Intel) • {directory}"})
        ET.SubElement(choice, "pkg-ref", {"id": f"audio.ultragigchain.pkg.{key}"})
        ET.SubElement(distribution, "pkg-ref", {
            "id": f"audio.ultragigchain.pkg.{key}", "version": version, "onConclusion": "none"}).text = f"{key}.pkg"
    xml = work / "Distribution.xml"
    ET.indent(distribution)
    ET.ElementTree(distribution).write(xml, encoding="utf-8", xml_declaration=True)
    run("/usr/bin/productbuild", "--distribution", xml,
        "--resources", ROOT / "packaging/resources", "--package-path", packages, package)
    run(sys.executable, ROOT / "packaging/verify_installer.py", package)


def main():
    version = re.search(r"project\(UltraGigChain VERSION (\d+\.\d+\.\d+)", (ROOT / "CMakeLists.txt").read_text())[1]
    subprocess.run([sys.executable, ROOT / "scripts/build.py", "--verify-only"], check=True)
    name = f"UltraGigChain-{version}-macOS-Universal"
    output = ROOT / "dist"
    output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        archive = Path(temp) / (name + ".zip")
        updater = Path(temp) / "install.sh"
        shutil.copyfile(ROOT / "packaging/install.sh", updater)
        updater.chmod(0o755)
        run("/bin/bash", "-n", updater)
        with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as z:
            for item in BUNDLES:
                bundle = RELEASE / item
                info = plistlib.loads((bundle / "Contents/Info.plist").read_bytes())
                if info["CFBundleVersion"] != version or info["CFBundleShortVersionString"] != version:
                    raise ValueError(f"Rebuild {item} for {version}")
                for path in sorted(bundle.rglob("*")):
                    if path.is_symlink():
                        raise ValueError(f"Unexpected symbolic link: {path}")
                    if path.is_file() and path.name != ".DS_Store":
                        z.write(path, Path(name) / path.relative_to(bundle.parent))
            z.write(updater, Path(name) / updater.name)
            z.write(ROOT / "docs/installation.md", Path(name) / "installation.md")
            # Reuse the verified bundle index and its sibling licence files.
            resources = RELEASE / BUNDLES[0] / "Contents/Resources"
            for item in ("LICENSE", "THIRD_PARTY_NOTICES.md", "THIRD-PARTY-LICENSES.txt", "AGPL-3.0.txt"):
                z.write(resources / item, Path(name) / item)
        unpacked = Path(temp) / "check"
        subprocess.run(["/usr/bin/ditto", "-x", "-k", archive, unpacked], check=True)
        verify_offline_notices(unpacked / name)
        for item in BUNDLES:
            bundle = unpacked / name / Path(item).name
            verify_offline_notices(bundle / "Contents/Resources")
            subprocess.run(["codesign", "--verify", "--deep", "--strict", bundle], check=True)
            subprocess.run(["diff", "-qr", "-x", ".DS_Store", RELEASE / item, bundle], check=True)
        package = Path(temp) / (name + "-unsigned.pkg")
        build_installer(Path(temp), unpacked / name, version, package)
        products = (archive, package, updater)
        checksum = Path(temp) / "SHA256SUMS.txt"
        checksum.write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in products))
        run("/bin/bash", updater, "--archive", archive, "--check")
        for product in (*products, checksum):
            print(product.replace(output / product.name))


if __name__ == "__main__":
    main()
