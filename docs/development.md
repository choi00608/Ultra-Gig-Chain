# 빌드와 검증

[프로젝트 소개](../README.md) · [사용 설명서](user-guide.md) · [버전 기록](../CHANGELOG.md)

## 준비물

- macOS와 macOS SDK를 포함한 Xcode 개발 도구
- CMake 3.22 이상, C++17과 C++20을 지원하는 Apple Clang
- Python 3.12 이상 권장. 빌드 스크립트는 표준 라이브러리만 사용합니다. Python의 `tarfile`에서 `filter='data'`를 지원해야 합니다.
- 첫 빌드 시 [JUCE 9.0.5와 NAM 의존성](../THIRD_PARTY_NOTICES.md) 소스 아카이브를 받을 수 있는 네트워크 연결

## 세 형식 빌드

프로젝트 최상위 폴더에서 실행합니다.

```sh
python3 scripts/build.py
```

CMake가 PATH에 없다면 `--cmake /path/to/cmake`로 실행 파일을 지정합니다. 동시 컴파일 수는 `--jobs 4`처럼 조정할 수 있습니다. 기본값은 6입니다.

스크립트는 `vendor/JUCE-9.0.5/`가 없을 때 고정된 아카이브를 받고 SHA-256을 확인한 뒤 압축을 풉니다. 오프라인에서는 같은 버전의 검증된 소스를 이 경로에 미리 두세요. 기존 폴더를 재사용할 때는 다시 다운로드하거나 해시를 검사하지 않습니다.

[cmake/NAM.cmake](../cmake/NAM.cmake)는 NeuralAmpModelerCore 0.6.2와 고정된 Eigen 소스가 없으면 SHA-256을 검사한 뒤 `vendor/` 아래에 풉니다. UGC는 C++17을 유지하고 NAM 런타임과 어댑터만 C++20으로 컴파일합니다. 공식 예제 모델은 자동 검사에만 사용합니다.

[프로젝트 설정](../CMakeLists.txt)에서 버전, macOS 12.0 배포 대상과 Universal 2 아키텍처를 지정합니다. AU, VST3, Standalone은 [공통 소스](../Source)를 사용합니다. Drive의 LP·HP 설정은 [presets](../presets)에서 빌드할 때 포함됩니다.

빌드가 끝나면 기본 DSP·상태·편집기 검사, 두 아키텍처 확인, ad-hoc 코드 서명 검증이 이어집니다. 결과는 `build/UltraGigChain_artefacts/Release/`의 `AU`, `VST3`, `Standalone` 폴더에 생성됩니다.

## 로컬 검사와 설치

```sh
python3 scripts/build.py --verify-only
ctest --test-dir build -C Release --output-on-failure
python3 tests/check_notices.py
```

첫 명령은 기존 산출물의 빌드 시점, 아키텍처와 서명을 확인합니다. CTest는 기본 검사와 별도 NAM·컨볼루션 검사를 실행합니다. CTest가 PATH에 없으면 CMake와 같은 폴더의 `ctest`를 지정합니다.

설치할 때만 다음 명령을 실행합니다. 작업 중인 DAW를 닫고 진행하세요.

```sh
python3 scripts/build.py --verify-only --install
```

[사용자 설치 폴더](installation.md)에서 세 번들을 교체합니다. 기존 번들은 각각 `.previous`로 이동합니다. 이 이름으로 이미 있는 이전 백업은 덮어쓰므로 여러 버전을 보관하려면 별도로 복사하세요. 한 형식만 설치하려면 `--format AU`, `--format VST3` 또는 `--format Standalone`을 추가합니다.

설치 후 호스트 검사 예시입니다.

```sh
auval -v aufx Ugc1 Ugch
build/UGCAUBypassChecks
build/UGCHostChecks_artefacts/Release/UGCHostChecks "$HOME/Library/Audio/Plug-Ins/VST3/Ultra Gig Chain.vst3"
```

## 1.0.3 NAM 검사

```sh
build/UGCChecks_artefacts/Release/UGCChecks "$PWD" --nam
```

NeuralAmpModelerCore의 예제와 단일 탭 Linear 모델로 채널 분리, 샘플레이트 변환 지연, 모델 교체·해제와 바이패스를 확인합니다. 원본 파일 삭제 후 상태 복원, 슬롯 복제, IR과 NAM이 함께 있는 Rig의 저장과 복원도 검사합니다.

## 1.0.1 페달보드 검사

UI 검사는 장비 수에 따른 페달 크기, 체인 끝의 추가 버튼, 스크롤과 선택 위치를 확인합니다. 같은 변경을 적용한 Standalone에서 장비를 6개에서 11개로 늘리며 마우스 휠, 좌우 버튼, 스크롤바 드래그와 장비 추가 후 자동 이동을 확인했습니다. 실제 트랙패드의 좌우 제스처는 별도로 검증하지 않았습니다.

## 1.0.0 검증 범위

- M5 MacBook Air와 macOS 27에서 빌드와 설치를 확인했습니다. Apple Silicon과 Rosetta에서 AU 검증과 바이패스 복귀, VST3 로드·렌더링·상태 복원을 확인했습니다. 실제 Intel Mac 및 이전 macOS에서의 동작, Logic Pro 장시간 세션은 검증 범위에 포함되지 않습니다.
- 31개 팩토리 Rig를 임시 파일에 저장하고 다시 열어 슬롯 순서, 표시 상태, 자동화 파라미터 및 출력을 비교합니다. [검사 코드](../tests/FactoryRigs.cpp)에서 48 kHz, 64샘플 블록을 사용합니다.
- 1.0.0은 0.29.0의 음색과 보정값을 유지합니다. 당시 Telecaster 2개, Stratocaster 5개, S by Sola 2개 녹음으로 총 279개 조합을 측정했습니다. 48 kHz, 2× 오버샘플링에서 최고 샘플 피크는 −2.13 dBFS였습니다. 기타별 K 가중 RMS의 중앙값을 구해 세 기타에 같은 비중을 준 결과, Rig별 레벨은 −29.44~−27.00 dB였습니다. 녹음 조건이나 연주에 따라 실제 피크는 달라집니다.
- 직접 녹음한 DI 원본, 파생 음원과 로컬 비교용 Rig는 저장소에 포함하지 않습니다. 전용 DI 측정에는 원본 파일과 분석표가 필요합니다. 기본 검사에는 [테스트용 IR](../tests/fixtures/two_tap.wav)이 포함됩니다.

## 배포 파일 만들기

빌드 후 프로젝트 루트에서 다음 명령을 실행합니다. [패키지 스크립트](../scripts/package.py)는 파일을 로컬에 생성하고 검증합니다. 설치나 GitHub 게시는 수행하지 않습니다.

```sh
python3 scripts/package.py
(cd dist && shasum -a 256 -c SHA256SUMS.txt)
```

`dist/`에서 같은 빌드의 네 파일을 한 세트로 관리하세요. 온라인 업데이트는 `v1.0.5`처럼 `v`와 세 자리 버전으로 구성한 정식 릴리스 태그를 사용합니다. 파일명을 바꾸면 업데이트 도구가 다운로드할 수 없습니다.

| 1.0.5 릴리스 파일 | 용도 |
|---|---|
| `UltraGigChain-1.0.5-macOS-Universal.zip` | 사용자 설치용 세 번들, 업데이트 도구, 설치 안내, MIT 라이선스 및 외부 고지 |
| `UltraGigChain-1.0.5-macOS-Universal-unsigned.pkg` | 시스템 전체 설치용 패키지. AU, VST3, 앱을 각각 선택 가능 |
| `install.sh` | [터미널 설치 및 업데이트 도구](../packaging/install.sh). ZIP 안에도 같은 파일 포함 |
| `SHA256SUMS.txt` | 위 세 파일의 SHA-256 |

패키징 시 ZIP과 패키지를 다시 풀어 원본과 비교하고 아키텍처 및 코드 서명을 확인합니다. 패키지에는 관리자 권한으로 실행되는 별도 설치 스크립트가 없습니다. 추가 검사는 아래 명령을 사용합니다.

```sh
python3 packaging/tests/check_terminal_installer.py dist/UltraGigChain-1.0.5-macOS-Universal.zip
python3 packaging/verify_installer.py dist/UltraGigChain-1.0.5-macOS-Universal-unsigned.pkg --check-choices
```

첫 번째 검사는 임시 사용자 폴더와 모의 GitHub 응답으로 업데이트·개인 파일 보존·오류 복구를 검사합니다. 두 번째 검사는 macOS Installer에 가능한 일곱 가지 선택 조합을 조회합니다. 실제 시스템 폴더에는 설치하지 않습니다.

## 라이선스와 의존성

자체 코드와 문서에는 [MIT 라이선스](../LICENSE)가 적용됩니다. JUCE 9.0.5 모듈에는 AGPLv3 또는 JUCE 상용 라이선스가 적용됩니다. NAM Core와 nlohmann/json, Eigen의 조건은 [외부 구성 요소 고지](../THIRD_PARTY_NOTICES.md)를 확인하세요. 각 번들의 `Contents/Resources/`에 `LICENSE`, `THIRD_PARTY_NOTICES.md`, `JUCE-LICENSE.md`, `JUCE.spdx.json`, `Eigen-MPL2.txt`, `Eigen-BSD.txt`, [외부 라이선스 전문](../packaging/licenses/THIRD-PARTY-LICENSES.txt), [AGPLv3 원문](../packaging/licenses/AGPL-3.0.txt)이 포함됩니다. 빌드할 때 라이선스 원문 일곱 개는 원본과 바이트 단위로 대조합니다.

저장소의 `THIRD_PARTY_NOTICES.md`는 `packaging/licenses/`의 원문을 가리킵니다. CMake는 배포용 고지문을 생성할 때 이 경로를 같은 폴더의 파일명으로 바꿉니다. 빌드 검사는 이 경로 변경만 허용합니다. 패키징 시 ZIP을 풀어 최상위 폴더와 세 번들의 `Contents/Resources/`에서 MIT, AGPLv3, 외부 라이선스 링크와 대상 파일을 확인합니다. PKG에는 같은 번들이 들어갑니다.

바이너리 공개 전 실제 사용 중인 JUCE 라이선스와 해당 배포 조건을 확인하세요.
