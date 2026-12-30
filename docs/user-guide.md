# Ultra Gig Chain 사용 설명서

[처음으로](../README.md) · [설치](installation.md) · [FX 설정](controls.md)

## 신호부터 확인하기

오디오 인터페이스의 악기 입력에 기타를 연결합니다. 플러그인에서는 오디오 트랙의 입력을 기타 채널에 맞추고, 녹음한 DI 파일이라면 해당 트랙에서 재생을 시작하세요. **IN** 미터가 움직이면 입력이 들어온 것입니다. **OUT** 미터가 움직여도 소리가 들리지 않으면 DAW와 인터페이스에서 선택한 출력 장치를 확인하세요.

Standalone에서는 창의 Options 메뉴로 오디오 장치와 버퍼를 설정합니다.
입력 권한을 허용하고 기타가 연결된 입력을 선택합니다. JUCE 기본 Standalone의
입력 음소거 안내가 보이면 오디오 라우팅을 확인한 후 해제합니다.
하드웨어 다이렉트 모니터와 앱 출력이 동시에 들리면 원음이 중복되므로 인터페이스 설정도 확인합니다.

## 31개 Rig 고르기

- **FACTORY RIGS** 또는 그 자리에 표시된 Rig 이름을 클릭합니다. **OPEN RIG → Browse all factory rigs ...**와 카테고리별 바로가기에서도 열 수 있습니다. 기존 파일과 최근 파일은 OPEN RIG에서 불러옵니다.
- 왼쪽 카테고리와 검색을 조합합니다. 검색은 이름, 카테고리, 설명과 목록에 표시되는 주요 장비를 대상으로 공백으로 구분한 단어를 모두 찾습니다. 예를 들어 Lead에서 `ocd hp`를 검색하면 J-Rock Lead만 남습니다.
- 행을 클릭하면 전체 체인이 즉시 바뀝니다. 검색 결과가 하나면 검색창에서 Return으로 불러올 수 있습니다. 창을 닫지 않고 다른 행을 골라 비교할 수 있습니다. **교체 전에 편집한 체인은 SAVE RIG로 저장해 두세요.**
- 상단 이름 옆 화살표는 31개 전체 목록을 표시 순서대로 순환합니다. 하단의 장비별 PRESET 화살표는 선택한 페달에만 적용합니다. Rig 이름은 마지막에 고른 출발점입니다. 편집해도 그대로 남고, 프로젝트 상태나 저장한 체인을 복원하면 출발점 표시가 초기화됩니다.
- 각 Rig는 2× 품질과 내장 장비를 사용합니다. 별도 IR이 필요하지 않습니다. 기존 4개의 호출 번호와 음색을 유지하고 새로 불러올 때의 최종 출력만 조정했습니다. 이미 저장한 체인은 저장 당시의 값을 사용합니다. 장비명은 음색 참고용이며 Swedish Chainsaw는 Metal Zone과 EQ를 조합했습니다.

| 그룹 | Rig |
|---|---|
| Clean · 7 | Clean Studio, California Glass, Nashville Twang, Velvet Jazz, Funk Machine, City Lights, Neo Soul |
| Edge of Breakup · 5 | Golden Touch, Texas Blues, Tweed Soul, British Chime, Open Road |
| Crunch & Rock · 6 | Open Crunch, British Stack, Punk Riot, Indie Garage, J-Rock Rhythm, Modern Rock |
| High Gain & Metal · 5 | Cascade High Gain, Tight Metal, Thrash Attack, Modern Chug, Swedish Chainsaw |
| Lead · 4 | Singing Lead, Sunset Strip, Fusion Drive, J-Rock Lead |
| Ambient · 4 | Wide Space, Dream Pop, Celestial, Shoegaze Wall |

Modern Chug는 EQ 뒤의 두 번째 게이트가 Chain Input을 검출합니다. Celestial은 Cloud와 Shimmer를 독립된 Reverb+ 두 대로 연결합니다. Shoegaze Wall은 Reverse를 RAT 앞에 두어 잔향까지 드라이브에 통과시킵니다.

## 페달보드 편집

![12번째 장비 오른쪽의 ADD FX 버튼과 페달보드 아래 가로 스크롤바](images/chain-end.png)

[Basic](images/drive.png) · [Advanced](images/advanced.png) · [Expert](images/expert.png) · [캐비넷](images/cabinet.png) · [EQ](images/eq.png)

- 상단 페달보드는 왼쪽 IN부터 오른쪽 OUT 순서입니다. 장비 아래 번호는 현재 순서이며 같은 종류가 여러 개면 A/B 등으로 구분합니다. 작은 장식 노브는 12시로 고정했습니다. 꺼진 장비에는 BYPASS가 표시됩니다.
- 장비를 클릭하거나 **ALL FX**에서 고릅니다. 장비가 늘어나도 페달 크기는 유지됩니다. 페달 위에서 마우스 휠을 돌려 좌우로 이동합니다. 보드 아래 주황색 스크롤바를 끌거나 오른쪽 위 화살표를 눌러도 됩니다. 드래그 또는 **GEAR → Move to**로 순서를 바꿉니다. 선택한 장비 이름에 마우스를 올리면 고정된 자동화 슬롯 번호를 확인할 수 있습니다.
- 마지막 페달 오른쪽의 **ADD FX**에서 장비를 고르면 체인 끝에 추가되고 새 장비가 보이도록 스크롤됩니다. 긴 체인에서는 **ALL FX → Add or restore gear**로도 같은 메뉴를 열 수 있습니다.
- **Remove**로 숨긴 장비는 **Restore removed gear**에서 원래 자동화 슬롯과 설정으로 복원합니다. 상단 **free**는 새로 배정할 수 있는 슬롯 수입니다. 16개가 모두 배정된 상태에서 장비를 숨기면 추가 버튼이 **RESTORE**로 바뀝니다. 이때는 숨긴 슬롯을 다른 장비에 재할당할 수 없습니다.
- **Basic**은 자주 쓰는 설정을 표시합니다. 아래쪽 버튼으로 관련 설정 창을 열고 양끝 화살표로 목록을 넘깁니다. **Advanced**는 페이지당 8개, **Expert**는 12개까지 표시합니다. **Find parameter**에 영어 이름, 단위 또는 파라미터 키를 입력합니다. 여러 단어로 좁힐 수 있고 Esc로 검색을 지웁니다. 두 탭은 같은 설정을 제어합니다.
- 장비 이름 옆 프리셋 버튼과 좌우 화살표에서 해당 장비의 프리셋을 선택합니다. 이름은 마지막으로 고른 출발점 또는 현재 게인 연동 프로필을 나타냅니다. 편집 여부나 저장 상태를 뜻하지 않습니다. IR과 NAM은 파일 메뉴를 사용합니다.
- **I/O**에서 입출력 게인을, 상단 BPM 버튼에서 내부 템포와 게인을 조절합니다. 호스트가 제공하는 템포가 우선합니다. 창은 920×690부터 1700×1100까지 조절할 수 있습니다.
- Drive·Amp·Mic Preamp의 **Stage 1 transfer**는 첫 번째 셰이퍼의 정적 곡선입니다. **Harmonics**는 이 곡선에 사인파를 통과시킨 1~17차 배음의 상대 크기입니다. 실제 오디오의 전체 체인 분석과 구분합니다. 왼쪽 그래프는 Custom curve 편집기를, 오른쪽은 Stage 1 조절부를 엽니다.

기본 체인은 Gate → Compressor → Drive → Amp FX → Cabinet → Phase Shifter → Delay → Reverb입니다.
Drive와 공간계는 처음에 꺼져 있습니다.

- 장비를 드래그하면 표시선 위치로 삽입됩니다.
  좌우 끝으로 드래그하면 자동 스크롤하며, 선택된 장비에 키보드 좌우 화살표도 사용할 수 있습니다.
- 페달의 풋스위치, 상세 화면의 POWER로 바이패스합니다.
- 아래 **전면 패널**에 자주 쓰는 노브·스위치가 나타납니다. 하단 버튼으로 Stage, Detector,
  Tone 등 관련 설정만 팝업으로 엽니다. 노브는 드래그·수치 입력·더블클릭 초기화를 지원합니다.

- **ADD FX**, **GEAR → Duplicate**, **GEAR → Remove from board**로 체인을 구성합니다. 우클릭 메뉴도 있습니다.
- **PRESET**에서 모듈 저장·불러오기(`.ugcp`), 초기화, Gentle/Balanced/Intense 출발점을 선택합니다.
  IR과 NAM 모듈 프리셋에는 각각 WAV와 모델이 포함되며, 다른 이펙트 종류의 프리셋은 거부합니다.

### NAM 모델

1. 보드 맨 오른쪽의 **ADD FX → NAM**으로 페달을 추가하고 원하는 위치까지 드래그합니다. 앰프 헤드 모델은 **Drive → NAM → Cabinet**, 캐비넷과 마이크까지 들어 있는 모델은 **Drive → NAM → Delay** 순서로 시작해 보세요. 기존 Amp와 Cabinet은 자동으로 꺼지지 않습니다.
2. **Basic → LOAD NAM**에서 로컬 `.nam`을 엽니다. 모델이 없는 상태에서는 입력이 그대로 통과합니다. **CLEAR**는 현재 슬롯에서만 모델을 해제합니다.
3. **INPUT**으로 모델을 구동하는 신호 크기를 조절하고 **MIX**로 원음을 섞습니다. **OUTPUT**으로 바이패스 전후 음량을 맞춥니다. 모델에 따라 출력 차이가 크므로 처음에는 모니터 레벨을 낮춰 두세요.
4. 파일 이름 아래에 모델 구조와 기준 주파수가 표시됩니다. 좌우 채널은 서로 독립적으로 처리합니다. 모델에 주파수가 없으면 48 kHz를 가정합니다. **SRC**는 샘플레이트가 달라 자동 변환 중이라는 표시입니다. 동일 주파수에서는 변환 지연이 없습니다. 48 kHz 모델을 44.1 kHz 프로젝트에서 사용하면 변환 지연 16샘플을 호스트에 보고합니다.

파일 형식 0.5.0~0.7.0의 표준 모노 WaveNet·LSTM·Linear를 읽습니다. SlimmableContainer는 최대 폭 모델 한 개를 선택합니다. 조건부 DSP, 별도 출력 헤드, 그룹 합성곱, 다채널, 그 밖의 특수 구조는 지원하지 않습니다. 파일당 8 MiB, 가중치 최대 131,072개, 모델 주파수 32~192 kHz, 프로젝트 주파수 24~192 kHz입니다. 크기·레이어·커널 제한을 초과하거나 손상된 파일은 불러올 수 없습니다.

페달 프리셋·Rig·DAW 세션에 모델 사본이 저장됩니다. NAM이 포함된 파일을 다시 열려면 Ultra Gig Chain 1.0.3 이상이 필요합니다. 원본을 옮겨도 복원할 수 있습니다. 저장 파일을 공유하기 전에 해당 모델의 배포 조건을 확인하세요.

### 첫 체인 예시

**Gate → Compressor → Drive → Amp → Cabinet → Mic Preamp → Delay → Reverb**

1. California Glass에서 시작해 **Drive**를 켭니다. Drive의 프리셋 메뉴에서 **Gold Parallel (Klon Centaur)**을 고르고, 약한 피킹과 강한 피킹을 번갈아 연주하며 Drive를 조절합니다.
2. **Cabinet**을 선택해 마이크를 옮깁니다. 피킹이 날카롭게 들리면 콘 중심에서 가장자리로 조금씩 옮겨 보세요.
3. **Delay**를 켜고 **Analog Echo**를 선택합니다. 반복음이 연주를 가리면 Wet을 줄입니다. 기존 Spring 리버브와 함께 들으며 조절하세요.
4. 보드에서 Drive를 Amp 뒤로 끌어 같은 코드를 연주해 보세요. 어느 장비가 앞단의 신호를 다시 포화시키는지에 따라 소리가 달라집니다. 원하는 순서로 되돌린 후 **SAVE RIG**를 누르세요.

## 프리셋 저장과 복원

| 저장 범위 | 저장 | 다시 열기 |
| --- | --- | --- |
| 선택한 페달 하나 · `.ugcp` | 장비의 **PRESET** 또는 **PRESETS → Save this gear...** | 같은 종류의 페달을 선택하고 **Load gear preset...** 또는 **Recent gear presets** |
| 전체 체인 · `.ugc` | **SAVE RIG** | **OPEN RIG → Open saved rig ...** 또는 **Recent rigs** |

- 편집기를 열어 둔 동안 전체 체인과 각 장비 종류별로 최근에 저장하거나 연 파일을 최대 5개씩 기억합니다. 같은 종류의 다른 슬롯에서 재사용할 수 있습니다. **Clear list**는 해당 목록만 비웁니다. 디스크 파일은 유지합니다.
- 저장 창은 최근에 사용한 폴더에서 열립니다. 확장자가 없으면 자동으로 붙입니다. 같은 이름이 이미 있다면 기존 파일을 직접 선택해 교체를 확인하거나 다른 이름을 사용하세요. 임시 파일에 쓰기가 끝난 뒤 대상 파일을 교체합니다.
- 작업 중에는 편집을 잠시 잠그고 하단에 파일명과 진행 상태를 표시합니다. 실패하면 오류 창에서 파일 경로와 원인, 대처 방법을 확인할 수 있습니다. **CLOSE** 또는 Esc로 닫습니다. 불러오기에 실패해도 현재 체인은 유지됩니다.
- 페달 파일은 96 MiB, 전체 체인은 128 MiB까지 읽습니다. 내장 WAV는 개별 32 MiB, 모노 또는 스테레오로 최대 10초입니다. WAV와 NAM 모델의 체인 합계는 64 MiB까지입니다. 숨긴 슬롯도 합계에 포함됩니다. 한도를 넘으면 사용하지 않는 IR을 비우거나 더 작은 WAV로 바꿔 주세요.
- 편집기에서 여는 프리셋의 파일 읽기·쓰기와 내장 WAV 변환은 백그라운드에서 처리합니다. DAW 프로젝트의 상태 저장·복원은 호스트 호출 시점에 처리합니다.

- **PRESET → Load gear preset...**에서 개별 페달 파일(`.ugcp`)을 불러오면 선택한 슬롯만 갱신합니다. 연주 중 EQ 설정을 바꿔도 뒤에 연결한 딜레이의 반복음과 리버브 잔향이 이어집니다.
- IR/WAV 페달은 두 WAV를 모두 검사한 뒤 해당 슬롯에 적용합니다. 다른 슬롯의 IR은 그대로 유지합니다. **OPEN RIG**로 전체 체인(`.ugc`)을 교체할 때는 기존처럼 처리 상태를 초기화합니다.

## 튜너와 입출력

- **TUNER**에서 Chromatic/Guitar, A4·범위·감도·표시 반응·Hz·Mute를 설정합니다.
  Guitar tuning 메뉴는 Standard/Drop D/Eb/Drop C/DADGAD/Open G/Custom, 4~8현과 현별 목표음을 제공합니다.
  현 번호는 높은 현부터 셉니다. 현별 사용자 목표음은 Custom에서 활성화됩니다.
- **I/O**에서 입력 채널 매핑·극성·DC 필터, 출력 Balance·Mono Check, 0 VU 기준과 Peak/Clip Hold를
  설정합니다. 0 VU 기준은 미터의 기준이며 입력 게인을 바꾸지 않습니다. 과부하 표시는 Reset 버튼으로 지웁니다.
- **QUALITY**에서 셰이퍼 오버샘플링 1x/2x/4x/8x와 파라미터 스무딩 0~100 ms를 선택합니다.
  기본값은 2x·20 ms입니다. 실제 적용 배수와 알고리즘 지연은 하단에 표시합니다.

- 각 장비의 RMS·Peak, 다이내믹 장비의 GR, 프리앰프 VU는 실제 처리 신호를 표시합니다.
- 딜레이·리버브·IR의 **Bypass trails**를 켜면 바이패스 시 새 입력 공급을 줄이고 기존 꼬리를 유지합니다.
  기본값은 Off이며 제거·프리셋 교체 시의 꼬리 보존은 별도입니다.

### 품질과 모니터링 지연

Drive·Amp·Preamp의 오버샘플링은 전역 선택값을 공유합니다. 각 모듈의 Dry와 바이패스 지연을 맞추고
총 알고리즘 지연을 호스트에 보고합니다. 모듈 하나의 지연은 1x/2x/4x/8x에서 각각 0/4/6/6 samples이며,
기본 체인의 총 지연은 0/8/12/12 samples입니다. 바이패스한 비선형 모듈도 지연 정렬을 유지합니다.
IR의 도달 시간과 딜레이 Time은 의도한 효과로 유지합니다.

연속 DSP 값은 선택한 시간으로 이동하며 주파수 등 로그 값은 로그 영역에서 이동합니다.
같은 지연의 체인 재배열, EQ/셰이퍼/캐비닛 구조 및 리버브 알고리즘 변경은 약 20 ms 동안
기존·새 엔진을 함께 재생합니다. 공통 앞·뒷단은 한 번만 처리하므로 영향받지 않는 잔향 상태를 유지합니다.
움직인 구간 자체는 새 상태로 시작하며 제거된 모듈의 전체 잔향을 끝까지 보장하지는 않습니다.
서로 반대 극성·위상인 두 톤의 상쇄까지 없애는 기능은 아닙니다. 전환 중에는 해당 구간의 CPU가 증가합니다.
지연이 바뀌는 품질 선택·장비 추가/제거는 DAW 재생 정지 후 적용합니다. Standalone은 입력이
약 100 ms 조용해진 뒤 적용합니다. 대기 상태는 하단에 표시되며 품질·스무딩은 자동화 대상이 아닙니다.

인터페이스의 입출력 버퍼와 DAW의 다른 플러그인도 모니터링 지연에 영향을 줍니다. 화면에 표시된 샘플 수는 Ultra Gig Chain이 호스트에 보고하는 지연입니다.

## 이펙트별 HELP

13개 FX 모두 한국어와 영어로 도움말을 제공합니다. 체인에서 장비를 선택하고 프리셋 메뉴 왼쪽의 **HELP**를 누릅니다. 도움말을 열어 둔 채 노브를 조절할 수 있습니다. 다른 장비를 선택하면 해당 장비의 문서가 열립니다.

| 장비 | 도움말에서 찾을 수 있는 내용 |
| --- | --- |
| Gate / Expander | 검출과 시간 응답, 피킹·서스테인, 검출 필터, 잡음 측정과 추적, 상태와 감쇄 표시 |
| EQ | 다섯 대역의 역할, Flat, 입출력, 이전 SIX 조작부 |
| Compressor | 검출, 압축 곡선, 복귀, 피킹과 서스테인, 포화·음색, 자동 보상, 미터 |
| Reverb | Type과 장비 프리셋, Classic과 전용 설정, 초기 반사·확산, Plate와 Spring, 대역별 감쇠, 변조·Freeze·덕킹, Dry/Wet 분리·합치기 |
| Reverb+ | Cloud 확산과 변조, Shimmer 보이스와 피치 경로, Reverse 구간과 엔벌로프, Wet·덕킹·레벨 |
| Phase Shifter | 공통 입출력·MIX, Chorus와 Voice 1–4, Phaser의 중심 주파수·옥타브 스윕, Flanger의 기준 지연·스윕 비율, 템포 동기·파형, 피드백·필터·스테레오 폭, 장비 프리셋 |
| Delay | Dry·Wet과 이전 MIX, Stereo·Mono·Ping-pong·Multi-tap, 첫 에코와 피드백 루프, Clean Digital·Analog Echo·Tape Echo, Wow·Flutter, Ducking·Freeze·Trails |
| Drive | 기본 6개 노브와 세부 설정, Stage 1–4와 커스텀 곡선, 배음·터치·EQ, 장비별 Pedal Drive 연동과 Applied 값, OJD LP·HP |
| Amp | 여섯 장비의 Amp Gain 연동, 수동 Drive와 Master drive, Tone routing, Tight·Bright, Presence·Depth, 개별 Stage와 커스텀 곡선 |
| Cabinet | 여섯 캐비넷 프리셋, 스피커 수와 EQ, 마이크 A/B의 종류·레벨·극성, Reference·Legacy 응답, 콘 위치·거리·각도의 3D 편집 |
| Mic Preamp | 전면 Drive와 Stage 1의 관계, 장비 프리셋 4종, 포화와 배음, 헤드룸, 피킹 반응, 전후 EQ와 커스텀 곡선 |
| NAM | 모델 불러오기와 해제, 샘플레이트, 캡처 종류에 맞는 체인 배치, 입출력과 믹스 |
| IR / WAV | 파일 불러오기·제거, Mic A/B의 레벨·극성·지연·Mute·Solo와 혼합 비율, 공통 편집, 채널 처리와 컨볼루션 |

오른쪽 위에서 **한국어 / English**를 선택합니다. 어느 언어에서든 양쪽 언어로 검색할 수 있습니다. A−/A+는 글자 크기를 바꾸고 **본문 복사 / Copy text**는 현재 항목을 복사합니다. 언어를 전환하면 검색어와 읽던 항목을 유지합니다. Esc로 닫은 뒤 같은 장비에서 다시 열면 보던 위치로 돌아옵니다.

![Drive의 한영 HELP 창](images/help-DRIVE.png)
