# FX별 세부 설정

[처음으로](../README.md) · [사용 설명서](user-guide.md)

페달보드에서 장비를 선택하면 **Basic**에 자주 쓰는 노브가 나타납니다. 상세 설정은 패널 하단의 버튼으로 열거나 **Advanced**와 **Expert**에서 이름으로 검색하세요.

[게이트](#gate) · [컴프레서](#compressor) · [EQ](#eq) · [드라이브](#drive) · [앰프](#amp) · [NAM](#nam) · [캐비넷](#cabinet) · [프리앰프](#preamp) · [IR](#ir) · [모듈레이션](#modulation) · [딜레이](#delay) · [리버브](#reverb) · [Reverb+](#plus)

<a id="gate"></a>
## Gate / Expander

실제 기타 DI 9개로 아래 세 가지 **GATE PRESETS**를 조정했습니다. 새 설정을 사용하려면 해당 프리셋을 다시 선택하세요. 현재 노브 편집값을 보관하려면 먼저 모듈 프리셋에 저장하세요. 기존 프로젝트와 사용자 프리셋은 저장된 값으로 열립니다.

| 프리셋 | 조정한 부분 | 기준값 |
| --- | --- | --- |
| Transparent Clean | 작은 피킹의 시작을 빠르게 통과시키고 닫힘 기준을 1 dB 낮춤 | Threshold −61 dB, Attack 0.6 ms, Hysteresis 6 dB |
| Blues Sustain | 피킹 뒤에 천천히 작아지는 음을 더 오래 유지 | Threshold −59 dB, Attack 0.8 ms, Hysteresis 11 dB, Hold 85 ms |
| Tight Metal | 약한 팜뮤트에도 빠르게 열고 쉼에서 깊게 감쇄 | Threshold −48 dB, Attack 0.22 ms, Hold 17 ms, Release 61 ms |

손을 뗐을 때 험이 커진다면 줄을 잡은 상태와 손을 뗀 상태에서 **Learn noise**를 따로 실행해 두 권장값을 비교하세요. 소리가 더 큰 쪽의 권장값에서 시작해 아주 약한 피킹으로 열리는지 확인합니다. 특히 Tight Metal은 강한 감쇄를 위한 프리셋이므로 매우 작은 음은 줄어들 수 있습니다.

### 조작 방법

새 Gate의 **Envelope → Response**는 Guitar입니다. 0.20.0까지 저장한 Rig와 모듈 프리셋을 열면 기존 검출기와 Hold 타이밍을 사용하는 Legacy로 복원합니다. 이전 설정에서도 Response만 Guitar로 바꿔 나머지 노브 값을 유지하며 시험할 수 있습니다.

1. **GATE PRESETS**에서 Transparent Clean, Vintage Single Coil, Blues Sustain, Classic Rock, High Gain, Tight Metal, Extreme Staccato 중 하나를 선택합니다. 7개 설정은 Guitar 응답을 사용하며 기존 검출 소스와 좌우 링크, 입출력, MIX, 전원 상태를 유지합니다. Detector listen과 Noise tracking은 꺼집니다.
2. 기타 볼륨을 연주할 때와 같게 두고 줄을 뮤트합니다. 오디오가 흐르는 상태에서 **Learn noise**를 누르면 약 1.5초간 측정합니다. **Apply threshold**를 누를 때만 권장값을 적용합니다. 무음이나 지나치게 큰 입력에서는 적용할 수 없습니다. 검출 필터와 소스를 바꾼 뒤에는 다시 측정합니다.
3. 작은 음이 잘리면 Threshold를 낮추거나 **Pick sensitivity**를 올립니다. 긴 음이 일찍 끊기면 **Sustain preserve**를 올립니다. **Envelope → Adaptive release**는 신호가 깊게 떨어질수록 빨리 닫고 기준 근처에서는 서서히 닫습니다. 0이면 고정 Release를 사용합니다.
4. **Detector → Noise tracking**은 기본으로 꺼져 있습니다. 양쪽 게이트가 닫힌 동안 잡음에 맞춰 기준을 최대 6 dB 올립니다. 연주 중에는 보정량을 유지하며 Threshold 노브와 저장값은 바뀌지 않습니다.
5. 고게인에서는 Gate를 Cabinet 뒤, Delay와 Reverb 앞에 놓고 **Detector → Detector source → Chain input**을 선택해 보세요. 게이트가 원음에 반응하면서 앞단에서 증폭된 잡음을 줄입니다. **Detector filters**의 저역·고역 컷과 Focus frequency·Emphasis는 검출 경로에만 적용됩니다. 검출음을 확인한 뒤 Detector listen을 끕니다.

오른쪽 화면의 DET는 검출 레벨, GR은 감쇄량입니다. 좌우 독립 검출에서는 더 큰 신호를 기준으로 상태를 표시하고 GR은 좌우 중 더 큰 감쇄량을 표시합니다. Open과 Close는 현재 열림과 닫힘 기준입니다. Guitar의 Hold는 닫힘 기준 아래에 연속으로 머문 시간을 셉니다. Hard gate에서는 Ratio와 Knee가 적용되지 않습니다. [전면 화면](images/gate.png) · [검출 필터](images/detail-detector-filters.png)

<a id="compressor"></a>
## Compressor

### Compressor 조작

- 전면의 Threshold·Ratio로 압축량을, Attack·Release로 반응 속도를 맞춥니다. 피크가 묻히면 Pick preserve를 올리고, 첫 어택 뒤의 음이 너무 빨리 사라지면 Sustain을 올립니다. Makeup으로 출력 레벨을 맞추고 MIX로 원음을 섞습니다.
- Detection에서 입력 기준의 Feed-forward 또는 직전 압축 게인을 검출에 반영하는 Feedback을 선택합니다. Curve bend로 압축 곡선을 다듬습니다. Recovery를 Dual로 바꾸면 빠른 복귀에 Slow release와 Slow blend로 정하는 느린 복귀가 더해집니다.
- Colour에서 Saturation으로 포화를 더하고, Headroom으로 포화가 시작되는 레벨을, Harmonic bias로 양·음 파형의 비대칭을 조절합니다. Tone은 고역을 ±9dB까지 바꿉니다.
- Auto makeup은 기본으로 꺼져 있습니다. 새 페달의 Tracked는 실제 감쇄량에 Auto depth를 적용해 최대 12dB까지 보상합니다. 이전 저장본에서 Makeup mode가 없으면 Legacy로 복원합니다. 이 모드는 기존 계산식을 따르므로 최대 감쇄를 0dB로 설정해도 보상이 생길 수 있습니다.
- 화면의 곡선은 정적인 입출력 관계입니다. IN·OUT은 피크, GR은 Makeup과 MIX 이전의 좌우 중 더 큰 감쇄량입니다. PK는 최대 감쇄량을 600ms 유지합니다. HELP에서 32개 전용 설정의 한·영 설명을 볼 수 있습니다.

### 실제 기타 DI로 조정한 Compressor 프리셋

**COMP PRESETS**에서 Wampler Ego / Open Pick 또는 Teletronix LA-2A / Smooth Level을 선택합니다. 전자는 피킹의 첫 부분과 뒤따르는 음의 대비를 살리고, 후자는 짧은 피크를 누르면서 지속음을 고르게 유지하는 설정입니다. 기존 프로젝트와 사용자 프리셋은 저장값을 유지합니다. 직접 편집한 값은 프리셋을 선택하기 전에 저장하세요.

### 장비 프리셋

Gentle·Balanced·Intense와 함께 다음 8개 음색을 제공합니다. 장비 이름을 클릭하면 참고 자료가 열립니다. 오른쪽에는 UGC에서 직접 조정한 값을 표시했습니다.

| 참고 장비 | UGC 프리셋과 설정 |
| --- | --- |
| [MXR Dyna Comp](https://www.jimdunlop.com/content/manuals/M102.pdf#page=2) | Country Snap · Feedback과 4ms 어택으로 강하게 압축 |
| [Ross Compressor](https://jhspedals.info/products/mxr-dyna-comp-mod) | Warm Squeeze · 어택 7ms와 부드러운 고역 |
| [BOSS CS-3](https://www.boss.info/global/products/cs-3/) | Bright Sustain · Sustain 6dB, Tone +2dB |
| [Keeley Compressor Plus](https://robertkeeley.com/product/keeley-compressor-plus/) | Clean Blend · MIX 62%로 원음 혼합 |
| [Wampler Ego](https://www.wamplerpedals.com/wp-content/uploads/2019/11/box_ego.pdf#page=2) | Open Pick · 어택 15ms, Pick preserve 88% |
| [Cali76 FET](https://origineffects.com/product/cali76-fet-compressor/) | Studio Punch · 어택 2ms, MIX 78% |
| [UA 1176](https://help.uaudio.com/hc/en-us/articles/17410682214420-UAFX-1176-Studio-Compressor-Manual) | Fast Clamp · 0.5ms, 8:1로 피크 제어 |
| [Teletronix LA-2A](https://media.uaudio.com/assetlibrary/l/a/la-2a_manual.pdf#page=15) | Smooth Level · RMS 65%, 105ms와 2.2초의 이중 복귀 |

### Gate와 Compressor의 바이패스

두 페달 모두 전원을 끄고 20ms 전환이 끝나면 검출 필터, 엔벌로프, 게인, Hold, GR 표시를 초기화합니다. 다시 켜면 이전 음의 압축이나 열린 게이트 상태가 남지 않습니다. 게이트는 닫힌 상태에서 다시 검출하며 전환 중에는 원음이 일부 들립니다. 전환이 끝나기 전에 다시 켜면 반응이 끊기지 않도록 기존 상태를 이어갑니다.

<a id="eq"></a>
## EQ

**ADD FX → EQ**로 추가합니다. 다섯 페이더를 ±12 dB까지 올리고 내릴 수 있습니다. 페이더 아래 숫자를 직접 입력하거나 페이더를 더블클릭해 한 대역만 0 dB로 되돌립니다.

| 페이더 | 주파수 | 보정하는 소리 |
| --- | ---: | --- |
| Bass | 100 Hz | 낮은 줄의 무게감과 팜뮤트의 울림 |
| Low Mid | 250 Hz | 코드의 두께와 중저역 뭉침 |
| Mid | 800 Hz | 멜로디의 존재감 |
| High Mid | 2.5 kHz | 피킹의 선명도와 날카로움 |
| Treble | 6.4 kHz | 밝기와 드라이브의 거친 고역 |

Bass와 Treble은 셸프의 전환 주파수, 가운데 세 대역은 벨 필터의 중심 주파수입니다. **Flat / 0 dB**는 입출력과 MIX를 유지하고 다섯 대역만 초기화합니다. **PRESET**에서 Flat, Clarity, Warmth, Mid Lift를 선택할 수 있습니다.

0.19.0까지 저장한 EQ는 **SIX / Legacy EQ**로 열립니다. 기존 6개 밴드와 분석기, 팝업 및 자동화 ID를 유지합니다. 같은 체인에 FIVE와 SIX를 함께 사용할 수 있습니다.

![5밴드 EQ](images/eq.png)

<a id="drive"></a>
## Drive

![Drive의 앞면과 클리핑 곡선](images/drive.png)

Drive FX의 장비 프리셋을 선택하면 전면 **Drive**가 0–10 페달 노브로 동작합니다. 5에서 해당 프리셋의 기준 음색을 들을 수 있습니다.
예를 들어 Klon은 Drive를 올리면 처리음 비중이 늘고, OJD는 클리핑 전 주파수 강조와 후단 저역이 함께 움직입니다.
세부 노브의 입력란은 기준값이며 **Applied**는 현재 Drive 위치에서 적용되는 값입니다. 직접 편집한 값은 노브를 왕복해도 유지됩니다.
**Pedal Drive → Manual**에서는 전면 Drive로 첫 게인단만 조절합니다. Logic에서 연동을 자동화할 때는 슬롯의 **Drive Pedal Drive**를 선택합니다.
게인 연동 정보가 없는 구형 프로젝트와 프리셋은 Manual로 열립니다. 원하는 장비 프리셋을 다시 선택하거나 Pedal Drive에서 프로필을 지정해 연동을 켤 수 있습니다.

Drive의 **PRESET** 메뉴에서 **Schrammel OJD / LP**와 **Schrammel OJD / HP**를 선택할 수 있습니다. 두 프리셋은 OJD의 Drive·Tone·Volume을 5에 둔 상태를 기준으로 만들었고, 선택 후 모든 노브를 조절할 수 있습니다.

- Drive 전면에 **Bass·Middle·Treble**을 추가했습니다. Basic에 Drive, Bass, Middle, Treble, Mix, Level을 배치하고 배음과 Focus는 세부 설정에서 조절합니다.
  세 EQ는 포화 단계 뒤 Tone 경로이며, 주파수와 Mid Q는 **Tone & routing**에서 설정합니다.

- **Drive / Amp Character**에서는 Harmonics·Even/Odd·Grain으로 배음 성향을, Drive focus로 먼저 왜곡될
  음역을, Touch & texture로 피킹·지속음 압축·회복·에지 반응을 조절합니다. Clipped path blend는
  배음 첨가와 별도로 기존 클리핑 경로의 비중을 조절합니다.
- Drive의 **PRESET** 메뉴에는 Klon Centaur, Ibanez TS808, Pro Co RAT, MXR Super Badass Distortion,
  Soldano SLO Pedal, BOSS MT-2 Metal Zone을 참고한 여섯 음색이 있습니다. 이름 옆에 참고 장비를 표시합니다.
  각 페달의 9점 커브는 **Custom curve**에서, 구동·필터·병렬 혼합은 기존 컨트롤에서 편집할 수 있습니다.
  저장한 프로젝트에는 저장 당시의 값이 복원됩니다. 새 음색은 메뉴에서 프리셋을 선택하면 적용됩니다.

<a id="amp"></a>
## Amp FX

- 앰프 **AMP PRESETS**에 Fender ’65 Deluxe Reverb / ’57 Custom Deluxe, Marshall JCM800 2203,
  VOX AC30 Top Boost, Soldano SLO-100, MESA Dual Rectifier를 참고한 6개 성향을 제공합니다.
  메뉴 이름에 참고 장비를 표시하며 선택 후 모든 파라미터를 자유롭게 수정할 수 있습니다.
  기존 드라이브 공유 성향은 같은 메뉴의 Pedal-derived voices / legacy에 남아 있습니다.

**AMP PRESETS**에서 장비를 선택하면 전면 **Gain**이 0~10 범위로 동작합니다. 5는 해당 프리셋 또는 직접 편집한 기준 음색입니다. 게인을 움직이면 앰프에 따라 프리앰프 게인단, Bright, 저역 정리, Master, Sag가 함께 변합니다. Stage와 Master 상세 창에서 기준값을 직접 수정할 수 있고 **Applied**에서 연동된 값을 확인할 수 있습니다. **Amp Gain → Manual**은 첫 단의 dB 게인으로 돌아갑니다. 게인 연동 정보가 없는 구형 프로젝트는 Manual로 열립니다.

![Amp의 게인과 배음 조절](images/amp.png)

<a id="nam"></a>

## NAM

**ADD FX → NAM**으로 독립 페달을 추가합니다. 앰프 헤드 캡처는 Cabinet이나 IR 앞에 두고, 캐비넷까지 포함된 캡처는 기존 Amp FX와 Cabinet을 끈 상태에서 시작하세요.

- **LOAD NAM**으로 로컬 `.nam` 모델을 불러옵니다. **CLEAR**는 이 슬롯에서만 모델을 해제합니다.
- **INPUT**은 모델에 들어가는 신호의 크기를 조절합니다. 입력이 커질 때의 포화 정도와 피킹 반응은 캡처에 따라 다릅니다.
- **MIX**는 원음과 처리음의 비율입니다. 1.00에서 모델의 처리음만 들립니다.
- **OUTPUT**은 믹스 후 다음 장비에 보내는 레벨입니다. 모델을 교체할 때는 출력 레벨을 먼저 낮추세요.
- 파일 이름 아래에 모델 구조와 샘플레이트가 표시됩니다. **assumed**는 파일에 샘플레이트가 없어 48 kHz로 처리한다는 뜻입니다. **SRC**는 프로젝트와 모델의 샘플레이트가 달라 자동으로 변환하는 상태입니다.

모델은 별도로 준비하세요. [지원 형식과 저장 제한](user-guide.md#nam-모델)을 확인하세요.

![NAM에 LSTM 모델을 불러온 상태와 입력·믹스·출력 조절부](images/nam.png)

<a id="cabinet"></a>
## Cabinet

- 캐비넷 **CAB PRESETS**에 Fender ’65 Deluxe Reverb 1x12 / Jensen C12K,
  ’57 Custom Deluxe 1x12 / Eminence Alnico, Orange PPC112 1x12 / Vintage 30,
  VOX V212C 2x12 / G12M Greenback, Marshall 1936 2x12 / G12T-75,
  MESA Rectifier Horizontal 2x12 / Vintage 30을 참고한 6개 캐비넷·마이크 조합을 제공합니다.

**CAB PRESETS**에는 여섯 캐비넷의 공진·중역·고역 피크와 고역 컷을 반영했습니다. **3D mic placement**에서 같은 마이크를 콘 중앙에서 가장자리로 옮겨도 스피커에 따라 고역 변화량이 달라집니다. **Cone placement**의 두 노브로 Reference 수음 시 가장자리 고역 감쇠량과 저역통과 필터의 이동량을 직접 조절할 수 있습니다. 두 값을 0으로 두면 콘 위치에 따른 이 두 변화가 사라집니다. 마이크 각도·거리는 별도로 작동합니다.

![캐비넷 패널](images/cabinet.png)

### 3D 마이크 배치

- 캐비넷 그림 또는 **3D mic placement ...**를 누릅니다. 모델, 위치, 거리, 각도, 레벨, 팬, 극성을 한 창에서 조절합니다. Reference 모드에서는 근접 효과와 축외 음색도 조절합니다.
- **+ MIC B**로 두 번째 마이크와 수음을 켭니다. **2 MICS**를 끄면 B 설정을 유지하고 A만 사용합니다. **Copy A to B**는 B의 설정을 A와 같게 덮어쓰고 두 마이크를 켭니다. 겹쳤을 때는 그림 위의 A/B 표시나 버튼으로 편집 대상을 고릅니다. **Reset A/B**는 선택한 쪽만 초기화합니다.
- **3D / FRONT**에서는 콘을 클릭하거나 캡슐을 끌어 수음 지점을 지정합니다. **SIDE**에서는 왼쪽으로 끌면 캐비넷에서 멀어지고 오른쪽으로 끌면 가까워집니다. 방위각과 동일한 두 콘 중 어느 쪽을 고르는지는 화면 배치에만 영향을 줍니다. 중심에서의 거리와 축외 각도, 수음 거리는 음색에 영향을 줍니다.

- 캐비넷 전면 **Speakers**에서 1x12·2x12, **Microphone pickup**에서 마이크 처리 On/Off,
  **Microphones**에서 1개·2개를 고릅니다. 전면 그림이나 **3D mic placement ...**를 눌러 3D 편집기를 엽니다.
  MIC A/B를 선택하고 CONE에서 캡슐을 드래그해 콘 위 위치, DISTANCE 또는 Z 핸들로 거리,
  ANGLE 또는 원형 핸들로 각도를 조절합니다. X/Y 핸들은 축을 제한하며 Target에서 수음할 콘을 고릅니다.
  우클릭/Option+드래그로 시점 회전, 스크롤로 확대, 3D/FRONT/SIDE로 시점을 복귀시킵니다.
- **Mic A / Mic B** 팝업과 3D 편집기의 값은 연결됩니다. 종류(Shure SM57·Sennheiser MD 421-II·Royer R-121·AKG C414 XLII를 참고한 성향),
  각도 0~90°, 거리 1~200 cm, 콘 중심→가장자리 위치 0~1, 방위각 -180~180°, 대상 콘 1/2,
  레벨 -60~+12 dB, 좌우 밸런스·극성을 각각 조절합니다. Mic B는 2 mics일 때 활성화됩니다.
  **Mic response**에서 Reference/Legacy를 고르고, 각 Mic의 **Proximity amount / Off-axis colour (0~2x)**로
  근접 저역과 각도에 따른 색채를 더 조절합니다. 3D 창 상단에서도 응답을 선택할 수 있습니다.
  새 캐비넷·초기화·공장 프리셋은 Reference, 0.7.1 및 이전 저장 파일은 Legacy로 기존 음색을 보존합니다.
  0.5.x 및 이전 Rig는 1스피커·Pickup Off로 복원합니다.

### 마이크에 따라 달라지는 음색

0.8.0의 **Reference**는 마이크별 주파수 응답·근접 효과·각도에 따른 음색과 수음 레벨을 분리합니다.
SM57은 선명한 프레즌스, MD 421-II는 두꺼운 저역과 넓은 중고역, R-121은 큰 근접 저역과 완만한 고역,
C414 XLII는 넓은 대역과 열린 상단을 목표로 다듬었습니다. R-121은 수평 오프축에서 음색 변화가 작고
90° 측면에서는 수음 레벨이 거의 0이 됩니다. 다른 세 마이크는 각도에 따라 고역 색채도 달라집니다.

각 Mic의 Proximity amount는 근접 저역 변화량, Off-axis colour는 각도별 음색 변화량입니다.
0x에서 해당 색채만 제거하며 거리 레벨·지연 및 지향성 레벨은 유지합니다. Legacy에서는 새 두 조절을 비활성화합니다.
기존 Rig/모듈은 Legacy로 복원하며 Reference를 직접 선택하면 개선 응답을 적용합니다.

새 캐비넷 수음은 필터와 짧은 지연을 조합한 자체 음색 설계입니다. 특정 실물 마이크·캐비넷의
측정 캡처나 룸 모델이 아닙니다. 스피커 선택은 12인치 1개·2개 구성이며 2개에서는 저역·중역의
배열 성향을 바꿉니다. 스피커 지름이나 실제 인클로저 치수는 시뮬레이션하지 않습니다.

마이크 종류·각도·콘 위치는 대역 응답에, 거리는 근접 저역·완만한 레벨 감쇠와 도달 시간에 영향을 줍니다.
거리 지연은 343 m/s 기준으로 계산한 의도적 효과로 유지하며 호스트 PDC로 제거하지 않습니다.
Mic Level로 거리 감쇠를 보정할 수 있습니다. 두 마이크는 각각 처리한 뒤 평균하여 같은 위치·설정에서
음량이 두 배가 되지 않게 합니다. 서로 다른 거리나 반대 극성에서는 위상 상쇄가 생길 수 있습니다.
Stereo balance는 원래 좌우 채널을 보존하는 밸런스이며 모노 신호의 원형 공간 배치는 아닙니다.
IR/WAV 로더와 Mic Preamp는 기존 독립 모듈로 유지합니다.

3D 화면은 같은 마이크 파라미터의 공간 편집기입니다. 현재 콘 응답은 회전 대칭이며 두 콘은 같은 음색입니다.
따라서 같은 반경에서 방위각만 바꾸거나 대상 콘만 바꾸면 음색은 유지됩니다. 다른 콘의 누음·룸 반사나
실물 캐비넷 치수는 모델링하지 않습니다. 시점 회전·확대는 오디오 값을 바꾸지 않으며 시점 자체는 저장하지 않습니다.

<a id="preamp"></a>
## Mic Preamp

- 마이크 프리앰프 **PREAMP PRESETS**에 **Neve 1073 / Transformer Body**, **API 512c / Forward Punch**,
  **Universal Audio SOLO/610 / Tube Bloom**, **Grace Design m101 / Clean Headroom**을 추가했습니다.
  EQ·포화 곡선·비대칭·헤드룸·배음 비율·입력 반응이 서로 다릅니다. 전면의 Drive/Harmonics/Headroom과
  Harmonic character·Drive focus·Touch & texture 상세 창에서 자유롭게 조절합니다.
  기존 파일과 새 모듈 기본값은 원래 음색을 유지하며, 프리셋 선택 시 새 성향을 적용합니다.

<a id="ir"></a>
## IR / WAV

**IR / WAV** 장비를 추가하고 **LOAD MIC A/B IR**로 WAV 응답을 불러옵니다. 일반 WAV를 재생하는 기능이 아닙니다.

- 모노·스테레오 WAV를 파일당 최대 10초, 32 MiB까지 지원합니다.
- 모듈당 두 IR, 전체 체인에 저장하는 원본 IR 합계 최대 64 MiB.
- 한 IR만 있으면 해당 IR만 사용하며, 둘 다 있으면 A/B Blend로 혼합합니다.
- 모노 IR은 두 채널에 적용합니다. 기본 Stereo 매핑은 L→L, R→R이며 True Stereo는 아닙니다.
- 슬롯별 게인·극성·양의 시간 오프셋·스테레오 Balance·Mute·Solo, 공통 구간 편집·시작/끝 페이드·정규화 및 출력 필터를 제공합니다.
- Mic A/B 팝업에서 원본 샘플레이트·채널·길이를 확인하고 해당 IR을 제거할 수 있습니다.
- 마이크 그림은 로드한 응답의 A/B 구분입니다. 실제 위치·각도·거리 변화는 그 조건으로 녹음된 IR을 선택합니다.
- 파일 읽기와 컨볼루션 준비·폐기는 오디오 처리 밖에서 수행합니다. 재생 중 교체는 약 20 ms 동안
  이전·새 커널을 함께 처리합니다. 이어지는 요청은 현재 전환을 끝내고 최신 준비 결과를 적용합니다.
- IR editing에서 Fade In/Out, Stereo/Mono sum/Left to both/Right to both/Swap 매핑을 고릅니다.
  Uniform은 256 sample, Non-uniform은 1024 sample 꼬리 파티션을 사용합니다. 둘 다 긴 꼬리 계산을
  여러 오디오 블록에 분산하며 알고리즘 지연은 0입니다. 긴 IR에는 Non-uniform이 더 효율적입니다.
  Mic A/B 팝업은 적용된 유효 길이(오프셋 포함)와 엔진을 표시합니다. Trim·Length는 원본 파일 기준입니다.
- 원본 데이터가 프로젝트·프리셋 안에 저장되므로 원본 파일을 옮겨도 복원됩니다.
- Mic A/B Gain·Polarity는 커널을 다시 만들지 않고 20 ms 동안 출력 레벨을 바꿉니다.
  이미 울리고 있는 IR 꼬리도 유지하며, 실제 파일·길이·매핑 편집은 준비 후 20 ms 커널 전환을 사용합니다.
- 실제 마이크·캐비닛 IR은 사용자가 불러옵니다. 포함된 테스트 IR은 기능 검증용이며 음색 프리셋이 아닙니다.

<a id="modulation"></a>
## Phase Shifter

페달보드에서 **Phase Shifter**를 선택하고 전면 **Effect**에서 음색을 바꿉니다. **MIX**는 원음과 효과음의 비율입니다. Phaser와 Flanger의 골이 파인 듯한 음색은 두 신호를 섞을 때 들리므로 MIX 50%에서 차이를 비교하기 쉽습니다.

| Effect | 주요 조절 |
|---|---|
| **Chorus** | 최대 네 개의 조금씩 다른 지연음을 겹칩니다. **Depth**는 지연 시간의 변화 폭(ms), **Voices**는 겹치는 음의 수입니다. 개별 Voice에서 위상·지연·레벨·밸런스를 조절합니다. |
| **Phaser** | 4단 올패스 필터가 신호의 위상을 회전시킵니다. **Centre frequency**로 스윕의 중심 주파수를, **Phase sweep**으로 중심 위아래의 변화 폭(옥타브)을 정합니다. |
| **Flanger** | 짧은 지연음을 원음과 겹쳐 빗살 모양의 주파수 응답을 만듭니다. **Comb delay**는 기준 지연(0.2~8 ms), **Flange sweep**은 기준 지연에서 위아래로 움직일 비율입니다. 지연이 길수록 빗살 간격이 좁아집니다. |

**Rate**는 움직이는 속도입니다. **Motion & sync**에서 파형과 템포 동기를 선택합니다. **Feedback**은 처리음을 되돌리는 양이며 음수는 되먹임의 극성을 뒤집습니다. 전면의 Effect를 바꿔도 모드별 설정을 기억합니다. 구버전 세션과 장비 프리셋은 Chorus로 열립니다.

<a id="delay"></a>
## Delay

딜레이 전면의 **Dry**는 원음, **Wet**은 반복음의 출력 레벨을 0~100%로 독립 조절합니다. 원음 크기를 유지하면서 에코만 더하려면 Dry를 100%에 놓고 Wet을 올립니다. 센드/리턴으로 쓸 때는 Dry 0%, Wet 100%로 설정합니다. 두 값을 모두 0%로 두면 활성 딜레이 슬롯의 출력이 무음이 됩니다. 세 음색 프리셋은 두 레벨을 유지합니다.

딜레이 하단 설정 목록의 첫 버튼으로 조작 방식을 바꿉니다. **HELP → Dry/Wet 분리·합치기**에서 버튼별 동작과 MIX·Linked level의 관계를 확인할 수 있습니다. 영어 목차에서는 **Dry/Wet · Combine / Separate**를 선택합니다.

- **Combine Dry / Wet**은 두 노브를 **MIX** 하나로 합칩니다. 전환할 때 원음과 반복음의 크기를 유지합니다. 예를 들어 Dry 80%, Wet 40%에서 합치면 MIX는 약 33%가 됩니다.
- **Separate Dry / Wet**은 현재 들리는 원음과 반복음의 레벨에서 두 노브를 다시 엽니다. MIX를 움직였다면 그 결과가 두 노브에 반영됩니다.
- 합친 상태의 **Input / output → Linked level**은 두 경로의 합입니다. 기본 1×에서는 MIX 0%가 원음, 100%가 반복음입니다. 1×를 넘으면 어느 경로든 100%에 닿을 때 두 레벨을 같은 비율로 제한합니다. 둘 다 0%에서 합치면 무음이 유지되며, Linked level을 올리거나 다시 분리해 레벨을 올릴 수 있습니다.

기존 Linked Mix 설정은 1×로 복원됩니다. Logic에서 슬롯 **Mix** 자동화는 합친 상태의 비율 또는 분리 상태의 Wet을 조절하며, **Delay Dry**는 분리 상태의 원음을 조절합니다.

### 박자와 피드백

- **Tempo sync → Division**에서 일반·점음표와 1/16 T, 1/8 T, 1/4 T, 1/2 T를 선택합니다. T는 같은 음표 길이의 2/3입니다. 120 BPM에서 8분음표는 250 ms, 8분 트리플렛은 약 166.7 ms입니다.
- **Timing & routing → Multi-tap**을 선택한 뒤 **Tap 1~4**에서 탭별 시간 단위를 정합니다. Milliseconds는 기존 Tap time 노브를 쓰고, 음표는 전면 Tempo sync와 독립적으로 호스트 템포(없으면 Internal BPM)를 따릅니다. 예를 들어 1번 탭은 80 ms, 2번은 1/8 T, 3번은 점8분음표로 함께 쓸 수 있습니다. 각 탭의 최대 지연 시간은 3900 ms입니다.
- **Repeats & colour → Feedback limit**은 일반 반복과 Freeze에 공통인 상한입니다. 범위는 0~99.95%입니다. 일반 모드에서는 Feedback 노브(0~95%)와 상한 중 낮은 값을 사용하고, Freeze는 새 입력을 막고 상한값 자체를 사용합니다. 0%에서는 새 입력의 첫 에코 또는 지정된 탭만 재생합니다.
- 기존 세션에서는 탭을 ms, 상한을 99.95%로 복원합니다. 호스트의 기존 Division 자동화 여섯 위치는 그대로입니다. 새 Triplet division 자동화에서 Use Division을 선택하면 기존 Division 값을 따릅니다.

### 반복음의 음색

딜레이를 켜고 **DELAY PRESETS → Echo character**에서 음색을 고릅니다. 이 세 항목은 연주 중인 딜레이의 시간·동기·라우팅·탭·Feedback·Mix·출력·바이패스를 유지하면서 색채 관련 노브만 바꿉니다. 수동 편집값은 모듈 및 프로젝트와 함께 저장됩니다. 메뉴를 열면 현재 색채 설정과 일치하는 항목에 체크가 표시됩니다.

| 음색 | 첫 에코 | 이후 피드백 한 바퀴당 | 피치 변화 |
|---|---|---|---|
| Clean Digital | 20 Hz~20 kHz, 포화 0 dB | 20 Hz~20 kHz, 포화 0 dB | 없음 |
| Analog Echo | 100 Hz~3.6 kHz, Tanh 6 dB | 170 Hz~2.4 kHz, Tanh 8 dB | 없음 |
| Tape Echo | 55 Hz~8.5 kHz, Tanh 3 dB | 95 Hz~5.2 kHz, Tanh 4 dB | Wow 0.55 Hz / 1.35 ms, Flutter 6.7 Hz / 0.12 ms |

- **First echo**의 Independent는 새로 들어온 에코 신호에 저역 컷·고역 컷·포화를 한 번 적용합니다. Feedback 0%에서 이 경로만 들을 수 있습니다.
- **Repeats & colour**의 필터와 포화는 Independent에서 두 번째 반복부터 누적됩니다. 첫 에코를 밝게 설정하고 반복의 High cut만 낮추면 뒤로 갈수록 어두워집니다. 원음은 Mix로 별도 조절합니다.
- **Tape motion**의 Wow는 느린 흔들림, Flutter는 빠른 떨림입니다. 각각 속도와 깊이를 바꿀 수 있고 깊이 0에서 꺼집니다. 스테레오·핑퐁·멀티탭에서도 같은 테이프 움직임을 공유합니다.
- 기존 저장 파일은 Legacy 경로로 열립니다. 기존 반복 EQ가 첫 에코부터 적용되고 첫 에코용 독립 EQ와 포화는 비활성화됩니다. First echo에서 Independent를 고르거나 새 음색을 적용하면 전환됩니다.

<a id="reverb"></a>
## Reverb

새 Reverb는 **Chamber**로 시작합니다. 기본 체인의 Reverb는 처음에 꺼져 있으므로 POWER를 켜세요. **Type**을 바꾸면 현재 노브 설정을 유지합니다. **VERB PRESETS**에서 장비 이름을 선택하면 해당 타입과 추천 설정을 함께 불러옵니다. 프리셋은 아래 장비의 성향을 참고한 자체 알고리즘 설정입니다.

| Type | 프리셋 참고 장비 | 주요 조절 |
|---|---|---|
| Room | Sound City Studios | 짧은 반사와 빠른 확산. Early reflections에서 초기 반사의 레벨과 패턴을 조절합니다. |
| Chamber | Capitol Chambers | 조밀하게 섞이는 반사. Reflection density로 반사 분포를, Early to late blend로 초기·후기 균형을 조절합니다. |
| Hall | Lexicon 480L | 넓은 공간. Build-up으로 입력 확산 시간, Rise shape로 길고 짧은 경로의 비중을 조절합니다. |
| Ambient | Eventide Blackhole | 긴 잔향과 느린 움직임. Motion에서 변조 속도와 깊이를 조절합니다. |
| Plate | EMT 140 | 좌우가 교차하는 두 잔향 경로. 전면 Tank diffusion과 Plate tank의 입력 Diffusion을 각각 조절합니다. |
| Spring | Fender ’63 Reverb | Dwell은 스프링을 울리는 입력 강도입니다. Spring tank에서 Springs(1~3), Dispersion(주파수에 따른 지연 차이), Drip(튀는 어택)을 조절합니다. |

- **Size**는 내부 지연 길이, **Decay**는 중역의 목표 감쇠 시간, **Pre-delay**는 원음과 잔향 사이에 추가할 시간입니다. **TARGET RT60**은 대역별 목표 시간입니다. 실제 감쇠는 필터와 알고리즘, 입력에 따라 달라집니다.
- **Separate Dry / Wet**으로 두 레벨을 개별 조절합니다. **Combine Dry / Wet**으로 합치면 기존 레벨을 유지하면서 MIX로 비율을 바꿀 수 있습니다. Input / output의 Wet trim은 잔향만 추가로 조절합니다.
- **Freeze & trails**에서 Freeze를 켜면 울리던 잔향을 유지합니다. Bypass trails는 페달을 끌 때 잔향을 남깁니다. 연주 중 잔향을 낮추려면 Ducking에서 Envelope를 선택하고 양과 시간을 정합니다.
- **Classic**을 선택하면 이전 Algorithm의 Legacy, Chamber network, Diffuse plate를 그대로 사용할 수 있습니다. 이전 세션·장비 프리셋·기본 Rig 4개와 Gentle/Balanced/Intense는 Classic을 씁니다. 이전 모드의 음량 차이와 Freeze 특성도 보존합니다.

<a id="plus"></a>
## Reverb+

**ADD FX → Reverb+**에서 추가합니다. **Effect**로 모드를 바꾸면 각 모드에서 조절한 값이 유지됩니다. **FX PRESETS**에서 프리셋을 불러오면 해당 모드와 공통 설정이 바뀌며 다른 두 모드의 전용 값은 유지됩니다. 기존 기본 체인은 그대로입니다. 기본 Reverb와 함께 쓰거나 **GEAR → Duplicate**로 두 대를 만들어 Cloud → Shimmer처럼 연결할 수 있습니다.

| Effect | FX PRESETS | 조절 방법 |
|---|---|---|
| Cloud | Soft Horizon · Broken Glass | Input diffusion으로 피킹이 처음 퍼지는 정도를, Cloud texture의 Tank diffusion으로 후기 잔향의 밀도를 바꿉니다. Mod depth와 Rate는 입력 확산기의 흔들림 폭과 속도입니다. |
| Shimmer | Octave Halo · Fifths Below | Pitch voices에서 보이스를 켜고 음정(−12~+24반음), 미세 조정(±50센트), Balance를 설정합니다. Input은 처음 한 번, Regen은 되돌아올 때마다, Input + Regen은 양쪽에서 음정을 바꿉니다. Amount와 Pitch feedback은 각각 변환음의 비율과 재순환량입니다. |
| Reverse | Quarter Swell · Triplet Wash | Free에서는 50~2,000ms, Sync에서는 일반·점음표·셋잇단음표로 구간을 정합니다. 120 BPM의 4분음표는 500ms입니다. Envelope shape와 Attack으로 차오르는 모양을 조정합니다. Forward blend를 0으로 내리면 역방향만 들립니다. |

Reverse는 이미 입력된 구간의 잔향을 거꾸로 읽습니다. 표시 시간은 한 구간의 길이이며, 피킹이 구간 안에서 어디에 놓였는지에 따라 실제 대기 시간이 달라집니다. 원음에 추가 지연은 없습니다. Sync는 호스트 BPM을 따르고 BPM이 없으면 상단 TEMPO를 사용합니다. 길이는 2초로 제한되며 변경은 다음 구간부터 반영됩니다. 구간은 페달 처리 시작을 기준으로 이어집니다.

공통으로 **Separate Dry / Wet**과 **Combine Dry / Wet**, Wet trim, Wet 필터, Width, Ducking, Bypass trails를 지원합니다. 모드 전환 시 기존 잔향은 짧게 교차 전환됩니다. Bypass trails는 페달을 끌 때 적용됩니다.
