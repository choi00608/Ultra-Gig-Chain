# Ultra Gig Chain

**한국어** · [English](README.en.md)

기타를 오디오 인터페이스에 연결하고 페달부터 마이크 프리앰프까지 한 화면에서 조절하는 macOS용 기타 이펙트 체인입니다. 31개 Rig 중 하나를 골라 바로 연주하거나, 드라이브의 클리핑 곡선부터 캐비넷 앞 마이크의 각도까지 직접 다듬을 수 있습니다.

**1.0.4** · macOS 12 이상 · Universal 2 (Apple Silicon / Intel) · AU · VST3 · Standalone

[설치와 업데이트](docs/installation.md) · [사용 설명서](docs/user-guide.md) · [FX별 세부 설정](docs/controls.md) · [소스 빌드](docs/development.md) · [변경 이력](CHANGELOG.md)

![California Glass Rig의 페달보드와 앰프 게인, 톤 스택, 배음 표시](docs/images/rig-header.png)

## 설치

Logic Pro에서는 **AU**, VST3를 지원하는 DAW에서는 **VST3**, DAW 없이 연습할 때는 **Standalone**을 사용하세요. 1.0.2부터 AU·VST3의 제조사 표시명은 **WhiteSnake Studios**입니다. 기존 프로젝트의 플러그인 식별자는 유지됩니다.

작업을 저장하고 DAW와 앱을 종료하세요. **터미널과 패키지 중 한 가지 방식**을 유지하면 같은 플러그인이 두 곳에 설치되는 일을 피할 수 있습니다.

### 터미널로 설치·업데이트

아래 한 줄로 [최신 정식 릴리스](https://github.com/choi00608/Ultra-Gig-Chain/releases/latest)의 세 형식을 현재 사용자에게 설치하거나 업데이트할 수 있습니다. 관리자 권한이 필요 없습니다. 실행 전에 [설치 스크립트](packaging/install.sh)를 확인할 수 있습니다.

```sh
(f=$(mktemp) && trap 'rm -f "$f"' EXIT && curl -qfsSL --proto '=https' --proto-redir '=https' https://github.com/choi00608/Ultra-Gig-Chain/releases/latest/download/install.sh -o "$f" && /bin/bash "$f")
```

한 번 설치한 뒤에는 아래 명령으로도 업데이트할 수 있습니다. 기존 Rig와 개별 장비 프리셋은 그대로 유지됩니다.

```sh
/bin/bash "$HOME/Library/Application Support/UltraGigChain/Installer/install.sh"
```

### 패키지 또는 ZIP으로 설치

- **모든 사용자**에게 설치하려면 [UltraGigChain-1.0.4-macOS-Universal-unsigned.pkg](https://github.com/choi00608/Ultra-Gig-Chain/releases/download/v1.0.4/UltraGigChain-1.0.4-macOS-Universal-unsigned.pkg)를 열고 필요한 형식을 선택하세요. 관리자 인증이 필요합니다.
- **직접 복사**하려면 [UltraGigChain-1.0.4-macOS-Universal.zip](https://github.com/choi00608/Ultra-Gig-Chain/releases/download/v1.0.4/UltraGigChain-1.0.4-macOS-Universal.zip)을 풀고 [설치 안내](docs/installation.md)를 따르세요. GitHub의 **Source code** 파일에는 실행 파일이 없습니다.

번들은 ad-hoc 서명 상태이며 패키지는 미서명입니다. Developer ID 서명과 Apple 공증이 없어 macOS가 실행을 차단할 수 있습니다. 설치 후에는 DAW를 다시 여세요.

## 첫 톤 만들기

1. 기타를 인터페이스의 악기 입력에 연결합니다. Logic Pro에서는 오디오 트랙의 **Audio FX** 슬롯에 Ultra Gig Chain을 추가하고 입력 모니터링을 켭니다.
2. 왼쪽 위 **FACTORY RIGS**를 열어 **California Glass**를 선택합니다. 코드를 연주한 뒤 상단 화살표로 다음 Rig인 **Nashville Twang**과 피킹 반응을 비교해 보세요.
3. 페달보드의 **Amp**를 고르고 **Gain**을 조절합니다. 신호는 왼쪽 **IN**에서 오른쪽 **OUT**으로 흐릅니다. 마지막 페달 오른쪽의 **ADD FX**로 최대 16개까지 배치하고, 장비를 끌어 순서를 바꿉니다. 장비를 추가해도 페달 크기는 유지됩니다. 긴 체인은 마우스 휠이나 하단의 주황색 스크롤바로 이동하세요.
4. 더 세밀한 조절은 **Advanced**와 **Expert**에서 합니다. **HELP**를 누르면 해당 장비의 노브와 기능을 한국어 또는 영어로 볼 수 있습니다.
5. **SAVE RIG**로 전체 체인을 저장합니다. 다른 Rig를 불러오면 현재 체인이 교체됩니다. 페달 하나만 보관하려면 해당 장비의 프리셋 메뉴에서 **Save this gear...**를 사용하세요.

## 어떤 톤부터 시작할까요?

| 그룹 | 개수 | 추천 Rig | 들어볼 부분 |
|---|---:|---|---|
| Clean | 7 | Funk Machine | 짧게 끊어 치는 코드의 어택 |
| Edge of Breakup | 5 | Golden Touch | 피킹 강도에 따라 달라지는 클린과 드라이브의 경계 |
| Crunch & Rock | 6 | J-Rock Rhythm | 빠른 코드 전환에서 각 음의 분리감 |
| High Gain & Metal | 5 | Modern Chug | 두 게이트로 조절하는 팜뮤트의 끝맺음 |
| Lead | 4 | Singing Lead | 길게 뻗는 음과 뒤따르는 아날로그 에코 |
| Ambient | 4 | Celestial | Cloud 뒤에 Shimmer를 연결한 잔향 |

![Rig 이름과 장비 이름으로 검색할 수 있는 프리셋 브라우저](docs/images/rig-browser.png)

## 13가지 FX

| 역할 | 장비 | 주요 조절 항목 |
|---|---|---|
| 입력과 보정 | Gate / Expander · Compressor · EQ | 노이즈 학습, 피킹과 서스테인 보호, 병렬 압축, 5밴드 그래픽 EQ |
| 게인과 배음 | Drive · Amp FX | 다단 웨이브셰이핑, 9점 커스텀 곡선, 헤드룸, 짝수·홀수 배음, 게인 연동 EQ |
| 캡처 모델 | NAM | .nam 파일 불러오기·해제, 입력 레벨, 원음 혼합, 출력 레벨 |
| 스피커와 수음 | Cabinet · Mic Preamp · IR / WAV | 1×12·2×12, 마이크 두 대의 위치와 각도, 프리앰프 포화, 두 IR의 혼합 |
| 모듈레이션과 반복 | Phase Shifter · Delay | Chorus·Phaser·Flanger, Digital·Analog·Tape, 스테레오·핑퐁·4탭 |
| 공간계 | Reverb · Reverb+ | Room·Chamber·Hall·Ambient·Plate·Spring, Cloud·Shimmer·Reverse |

### NAM 모델 사용하기

**ADD FX → NAM → LOAD NAM**에서 `.nam` 파일을 엽니다. 기존 Amp FX와 독립적으로 이동·복제·바이패스할 수 있습니다. 앰프 헤드만 캡처한 모델은 Cabinet 또는 IR 앞에 두세요. 캐비넷과 마이크까지 포함한 모델은 Amp FX와 Cabinet을 끈 상태에서 시작하면 이중 처리를 피할 수 있습니다.

표준 모노 WaveNet·LSTM·Linear 모델을 지원합니다. 모델마다 지원되는 구조와 [파일 제한](docs/user-guide.md#nam-모델)이 있습니다. 모델 파일은 별도로 준비하세요.

### 마이크를 옮겨서 톤 바꾸기

**Cabinet → 3D mic placement**에서 마이크를 스피커 중심에서 가장자리로 옮겨 보고, **SIDE**에서 거리를 바꿔 보세요. 두 번째 마이크를 더하면 레벨과 극성을 조절해 두 신호를 섞을 수 있습니다. 별도 IR 없이도 모든 팩토리 Rig를 사용할 수 있습니다.

![두 스피커와 마이크 A와 B의 위치, 각도 및 거리 편집 화면](docs/images/detail-3d-mic-placement.png)

### 프리셋을 내 연주에 맞추기

Drive와 Amp의 장비 프리셋은 게인을 돌리면 음색에 따라 클린 신호 비율, EQ, 증폭 단계 등이 함께 움직입니다. **Applied**에서 실제 적용값을 보며 기준값을 직접 편집할 수 있습니다. 장비명은 음색을 설계할 때 참고한 대상을 뜻합니다. 신호 처리는 웨이브셰이핑과 필터를 기반으로 합니다.

- `.ugc`는 전체 체인과 장비별 설정, 불러온 IR과 NAM 모델을 저장합니다.
- `.ugcp`는 선택한 장비 하나의 설정을 같은 종류의 다른 슬롯에서 재사용합니다.
- WAV 파일은 컨볼루션에 사용할 임펄스 응답으로 읽습니다. 사용자 IR 또는 NAM 모델을 포함한 프리셋을 공유할 때는 해당 파일의 배포 조건을 확인하세요.

## 개발과 검증

JUCE 9.0.5, C++17, CMake를 사용합니다. NAM 런타임과 연결 코드는 별도 C++20 라이브러리로 빌드합니다. 세 형식은 같은 DSP와 편집기를 공유합니다. [빌드 절차와 검사 범위](docs/development.md)에서 지원 환경, 자동 검사, 31개 Rig의 DI 측정 방법과 한계를 확인할 수 있습니다.

## 라이선스

- 자체 코드와 문서 — [MIT 라이선스](LICENSE). Copyright (c) 2026 choi00608.
- JUCE 9.0.5 — AGPLv3 또는 JUCE 상용 라이선스. [JUCE 및 외부 구성 요소 고지](THIRD_PARTY_NOTICES.md)
- [NeuralAmpModelerCore 및 nlohmann/json](THIRD_PARTY_NOTICES.md#neural-amp-modeler-core-and-json-for-modern-c) — MIT 라이선스. [Eigen](THIRD_PARTY_NOTICES.md#eigen) — MPL 2.0 및 BSD 고지.
- 1.0.4부터 각 번들의 `Contents/Resources/`에 [외부 라이선스 전문](packaging/licenses/THIRD-PARTY-LICENSES.txt)과 [AGPLv3 원문](packaging/licenses/AGPL-3.0.txt)을 포함합니다.
