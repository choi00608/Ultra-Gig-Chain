# Ultra Gig Chain 설치와 업데이트

macOS 12 이상에서 Apple Silicon과 Intel을 모두 지원하는 Universal 2 빌드입니다. 프로젝트와 편집 중인 Rig를 저장한 뒤 DAW와 앱을 종료하세요. 업데이트할 때도 처음과 같은 설치 방식을 사용하세요.

| 방식 | 설치 범위 | 형식 | 업데이트 |
|---|---|---|---|
| 터미널 | 현재 사용자 | AU, VST3, 앱 모두 | 같은 명령 다시 실행 |
| 패키지 | 모든 사용자, 관리자 인증 필요 | 필요한 형식만 선택 | 새 패키지에서 기존 형식 선택 |
| ZIP 수동 복사 | 현재 사용자 | 필요한 형식만 복사 | 이전 번들 전체 교체 |

[공식 릴리스](https://github.com/choi00608/Ultra-Gig-Chain/releases)의 배포 파일을 사용하세요. **Source code** 압축 파일에는 실행 파일이 없습니다. 번들은 ad-hoc 서명 상태이고 패키지는 미서명입니다. Developer ID 서명과 Apple 공증을 받지 않아 macOS가 차단할 수 있습니다. 출처와 무결성을 확인할 수 없는 파일은 실행하지 마세요.

## 터미널로 설치·업데이트

최신 정식 버전을 설치하거나 업데이트하려면 다음 한 줄을 실행하세요. [설치 스크립트](https://github.com/choi00608/Ultra-Gig-Chain/releases/latest/download/install.sh)를 임시 파일로 내려받고 다운로드가 끝나면 실행합니다. `sudo`, GitHub 로그인, 개발 도구가 필요 없습니다.

```sh
(f=$(mktemp) && trap 'rm -f "$f"' EXIT && curl -qfsSL --proto '=https' --proto-redir '=https' https://github.com/choi00608/Ultra-Gig-Chain/releases/latest/download/install.sh -o "$f" && /bin/bash "$f")
```

설치 도구는 최신 정식 릴리스의 버전을 조회하고 같은 태그의 ZIP과 `SHA256SUMS.txt`를 받습니다. ZIP의 SHA-256, 내부 경로, 세 번들의 ID·버전·아키텍처·서명을 확인합니다. 기존 파일이 동일하면 그대로 두고, 교체 중 오류가 나면 이전 번들을 복구합니다. 설치된 버전이 더 높으면 기본적으로 중단합니다.

한 번 설치한 뒤에는 저장된 도구로도 업데이트할 수 있습니다.

```sh
/bin/bash "$HOME/Library/Application Support/UltraGigChain/Installer/install.sh"
```

- 설치하지 않고 파일과 대상 경로만 확인하려면 명령 끝에 `--check`를 붙이세요.
- 특정 정식 버전을 지정할 때는 `--version 1.0.5`처럼 입력하세요. 의도적으로 이전 버전으로 되돌릴 때만 `--allow-downgrade`를 추가합니다.
- 오프라인 설치는 같은 릴리스의 `install.sh`, `UltraGigChain-1.0.5-macOS-Universal.zip`, `SHA256SUMS.txt`를 한 폴더에 둔 뒤 해당 폴더에서 다음 명령을 실행하세요. ZIP은 원래 이름 그대로 압축 상태로 둡니다.

```sh
/bin/bash install.sh --archive UltraGigChain-1.0.5-macOS-Universal.zip
```

## 패키지로 설치

`UltraGigChain-1.0.5-macOS-Universal-unsigned.pkg`를 열고 설치할 항목을 선택하세요. 기본값은 세 형식 모두입니다. 패키지는 아래 표의 시스템 폴더에 설치하며 사용자 폴더의 이전 설치본은 그대로 남습니다. 기존에 터미널로 설치했다면 사용자 폴더의 복사본도 있는지 먼저 확인하세요.

## ZIP으로 직접 설치

`UltraGigChain-1.0.5-macOS-Universal.zip`을 풀고 Finder에서 **Shift + Command + G**로 아래 사용자 폴더를 엽니다. 폴더가 없으면 만든 뒤 필요한 번들을 통째로 복사하세요.

| 항목 | 사용자 폴더 (터미널·ZIP) | 시스템 폴더 (패키지) |
|---|---|---|
| `Ultra Gig Chain.component` | `~/Library/Audio/Plug-Ins/Components/` | `/Library/Audio/Plug-Ins/Components/` |
| `Ultra Gig Chain.vst3` | `~/Library/Audio/Plug-Ins/VST3/` | `/Library/Audio/Plug-Ins/VST3/` |
| `Ultra Gig Chain.app` | `~/Applications/` | `/Applications/` |

## 내려받은 파일 확인

배포 파일과 같은 릴리스의 `SHA256SUMS.txt`를 한 폴더에 두세요. 해당 폴더에서 아래 명령으로 가진 파일만 확인하고 각 파일 이름 뒤에 `OK`가 표시되는지 확인하세요. 체크섬은 파일 손상 여부를 확인하는 데 쓰입니다. 배포자 서명은 별도로 확인해야 합니다.

```sh
shasum -a 256 -c SHA256SUMS.txt --ignore-missing
```

## 소리 확인하기

- **Logic Pro**에서 오디오 트랙을 만들고 기타가 연결된 입력을 선택합니다. **Audio FX → Audio Units → WhiteSnake Studios → Ultra Gig Chain**을 선택합니다. 제조사명 변경 전 배포본은 **Ultra Gig Chain** 아래에 있습니다. 입력 모니터링을 켜거나 녹음된 DI를 재생합니다. 목록에 없다면 플러그인 관리자의 검색과 검증 결과를 확인합니다.
- **VST3**를 지원하는 DAW에서 사용자 VST3 폴더를 다시 검색한 뒤 오디오 트랙의 이펙트 슬롯에 **Ultra Gig Chain**을 추가합니다. 제조사별로 정렬하면 **WhiteSnake Studios**에서 찾을 수 있습니다.
- **Standalone**은 설치한 앱을 열고 **Options**에서 오디오 인터페이스와 입출력 채널을 지정합니다. 오디오 입력 권한을 허용합니다. 입력 음소거 안내가 나타나면 출력 신호가 입력으로 되돌아오지 않는지 확인한 후 해제합니다.
- 원음이 두 번 들리면 인터페이스의 다이렉트 모니터와 소프트웨어 모니터가 함께 켜져 있는지 확인합니다.

## 중복 설치와 제거

이전 버전을 보관하려면 플러그인 검색 폴더 밖으로 옮긴 뒤 같은 경로에 새 번들을 복사하세요. 사용자 폴더와 시스템 폴더에 같은 형식의 서로 다른 버전이 동시에 설치돼 있으면 DAW가 이전 버전을 선택할 수 있습니다.

제거할 때는 DAW와 앱을 종료한 뒤 위에 표시한 해당 번들만 휴지통으로 옮깁니다. 터미널 업데이트 도구도 제거하려면 `~/Library/Application Support/UltraGigChain/Installer/` 폴더만 함께 지우세요. 별도로 저장한 `.ugc`, `.ugcp`, 원본 IR과 프로젝트 파일은 그대로 두세요.
