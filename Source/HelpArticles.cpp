#include "HelpArticles.h"

namespace ugc::ui
{
juce::String Article::text() const
{
    auto result = juce::String::fromUTF8(title) + "\n\n" + juce::String::fromUTF8(intro);
    for (const auto &entry : entries)
        result += "\n\n" + juce::String::fromUTF8(entry.title) + "\n" + juce::String::fromUTF8(entry.body);
    return result;
}

namespace
{
// Keep section and entry order aligned across the two languages.
const std::vector<Article> &koreanArticles()
{
    static const std::vector<Article> pages{
        {"전면 노브와 세부 설정",
         "Basic의 여섯 노브는 Drive, Bass, Middle, Treble, Mix, Level입니다. Level은 OUTPUT입니다. Harmonics, Grain, Clipped path blend는 Harmonic character에서, Focus drive는 Drive focus에서 조절합니다. Advanced와 Expert에서는 영어 이름이나 파라미터 키로 검색할 수 있습니다.",
         {
             {"Drive", "장비 프리셋에서는 0~10의 Pedal Drive입니다. 5는 기준 음색이며 페달에 따라 클린 비율, 게인단, 필터가 함께 움직입니다. 세부 노브는 기준값을 편집하고 Applied는 실제 적용값을 표시합니다. Pedal Drive의 Manual에서는 전면 Drive가 첫 Stage 입력 게인을 조절합니다."},
             {"Stage 1 transfer / Harmonics", "첫 번째 Stage의 정적 곡선과 사인파를 통과시켰을 때의 상대 배음입니다. 그래프를 누르면 각각 Custom curve와 Stage 1이 열립니다. 실제 연주 신호의 출력 분석은 아닙니다."},
             {"Harmonics", "Stage 클리핑과 별도로 생성한 배음의 첨가량입니다. 0에서는 별도 배음 경로가 "
                           "출력에 더해지지 않습니다."},
             {"Bass", "Stage 처리 뒤의 저역을 올리거나 내리는 EQ입니다. Tone & routing의 Bass frequency가 "
                      "기준 주파수를 정합니다."},
             {"Middle", "Stage 처리 뒤의 중역을 올리거나 내리는 EQ입니다. Mid frequency와 Mid Q가 중심 "
                        "주파수와 폭을 정합니다."},
             {"Treble", "Stage 처리 뒤의 고역을 올리거나 내리는 EQ입니다. Tone & routing의 Treble "
                        "frequency가 기준 주파수를 정합니다."},
             {"Grain / higher orders", "별도 배음 경로의 고차 배음 비중을 조절합니다. 값이 커질수록 복잡하고 "
                                       "거친 배음 성향이 늘어납니다."},
             {"Focus drive",
              "포화 전에 특정 주파수 대역을 올리거나 내립니다. 해당 대역이 왜곡을 구동하는 정도를 바꿉니다."},
             {"Clipped path blend",
              "Stage와 Tone을 거친 신호와 그 직전 신호를 섞습니다. 0은 Stage 경로 직전 신호, 1은 Stage/Tone "
              "처리음이며 별도 Harmonics는 이 혼합 뒤에 더해집니다."},
             {"MIX", "모듈 전체 처리음과 지연 정렬된 원음을 섞습니다. 0은 원음, 1은 처리음이며 원음 경로에는 "
                     "Clean EQ가 적용됩니다."},
             {"OUTPUT", "원음과 처리음을 합친 뒤의 최종 출력 레벨입니다. 뒤에 연결된 이펙트로 보내는 신호 "
                        "크기를 정합니다."},
         }},
        {"Stage 1–4",
         "각 Stage는 같은 설정을 가지며 1 → 2 → 3 → 4 순서로 처리됩니다.",
         {
             {"Stage enabled", "해당 Stage의 처리를 켜거나 끕니다. Tone & routing의 Active stages 범위 안에 "
                               "있는 Stage에 적용됩니다."},
             {"Drive", "해당 Stage의 포화 곡선에 들어가는 입력 게인입니다."},
             {"Curve", "왜곡 곡선의 종류입니다. Tanh·Atan은 완만한 포화, Soft clip은 부드러운 제한, Hard "
                       "clip은 단단한 제한, Foldback은 파형 접기, Custom은 사용자 곡선입니다."},
             {"Hardness", "같은 입력에서 곡선을 구동하는 강도를 조절합니다. 값을 올리면 더 빨리 포화될 수 "
                          "있으며 출력 크기도 달라집니다."},
             {"Positive threshold", "파형의 양수 쪽 포화 기준입니다. 낮출수록 양수 쪽이 더 빨리 제한됩니다."},
             {"Negative threshold", "파형의 음수 쪽 포화 기준입니다. 낮출수록 음수 쪽이 더 빨리 제한됩니다."},
             {"Bias",
              "곡선에 넣는 신호의 중심을 옮깁니다. 양수·음수 쪽의 왜곡 균형과 짝수 배음 성향이 달라집니다."},
             {"Asymmetry", "양수·음수 쪽 제한 기준을 서로 반대 방향으로 바꾸어 비대칭 왜곡을 조절합니다."},
             {"Level", "해당 Stage의 처리 후 출력 레벨입니다. 다음 Stage로 보내는 신호 크기도 바뀝니다."},
             {"Stage blend",
              "해당 Stage 하나의 처리 전후 신호를 섞습니다. 0은 처리 전 신호, 1은 처리 후 신호입니다."},
             {"Low cut", "해당 Stage의 비선형 처리 뒤에서 저역을 줄이는 필터의 기준 주파수입니다."},
             {"High cut", "해당 Stage의 비선형 처리 뒤에서 고역을 줄이는 필터의 기준 주파수입니다."},
         }},
        {"Harmonic character",
         "Stage 클리핑과 병렬로 생성하는 배음과 Stage 경로의 혼합 설정입니다.",
         {
             {"Harmonics", "별도로 생성한 배음을 출력에 더하는 양입니다."},
             {"Harmonic excitation",
              "배음 생성기로 들어가는 구동 게인입니다. 입력 강약에 대한 배음 경로의 반응을 바꿉니다."},
             {"Even body", "짝수 배음 계열의 혼합량입니다."},
             {"Odd bite", "홀수 배음 계열의 혼합량입니다."},
             {"Grain / higher orders",
              "고차 배음의 비중입니다. Harmonics가 0이면 이 경로의 소리는 출력에 더해지지 않습니다."},
             {"Harmonic low cut", "별도 배음 경로에서 저역을 줄이는 필터의 기준 주파수입니다."},
             {"Harmonic high cut", "별도 배음 경로에서 고역을 줄이는 필터의 기준 주파수입니다."},
             {"Clipped path blend",
              "Stage/Tone 처리음과 그 직전 신호의 혼합 비율입니다. 별도 배음의 양은 Harmonics가 정합니다."},
         }},
        {"Drive focus · Headroom",
         "포화 전 대역 강조와 Stage의 헤드룸 설정입니다.",
         {
             {"Focus frequency", "포화 전에 강조하거나 줄일 대역의 중심 주파수입니다."},
             {"Focus drive", "선택한 대역의 포화 전 EQ 증감량입니다."},
             {"Focus width / Q", "Focus 대역의 폭입니다. Q가 높을수록 좁아지고 낮을수록 넓어집니다."},
             {"Post focus correction",
              "후단에서 Focus와 같은 주파수·Q에 반대 EQ 게인을 적용하는 양입니다. 0은 보정 없음, 1은 전체 "
              "반대 게인이며 생성된 왜곡을 되돌리지는 않습니다."},
             {"Clipping headroom", "Stage 클리핑의 기준 레벨, 즉 헤드룸을 조절합니다. 높이면 더 큰 입력에서 "
                                   "포화되며 별도 Harmonics 생성기의 기준은 바뀌지 않습니다."},
         }},
        {"Touch & texture",
         "피킹과 지속음에 따른 구동 반응 및 파형 변화 속도 설정입니다.",
         {
             {"Pick attack", "피킹 순간의 클리핑 전 게인 변화량입니다. 양수는 순간 구동을 늘리고 음수는 "
                             "줄이며 포화 상태에서는 왜곡량에도 영향을 줍니다."},
             {"Input sensitivity",
              "피킹·지속음 반응의 기준 입력 레벨입니다. 더 낮은 dB 값은 더 작은 입력에도 반응하게 합니다."},
             {"Sustain compression", "지속 입력이 커질 때 포화단 앞의 구동 게인을 줄이는 양입니다."},
             {"Compression build-up", "지속 입력을 따라가는 느린 레벨 검출의 형성 시간입니다. Sustain "
                                      "compression과 Pick attack 반응에 관여합니다."},
             {"Recovery", "입력이 작아진 뒤 느린 레벨 검출이 내려오는 시간입니다."},
             {"Edge smoothing",
              "Stage와 배음을 합친 뒤 파형의 급격한 변화 속도를 제한한 신호의 혼합량입니다."},
             {"Edge response", "파형 변화 속도 제한의 시간 기준입니다. 값이 커질수록 허용 변화 속도가 "
                               "낮아지며 Edge smoothing이 0이면 출력에 적용되지 않습니다."},
         }},
        {"Tone & routing",
         "사용할 Stage 수와 Stage 뒤에 배치되는 전면 Tone EQ 설정입니다.",
         {
             {"Active stages", "앞쪽부터 사용할 Stage 수를 1~4로 정합니다."},
             {"Bass", "Stage 경로의 저역 shelf EQ 증감량입니다."},
             {"Middle", "Stage 경로의 중역 bell EQ 증감량입니다."},
             {"Treble", "Stage 경로의 고역 shelf EQ 증감량입니다."},
             {"Bass frequency",
              "저역 shelf EQ의 기준 주파수입니다. Input shaping과 Post EQ의 Bass에도 공유됩니다."},
             {"Treble frequency",
              "고역 shelf EQ의 기준 주파수입니다. Input shaping과 Post EQ의 Treble에도 공유됩니다."},
             {"Mid frequency", "전면 Middle EQ의 중심 주파수입니다."},
             {"Mid Q", "전면 Middle EQ의 폭입니다. 높을수록 좁은 대역에 작용합니다."},
         }},
        {"Input shaping",
         "포화 전에 입력 신호의 주파수 성분을 조절합니다.",
         {
             {"Input low cut", "입력 저역 컷 필터의 기준 주파수입니다. 값을 올리면 더 넓은 저역을 줄입니다."},
             {"Input high cut",
              "입력 고역 컷 필터의 기준 주파수입니다. 값을 내리면 더 넓은 고역을 줄입니다."},
             {"Bass",
              "포화 전 저역 shelf EQ 증감량입니다. 기준 주파수는 Tone & routing의 Bass frequency입니다."},
             {"Mid", "포화 전 중역 bell EQ 증감량입니다."},
             {"Treble",
              "포화 전 고역 shelf EQ 증감량입니다. 기준 주파수는 Tone & routing의 Treble frequency입니다."},
             {"Mid frequency", "입력 Mid EQ의 중심 주파수입니다."},
             {"Mid Q", "입력 Mid EQ의 폭입니다. 높을수록 좁은 대역에 작용합니다."},
         }},
        {"Output & clean EQ",
         "Stage와 배음을 합친 처리음의 후단 EQ 및 별도 원음 경로의 필터입니다.",
         {
             {"Output low cut", "원음 혼합 전 처리음의 저역 컷 주파수입니다."},
             {"Output high cut", "원음 혼합 전 처리음의 고역 컷 주파수입니다."},
             {"Bass (Post)",
              "전체 처리음의 저역 shelf EQ 증감량입니다. 기준 주파수는 Tone & routing과 공유됩니다."},
             {"Mid (Post)", "전체 처리음의 중역 bell EQ 증감량입니다."},
             {"Treble (Post)",
              "전체 처리음의 고역 shelf EQ 증감량입니다. 기준 주파수는 Tone & routing과 공유됩니다."},
             {"Mid frequency", "후단 Mid EQ의 중심 주파수입니다."},
             {"Mid Q", "후단 Mid EQ의 폭입니다. 높을수록 좁은 대역에 작용합니다."},
             {"Clean low cut", "MIX로 섞는 별도 원음 경로의 저역 컷 주파수입니다. MIX가 1이면 이 경로는 "
                               "출력에 섞이지 않습니다."},
             {"Clean high cut", "MIX로 섞는 별도 원음 경로의 고역 컷 주파수입니다. Clipped path blend의 "
                                "입력 신호에는 적용되지 않습니다."},
         }},
        {"Custom curve",
         "Curve를 Custom으로 선택한 Stage들이 공유하는 사용자 왜곡 곡선입니다.",
         {
             {"Custom curve point 1–9", "9개 입력 위치에서의 출력값을 정합니다. 가로축은 입력, 세로축은 "
                                        "출력이며 점을 이동하면 파형 변환 특성이 달라집니다."},
             {"Curve interpolation", "점 사이를 연결하는 보간 방식입니다. 0은 직선, 1은 부드러운 보간이며 "
                                     "실제 출력 곡선에 적용됩니다."},
         }},
        {"입출력 · 공통 기능",
         "드라이브 모듈의 입출력과 저장·품질 기능입니다.",
         {
             {"INPUT", "드라이브 처리와 원음 분기 전에 적용하는 모듈 입력 게인입니다."},
             {"OUTPUT", "처리음과 원음을 합친 뒤 적용하는 모듈 출력 게인입니다."},
             {"MIX", "모듈 처리음과 원음의 혼합 비율입니다. 0은 원음, 1은 처리음입니다."},
             {"Polarity", "원음과 처리음을 합친 신호의 극성을 뒤집습니다."},
             {"POWER / 풋스위치", "드라이브 모듈의 효과를 켜거나 끕니다. 내부 바이패스에서도 모듈 "
                                  "Input·Output·Polarity는 적용됩니다."},
             {"PRESET", "선택한 모듈의 프리셋 선택·저장·불러오기·초기화 메뉴입니다."},
             {"SAVE RIG", "전체 이펙트 체인과 설정을 저장합니다."},
             {"QUALITY / Oversampling", "비선형 처리를 더 높은 내부 샘플레이트로 수행해 앨리어싱을 줄입니다. "
                                        "배율을 높이면 CPU 사용량이 늘어납니다."},
             {"QUALITY / Smoothing", "노브 값을 바꿀 때 새 값으로 이동하는 완화 시간입니다."},
         }},
    };
    return pages;
}
const std::vector<Article> &englishArticles()
{
    static const std::vector<Article> pages{
        {"Front-panel knobs",
         "Basic shows Drive, Bass, Middle, Treble, Mix and Level (OUTPUT). Open Harmonic character for Harmonics, Grain and Clipped path blend. Open Drive focus for Focus drive. Search by English name or parameter key in Advanced or Expert.",
         {
             {"Drive", "Equipment presets use Pedal Drive (0–10). At 5 you hear your edited base tone. The profile links gain stages, clean blend or filters. Edit their base values directly; Applied shows the resulting value. In Manual the front knob controls Stage 1 input gain."},
             {"Stage 1 transfer / Harmonics", "Shows the static first-stage curve and relative harmonics from a sine probe. Click the plots to edit Custom curve or Stage 1. The plots do not measure live output."},
             {"Harmonics", "Sets the amount of harmonics generated separately from Stage clipping. At 0, the "
                           "separate harmonic path adds no signal."},
             {"Bass", "Boosts or cuts low frequencies after the Stages. Bass frequency in Tone & routing "
                      "sets the shelf frequency."},
             {"Middle", "Boosts or cuts midrange frequencies after the Stages. Mid frequency and Mid Q set "
                        "the centre frequency and width."},
             {"Treble", "Boosts or cuts high frequencies after the Stages. Treble frequency in Tone & "
                        "routing sets the shelf frequency."},
             {"Grain / higher orders", "Sets the higher-order content of the separate harmonic path. Higher "
                                       "values add a more complex, rougher harmonic character."},
             {"Focus drive", "Boosts or cuts a frequency band before saturation, changing how strongly that "
                             "band drives the distortion."},
             {"Clipped path blend",
              "Blends the Stage/Tone output with the signal entering that path. 0 uses the path input; 1 "
              "uses the Stage/Tone output. Separate Harmonics are added after this blend."},
             {"MIX", "Blends the full wet signal with the latency-aligned dry signal. 0 is dry and 1 is wet. "
                     "Clean EQ applies to the dry path."},
             {"OUTPUT", "Sets the final level after dry/wet mixing, controlling the signal level sent to the "
                        "following effect."},
         }},
        {"Stage 1–4",
         "Each Stage has the same controls. Processing runs in order from Stage 1 to Stage 4.",
         {
             {"Stage enabled", "Turns this Stage on or off. The Stage must also be within the Active stages "
                               "count in Tone & routing."},
             {"Drive", "Sets the input gain feeding this Stage’s saturation curve."},
             {"Curve", "Selects the distortion curve. Tanh and Atan provide gradual saturation; Soft clip "
                       "gives a soft limit; Hard clip gives a firm limit; Foldback folds the waveform; "
                       "Custom uses the user curve."},
             {"Hardness", "Sets how strongly the curve is driven at a given input level. Higher values can "
                          "cause earlier saturation and change the output level."},
             {"Positive threshold", "Sets the saturation reference for the positive half of the waveform. "
                                    "Lower values make that half limit earlier."},
             {"Negative threshold", "Sets the saturation reference for the negative half of the waveform. "
                                    "Lower values make that half limit earlier."},
             {"Bias", "Offsets the signal entering the curve, changing the balance of positive and negative "
                      "distortion and the even-harmonic character."},
             {"Asymmetry", "Moves the positive and negative limiting references in opposite directions to "
                           "control asymmetric distortion."},
             {"Level", "Sets this Stage’s processed output level and the level sent to the next Stage."},
             {"Stage blend", "Blends the input and output of this single Stage. 0 uses its input; 1 uses its "
                             "processed output."},
             {"Low cut", "Sets the low-cut frequency after this Stage’s nonlinear processing."},
             {"High cut", "Sets the high-cut frequency after this Stage’s nonlinear processing."},
         }},
        {"Harmonic character",
         "Controls for the separate harmonic generator and the Stage-path blend.",
         {
             {"Harmonics", "Sets the amount of separately generated harmonics added to the output."},
             {"Harmonic excitation",
              "Sets the drive into the harmonic generator, changing its response to input dynamics."},
             {"Even body", "Sets the contribution of the even-harmonic family."},
             {"Odd bite", "Sets the contribution of the odd-harmonic family."},
             {"Grain / higher orders", "Sets the higher-order harmonic content. With Harmonics at 0, this "
                                       "path adds no sound to the output."},
             {"Harmonic low cut", "Sets the low-cut frequency in the separate harmonic path."},
             {"Harmonic high cut", "Sets the high-cut frequency in the separate harmonic path."},
             {"Clipped path blend", "Sets the balance between the Stage/Tone output and its input signal. "
                                    "Harmonics independently sets the added harmonic amount."},
         }},
        {"Drive focus · Headroom",
         "Pre-saturation band shaping and Stage headroom controls.",
         {
             {"Focus frequency", "Sets the centre frequency of the band boosted or cut before saturation."},
             {"Focus drive", "Sets the pre-saturation EQ gain for the selected band."},
             {"Focus width / Q", "Sets the Focus bandwidth. Higher Q narrows the band; lower Q widens it."},
             {"Post focus correction", "Sets the amount of opposite EQ gain applied after processing at the "
                                       "Focus frequency and Q. 0 applies no correction; 1 applies the full "
                                       "opposite gain. It does not undo generated distortion."},
             {"Clipping headroom",
              "Sets the reference level for Stage clipping. Higher headroom allows a larger input before "
              "saturation. It does not change the separate Harmonics generator’s reference level."},
         }},
        {"Touch & texture",
         "Controls for the response to pick attacks, sustained input and waveform slew rate.",
         {
             {"Pick attack",
              "Sets the gain change before clipping at the pick transient. Positive values add transient "
              "drive; negative values reduce it. In saturation, it also affects distortion."},
             {"Input sensitivity", "Sets the input reference level for the pick and sustain response. Lower "
                                   "dB values make it respond to quieter input."},
             {"Sustain compression",
              "Sets how much the gain before saturation is reduced as sustained input increases."},
             {"Compression build-up", "Sets the rise time of the slow input-level envelope used by Sustain "
                                      "compression and Pick attack."},
             {"Recovery", "Sets how quickly the slow input-level envelope falls after the input decreases."},
             {"Edge smoothing",
              "Sets the blend of a slew-limited signal after the Stage and harmonic paths are combined."},
             {"Edge response", "Sets the time reference for slew-rate limiting. Larger values allow slower "
                               "changes. It has no output effect when Edge smoothing is 0."},
         }},
        {"Tone & routing",
         "Controls for the Stage count and front-panel Tone EQ placed after the Stages.",
         {
             {"Active stages", "Sets how many Stages to use, from 1 to 4, starting with Stage 1."},
             {"Bass", "Sets the low-shelf gain in the Stage path."},
             {"Middle", "Sets the midrange bell-EQ gain in the Stage path."},
             {"Treble", "Sets the high-shelf gain in the Stage path."},
             {"Bass frequency",
              "Sets the low-shelf frequency, shared with Bass in Input shaping and Post EQ."},
             {"Treble frequency",
              "Sets the high-shelf frequency, shared with Treble in Input shaping and Post EQ."},
             {"Mid frequency", "Sets the centre frequency of the front-panel Middle EQ."},
             {"Mid Q",
              "Sets the bandwidth of the front-panel Middle EQ. Higher values affect a narrower band."},
         }},
        {"Input shaping",
         "Shapes the input frequency content before saturation.",
         {
             {"Input low cut",
              "Sets the input low-cut frequency. Raising it removes a broader range of low frequencies."},
             {"Input high cut",
              "Sets the input high-cut frequency. Lowering it removes a broader range of high frequencies."},
             {"Bass", "Sets the low-shelf gain before saturation, using Bass frequency from Tone & routing."},
             {"Mid", "Sets the midrange bell-EQ gain before saturation."},
             {"Treble",
              "Sets the high-shelf gain before saturation, using Treble frequency from Tone & routing."},
             {"Mid frequency", "Sets the centre frequency of the input Mid EQ."},
             {"Mid Q", "Sets the bandwidth of the input Mid EQ. Higher values affect a narrower band."},
         }},
        {"Output & clean EQ",
         "Post EQ for the combined Stage and harmonic signal, plus filters for the separate dry path.",
         {
             {"Output low cut", "Sets the wet-path low-cut frequency before dry/wet mixing."},
             {"Output high cut", "Sets the wet-path high-cut frequency before dry/wet mixing."},
             {"Bass (Post)", "Sets the low-shelf gain for the full wet signal. Its frequency is shared with "
                             "Tone & routing."},
             {"Mid (Post)", "Sets the midrange bell-EQ gain for the full wet signal."},
             {"Treble (Post)", "Sets the high-shelf gain for the full wet signal. Its frequency is shared "
                               "with Tone & routing."},
             {"Mid frequency", "Sets the centre frequency of the Post Mid EQ."},
             {"Mid Q", "Sets the bandwidth of the Post Mid EQ. Higher values affect a narrower band."},
             {"Clean low cut", "Sets the low-cut frequency of the dry path used by MIX. This path is not "
                               "mixed into the output when MIX is 1."},
             {"Clean high cut", "Sets the high-cut frequency of the dry path used by MIX. It does not filter "
                                "the input signal used by Clipped path blend."},
         }},
        {"Custom curve",
         "A user-defined distortion curve shared by Stages whose Curve is set to Custom.",
         {
             {"Custom curve point 1–9",
              "Sets the output at nine input positions. The horizontal axis is input and the vertical axis "
              "is output; moving points changes the waveform transfer curve."},
             {"Curve interpolation", "Sets interpolation between points. 0 uses straight lines and 1 uses "
                                     "smooth interpolation, changing the actual transfer curve."},
         }},
        {"I/O · Common controls",
         "Module input/output, preset and quality functions.",
         {
             {"INPUT", "Sets module input gain before drive processing and the dry-path split."},
             {"OUTPUT", "Sets module output gain after wet and dry signals are combined."},
             {"MIX", "Sets the module dry/wet balance. 0 is dry and 1 is wet."},
             {"Polarity", "Inverts the polarity of the combined dry and wet signal."},
             {"POWER / Footswitch", "Turns the drive effect on or off. Module Input, Output and Polarity "
                                    "still apply during internal bypass."},
             {"PRESET", "Provides preset selection, saving, loading and reset for the selected module."},
             {"SAVE RIG", "Saves the complete effect chain and its settings."},
             {"QUALITY / Oversampling", "Runs nonlinear processing at a higher internal sample rate to "
                                        "reduce aliasing. Higher factors use more CPU."},
             {"QUALITY / Smoothing", "Sets how gradually parameter values move to their new settings."},
         }},
    };
    return pages;
}
struct Control
{
    const char *name, *ko, *en;
};

Article page(HelpLanguage lang, const char *title, const char *ko, const char *en,
             std::initializer_list<Control> controls)
{
    Article article{title, translated(lang, ko, en), {}};
    for (const auto &control : controls)
        article.entries.push_back({control.name, translated(lang, control.ko, control.en)});
    return article;
}

const std::vector<Article> &sharedPages(HelpLanguage l)
{
    return l == HelpLanguage::korean ? koreanArticles() : englishArticles();
}

Article moduleIO(HelpLanguage l, Kind kind)
{
    auto io = page(l, "Input / output", "선택한 모듈의 입출력을 조절합니다.", "These controls set levels for the selected module.", {
        {"INPUT", "모듈이 신호를 처리하기 전의 입력 게인(dB)입니다.", "Sets input gain in dB before this module processes the signal."},
        {"OUTPUT", "원음과 처리음을 합친 뒤 다음 이펙트로 보낼 레벨(dB)입니다.", "Sets the level in dB sent to the next effect after the direct and processed signals are summed."},
        {"Polarity", "모듈 출력 전체의 극성을 반전합니다.", "Inverts the polarity of the complete module output."},
        {"POWER", "선택한 모듈의 효과를 켜거나 바이패스합니다.", "Engages or bypasses this module."}
    });
    if (kind == Kind::delay)
        io.entries.push_back({"Linked level", translated(l, "Dry/Wet을 합쳤을 때만 표시됩니다. 원음과 에코의 비율은 MIX로, 두 경로의 합계는 이 노브로 조절합니다.",
                                                         "Appears when Dry/Wet is combined. MIX controls the ratio and Linked level controls the total of both paths.")});
    else
        io.entries.push_back({"MIX", translated(l, "원음과 처리음을 섞습니다. 0은 원음, 1은 처리음입니다.", "Blends the direct and processed signals. 0 is fully dry and 1 fully processed.")});
    return io;
}

std::vector<Article> drivePages(HelpLanguage l)
{
    auto pages = sharedPages(l);
    pages.push_back(page(l, "Pedal Drive", "PRESET에서 페달을 고르면 이 프로필과 기준 음색을 함께 불러옵니다.",
        "Selecting an equipment preset loads its base tone and Pedal Drive profile together.", {
        {"Pedal Drive profile", "전면 Drive에 연동할 항목을 정합니다. Manual에서는 첫 Stage의 Drive(dB)를 직접 조절합니다.", "Selects what follows the front Drive knob. Manual assigns it directly to Stage 1 Drive in dB."},
        {"Pedal Drive · Applied", "0~10 중 5가 직접 편집한 기준값입니다. 노브를 돌려도 세부 설정과 그 자동화는 기준값으로 남고, Applied에서 현재 적용값을 읽습니다.", "5 on the 0–10 knob recalls your edited base values. Detailed controls and their automation set those bases. Applied shows the value currently used."},
        {"Gold Parallel (Klon Centaur) / Mid Focus (Ibanez TS808)", "Klon은 Drive에 따라 클린·처리음 비율, 첫 Stage 게인과 전후 EQ가 함께 변합니다. TS808은 첫 Stage 게인과 입력 저·중역, 출력 고역 컷이 연동됩니다.", "Klon links clean/wet balance, first-stage gain and EQ before and after clipping. TS808 links first-stage gain, input bass and mids, and output high cut."},
        {"Filter Grain (Pro Co RAT) / Wide Crunch (MXR Super Badass)", "RAT은 첫 Stage 게인과 고역 컷, 입력 저·중역이 연동됩니다. MXR은 두 Stage의 게인과 입력 저역이 함께 움직입니다.", "RAT links first-stage gain and high cut with input bass and mids. MXR links two stage gains and input bass."},
        {"Cascade Lead (Soldano SLO) / Sculpt Metal (BOSS MT-2)", "Soldano는 세 Stage의 게인과 두 번째 Stage 저역 컷, MT-2는 두 Stage의 게인과 입력 중역을 연동합니다.", "Soldano links three stage gains and the second stage’s low cut. MT-2 links two stage gains and input mids."},
        {"Open Crunch (OCD) / Schrammel OJD LP · HP", "Open Crunch는 첫 Stage와 입력 중역·출력 저역이 연동됩니다. Fulltone OCD 계열의 OJD LP와 HP는 PRESET에서 별도로 고릅니다. 두 음색 모두 Drive에 따라 첫 단의 구동·레벨·헤드룸과 전후 EQ가 연동됩니다.", "Open Crunch links the first stage, input mids and output bass. Choose the Fulltone OCD-inspired OJD LP or HP voice in PRESET. Both link first-stage drive, level, headroom and pre/post EQ around their respective base tones."}
    }));
    return pages;
}

// The three saturation modules share stage, character and EQ controls.
enum SharedSection { stages = 1, harmonic, focus, touch, tone, input, output, curve };
std::vector<Article> preampPages(HelpLanguage l)
{
    const auto &common = sharedPages(l);
    std::vector<Article> pages;
    pages.push_back(page(l, "Mic Preamp",
        "마이크 신호의 게인과 음색을 조절합니다. Cabinet의 마이크로 수음한 소리를 다듬으려면 이 모듈을 Cabinet 다음에 놓습니다.",
        "Sets gain and colour for a mic signal. Place this module after Cabinet to shape the sound of its microphones.", {
        {"Drive", "Stage 1의 입력 게인입니다(−12~+36 dB). 올리면 더 강하게 포화됩니다. Stage 1을 끄면 이 노브도 소리에 영향을 주지 않습니다.",
                  "Sets the input gain of Stage 1 from −12 to +36 dB. Higher gain increases saturation. Bypassing Stage 1 bypasses this control."},
        {"Harmonics", "별도로 만든 배음을 더합니다. 0에서는 별도 배음만 꺼지고 Stage 포화는 유지됩니다.",
                      "Adds harmonics from a parallel generator. At zero, the stages can still saturate."},
        {"Clipping headroom", "포화가 시작되는 기준을 −12~+12 dB 범위에서 조절합니다. 올리면 강한 피킹에도 여유가 생깁니다.",
                              "Adjusts the saturation reference by −12 to +12 dB. Raise it to give strong pick attacks more room."},
        {"Bass / Treble", "포화단을 지난 저역과 고역을 각각 ±18 dB 조절합니다. 중역은 Tone & routing의 Middle에서 조절합니다.",
                          "Adjust the lows and highs after the stages by up to 18 dB in either direction. Middle is in Tone & routing."},
        {"MIX / OUTPUT", "MIX로 원음과 처리음을 섞고 OUTPUT으로 합친 신호의 레벨을 맞춥니다. 포화를 바꾸지 않고 음량을 맞추려면 OUTPUT을 사용합니다.",
                         "MIX blends the dry and processed paths. OUTPUT sets their combined level in dB without changing stage saturation."}
    }));
    pages.push_back(page(l, "PREAMP PRESETS",
        "프리셋은 장비의 음색을 참고해 구동 단계, EQ, 배음, 헤드룸을 함께 설정합니다. 불러온 뒤에도 각 값을 조절할 수 있습니다.",
        "These equipment-inspired settings combine stage gain, EQ, harmonics and headroom. All controls remain editable.", {
        {"Neve 1073 / Transformer Body", "저중역을 두껍게 하고 완만한 포화와 짝수·홀수 배음을 섞습니다.",
                                         "Adds low-mid weight with gradual saturation and a mix of even and odd harmonics."},
        {"API 512c / Forward Punch", "넓은 중역과 홀수 배음으로 피킹의 윤곽을 살립니다.",
                                     "Emphasises broad mids and odd harmonics for a defined pick attack."},
        {"Universal Audio SOLO/610 / Tube Bloom", "두 단을 차례로 구동해 짝수 배음을 더하고 지속음을 부드럽게 눌러 줍니다.",
                                                  "Runs two stages in series for extra even harmonics and gentle compression of sustained notes."},
        {"Grace Design m101 / Clean Headroom", "EQ를 평탄하게 두고 별도 배음을 끕니다. 큰 헤드룸으로 포화를 줄입니다.",
                                               "Uses flat EQ, no added harmonics and higher headroom for a cleaner signal."}
    }));
    auto stage = common[stages];
    stage.intro = translated(l,
        "Tone & routing의 Active stages 안에서 Stage enabled가 켜진 단만 순서대로 동작합니다. Drive와 Level은 dB, Low cut과 High cut은 Hz입니다.",
        "Only enabled stages within Active stages run, in numerical order. Drive and Level use dB. Low cut and High cut use Hz.");
    pages.push_back(std::move(stage));
    auto colour = common[harmonic];
    colour.intro = translated(l,
        "Harmonics를 올리면 별도 배음이 들립니다. Harmonic excitation은 dB, 두 컷 필터는 Hz입니다. Clipped path blend는 배음량과 독립적으로 작동합니다.",
        "Raise Harmonics to hear the parallel generator. Excitation uses dB and the cut filters use Hz. Clipped path blend is independent of the added harmonics.");
    pages.push_back(std::move(colour));
    auto emphasis = common[focus];
    emphasis.intro = translated(l,
        "Focus drive(dB)가 0이면 해당 대역의 강조와 후단 보정이 꺼집니다. Focus frequency(Hz)와 Q로 포화에 강조할 대역을 정합니다.",
        "Focus frequency (Hz) and Q select the band feeding saturation. At 0 dB Focus drive, both emphasis and its post correction are neutral.");
    pages.push_back(std::move(emphasis));
    auto feel = common[touch];
    feel.intro = translated(l,
        "피킹과 지속음에 따른 게인 변화는 dB, 반응 시간은 ms입니다. Edge response는 Edge smoothing을 올릴 때 작동합니다.",
        "Gain changes use dB and timing controls use ms. Raise Edge smoothing to hear the effect of Edge response.");
    pages.push_back(std::move(feel));
    pages.push_back(page(l, "Tone & routing",
        "포화단 수와 그 뒤의 3밴드 EQ를 설정합니다. Input shaping은 포화 전에, Output & clean EQ는 처리음과 원음의 합산 전에 작동합니다.",
        "Sets the stage count and the three-band EQ after the stages. Input shaping precedes saturation. Output & clean EQ shapes the two paths before MIX.", {
        {"Active stages", "앞에서부터 사용할 단을 1~4개로 정합니다. 범위 밖의 단은 켜 두어도 처리하지 않습니다.",
                          "Selects the first one to four stages. Stages outside this count are skipped even when enabled."},
        {"Bass / Treble", "전면과 같은 저역·고역 셸프입니다. Bass frequency와 Treble frequency(Hz)는 입력과 출력 EQ도 공유합니다.",
                          "These are the front-panel shelves. Bass frequency and Treble frequency (Hz) are shared with the input and output EQ."},
        {"Middle", "중역을 ±18 dB 조절합니다. Mid frequency(Hz)는 중심 주파수이고 Mid Q를 높일수록 좁은 대역이 바뀝니다.",
                   "Boosts or cuts mids by up to 18 dB. Mid frequency selects the centre in Hz. Higher Mid Q narrows the band."}
    }));
    pages.push_back(common[input]);
    pages.push_back(common[output]);
    pages.push_back(common[curve]);
    pages.push_back(moduleIO(l, Kind::preamp));
    return pages;
}

std::vector<Article> namPages(HelpLanguage l)
{
    return {page(l, "NAM capture", "기타 신호에 .nam 파일의 학습된 응답을 적용합니다. Amp FX와 독립적으로 배치합니다.",
        "Applies a learned response from a .nam file. Place this pedal anywhere in the chain, independently of Amp FX.", {
        {"LOAD NAM", "표준 모노 WaveNet, LSTM, Linear 모델을 엽니다. 좌우 채널은 별도로 처리합니다. 표시된 주파수는 모델의 샘플레이트이며 SRC는 자동 변환을 뜻합니다. 정보가 없는 구형 파일은 48 kHz로 간주합니다.",
         "Opens standard mono WaveNet, LSTM and Linear models. Each channel runs independently. SRC indicates conversion to the displayed capture rate. Older files without a rate use 48 kHz."},
        {"INPUT / OUTPUT", "INPUT으로 모델을 구동하는 레벨과 포화 정도를 조절합니다. OUTPUT은 처리 후 음량입니다. 모델에 캐비넷이 이미 포함돼 있으면 Cabinet이나 IR을 추가할 필요가 없습니다.",
         "INPUT changes the level driving the model and its saturation. OUTPUT trims the result. A full rig capture can already include a cabinet and microphone."},
        {"CLEAR", "이 슬롯에서만 모델을 해제합니다. 파일이 없으면 모델 처리 없이 통과합니다. 원본 파일은 그대로 두며 저장한 페달·Rig·DAW 세션에는 모델 사본이 포함됩니다.",
         "Removes this slot’s model without deleting the original file. An empty pedal passes audio through. Pedal presets, rigs and host sessions embed the model."}
    }), moduleIO(l, Kind::nam)};
}

std::vector<Article> irPages(HelpLanguage l)
{
    return {
        page(l, "IR / WAV",
            "불러온 WAV를 임펄스 응답으로 사용해 기타 소리에 그 응답을 입힙니다. Mic A와 Mic B는 서로 다른 파일을 담는 두 슬롯입니다.",
            "Convolves your guitar signal with the impulse response in a WAV file. Mic A and Mic B each hold one response.", {
            {"LOAD MIC A IR / LOAD MIC B IR", "각 슬롯에 모노 또는 스테레오 WAV를 불러옵니다. 파일당 최대 10초·32 MB, 체인 전체 64 MB입니다. Rig와 모듈 프리셋에 원본이 함께 저장됩니다.",
                                             "Loads a mono or stereo WAV into the selected slot. Limits are 10 seconds and 32 MB per file, with 64 MB across the chain. Rigs and gear presets embed the source files."},
            {"A / B blend", "두 파일이 있으면 0은 A만, 0.5는 같은 비율, 1은 B만 사용합니다. 한 파일만 있으면 이 값과 무관하게 그 파일을 사용합니다.",
                            "With two files, 0 selects A, 0.5 gives equal weights and 1 selects B. A single loaded file receives full weight at any setting."},
            {"IR A gain / IR B gain", "각 응답의 출력 레벨을 −36~+18 dB 범위에서 맞춥니다. Mic A와 Mic B의 같은 노브에 연결됩니다.",
                                       "Trims each response from −36 to +18 dB. These are the same controls as the gain knobs in Mic A and Mic B."},
            {"Low cut / High cut", "두 경로를 합친 뒤 처리음의 저역과 고역을 줄입니다. 단위는 Hz입니다. 파일이 없을 때도 필터는 작동합니다.",
                                   "Filter the combined wet path in Hz. Low cut removes bass and High cut removes treble. Both remain active with no file loaded."},
            {"MIX", "0은 원음, 1은 두 IR과 필터를 거친 처리음입니다. A / B blend는 처리음 안에서만 비율을 정합니다.",
                    "0 gives the dry signal and 1 gives the filtered IR output. A / B blend sets the balance within the wet path."}
        }),
        page(l, "Mic A / Mic B",
            "각 마이크 메뉴에서 파일 정보와 적용 길이를 확인합니다. 적용 길이는 편집한 구간에 해당 슬롯의 지연을 더한 값입니다.",
            "Open either mic panel for file details and the active length. This includes the edited section and that slot’s added delay.", {
            {"IR A polarity / IR B polarity", "Invert는 선택한 응답의 극성을 뒤집습니다. 두 파일을 섞을 때 저역이나 특정 대역의 상쇄가 달라집니다.",
                                              "Invert reverses the sign of one response. With both files mixed this changes how their frequencies reinforce or cancel."},
            {"IR A delay / IR B delay", "선택한 슬롯에 0~100 ms 지연을 더합니다. 먼저 도착하는 응답을 늦춰 두 마이크의 시간차를 맞춥니다.",
                                        "Adds 0–100 ms to one slot. Delay the earlier response to align the two arrivals."},
            {"Mic A stereo balance / Mic B stereo balance", "0은 중앙입니다. 음수는 오른쪽을 줄이고 양수는 왼쪽을 줄입니다.",
                                                             "Zero is centred. Negative values attenuate the right channel and positive values attenuate the left."},
            {"Mic A mute / Mic B mute", "선택한 슬롯의 소리만 끕니다. Mute가 켜져 있으면 Solo를 켜도 들리지 않습니다.",
                                         "Silences that slot. Mute takes priority over Solo."},
            {"Mic A solo / Mic B solo", "Solo가 켜진 슬롯만 들립니다. 두 파일이 있으면 A / B blend의 비율이 유지되므로 해당 슬롯의 비율이 0이면 무음입니다.",
                                         "Only soloed slots pass. With two files, A / B blend still applies. A slot at zero weight remains silent even when soloed."},
            {"REMOVE IR FROM THIS MIC", "선택한 슬롯에서 응답을 제거합니다. 디스크의 원본 WAV는 유지됩니다.",
                                        "Clears that slot and leaves the original WAV on disk."}
        }),
        page(l, "IR editing",
            "두 파일에 공통으로 적용하는 편집 설정입니다. 변경한 응답이 준비되면 재생 중에도 약 20 ms에 걸쳐 전환됩니다.",
            "These edits affect both source files. Once a new response is ready, playback crossfades to it over about 20 ms.", {
            {"Trim start", "원본의 시작에서 건너뛸 길이(ms)입니다. 앞부분을 과하게 자르면 첫 어택도 사라집니다.",
                           "Skips this many milliseconds at the start of each file. Trimming past the first arrival removes its attack."},
            {"Maximum length", "잘라낸 시작점부터 사용할 최대 길이입니다(10~10,000 ms). IR A delay와 IR B delay로 더한 지연은 이 길이에 포함되지 않습니다.",
                               "Limits the retained section to 10–10,000 ms from the trim point. The delay for each slot is added separately."},
            {"Start fade / End fade", "사용 구간의 시작과 끝에 각각 0~100 ms 페이드를 적용합니다. 시작 페이드는 어택을 부드럽게 하고 끝 페이드는 절단음을 줄입니다.",
                                      "Fade the retained section in and out over 0–100 ms. The start fade softens the attack. The end fade smooths an abrupt cutoff."},
            {"Normalize", "Peak는 편집한 각 응답의 가장 큰 피크를 기준으로 페이드 전에 레벨을 맞춥니다. 두 채널의 상대 크기는 유지됩니다.",
                          "Peak scales each trimmed response by its highest peak before the fades, preserving the relative channel levels."},
            {"IR channels", "Stereo는 좌우 응답을 각각 적용합니다. Mono sum은 좌우 평균, Left to both와 Right to both는 한쪽 응답을 양쪽에 사용합니다. Swap L / R은 좌우를 바꿉니다. 모노 파일은 양쪽에 적용됩니다.",
                            "Stereo applies each side independently. Mono sum averages the two responses. Left to both and Right to both copy one side to both channels. Swap L / R exchanges them. Mono files apply to both sides."},
            {"Convolution", "Uniform은 256샘플, Non-uniform은 긴 꼬리에 1,024샘플 단위를 사용합니다. 두 방식 모두 추가 알고리즘 지연은 0샘플입니다. 긴 IR은 Non-uniform으로 부하를 줄일 수 있습니다.",
                            "Uniform uses 256-sample partitions. Non-uniform uses 1,024-sample partitions for the long tail and can reduce CPU use on long responses. Both add zero algorithmic latency."},
            {"More controls / Bypass trails", "켜면 페달을 꺼도 이미 입력된 소리의 꼬리가 끝까지 남습니다. 이후 연주는 원음으로 통과합니다.",
                                              "When enabled, switching the pedal off lets the existing response decay while new notes pass dry."}
        }),
        moduleIO(l, Kind::ir)};
}

std::vector<Article> ampPages(HelpLanguage l)
{
    const auto &common = sharedPages(l);
    std::vector<Article> pages;
    pages.push_back(page(l, translated(l, "앰프 전면 노브", "Amp front-panel knobs"),
        "AMP PRESETS에서 장비를 고른 뒤 Gain과 Master drive로 프리앰프와 마스터단의 포화를 따로 조절합니다.",
        "Choose a voice in AMP PRESETS. Gain and Master drive control saturation in different stages.", {
        {"Gain / Drive", "장비 프로필에서는 Gain이 여러 설정을 연동합니다. Amp Gain profile이 Manual이면 전면에 첫 Stage의 Drive가 표시됩니다.", "Gain tracks several settings in an equipment profile. Manual shows Stage 1 Drive on the front panel."},
        {"Bass / Middle / Treble", "저역 셸프, 중역 벨, 고역 셸프의 증감량입니다. Tone & routing에서 주파수와 회로 안의 EQ 위치를 정합니다.", "Adjust low shelf, mid bell and high shelf gain. Tone & routing sets their frequencies and where this EQ sits in the stage chain."},
        {"Harmonics", "Stage 클리핑과 별도로 생성한 배음을 더합니다. Harmonic character에서 짝수·홀수 배음과 입자감을 조절합니다.", "Adds harmonics alongside stage clipping. Harmonic character adjusts the even, odd and higher-order content."},
        {"Master drive", "마지막 포화단으로 보내는 게인입니다. 올리면 피크가 더 눌리고 배음이 달라집니다. Master blend로 그 효과를 섞습니다.", "Drives the final saturation stage. Increasing it changes peak compression and harmonics. Master blend controls how much of this stage you hear."},
        {"OUTPUT", "앰프 음색을 만든 뒤 다음 모듈로 보내는 최종 레벨입니다.", "Sets the final level sent to the next module after the amp tone is formed."}
    }));
    pages.push_back(page(l, "Amp Gain", "AMP PRESETS의 장비별 프로필이 Gain 노브의 동작을 정합니다.", "The equipment profiles in AMP PRESETS determine what tracks the Gain knob.", {
        {"Amp Gain profile", "Manual은 첫 Stage의 게인을 직접 조절합니다. 장비 프로필에서는 전면 Gain이 연동 노브가 됩니다.", "Manual gives direct control of first-stage drive. An equipment profile assigns the front knob to linked Gain."},
        {"Amp Gain · Applied", "0~10 중 5는 직접 편집한 기준 음색입니다. Stage·마스터·EQ 등을 개별 편집할 수 있으며 연동된 노브의 Applied가 실제 적용값입니다.", "5 on the 0–10 scale is your edited base tone. Individual controls remain editable. Applied shows the effective value on controls tracked by Gain."},
        {"Fender ’65 Deluxe Reverb / ’57 Custom Deluxe", "’65는 첫 단의 구동과 Bright, 마스터, 지속음 압축을 연동합니다. ’57은 두 단과 마스터가 함께 포화되는 트위드 브레이크업에 초점을 둡니다.", "The ’65 tracks first-stage drive, Bright, master drive and sag. The ’57 drives two stages and the master together for tweed breakup."},
        {"Marshall JCM800 2203 / VOX AC30 Top Boost", "JCM800은 두 Stage와 Tight·Bright를 연동합니다. AC30은 첫 단의 구동과 Bright, 마스터, 지속음 압축을 연동합니다.", "JCM800 tracks two stages, Tight and Bright. AC30 links its first stage, Bright, master drive and sag."},
        {"Soldano SLO-100 / MESA Dual Rectifier", "SLO는 세 Stage, Rectifier는 네 Stage의 게인이 연동됩니다. 둘 다 Gain에 따라 포화 전 저역을 다듬습니다.", "SLO tracks three stage gains and Rectifier tracks four. Both shape the bass feeding the stages as Gain changes."}
    }));
    pages.push_back(common[stages]);
    auto ampHarmonics = common[harmonic];
    for (auto &entry : ampHarmonics.entries)
        if (juce::String(entry.title) == "Clipped path blend")
            entry.body = translated(l, "프리앰프와 마스터(Presence·Depth 포함)를 모두 거친 소리와 Stage 직전 신호를 섞습니다. 이 혼합 뒤에 Harmonics가 더해집니다.",
                                       "Blends the preamp and master output, including Presence and Depth, with the signal entering the stages. Harmonics are added after this blend.");
    pages.push_back(std::move(ampHarmonics));
    pages.push_back(common[focus]);
    pages.push_back(common[touch]);
    auto routing = common[tone];
    routing.intro = translated(l, "프리앰프의 Stage 수와 3밴드 EQ 위치를 정합니다.", "Sets the number of preamp stages and the position of the three-band EQ.");
    routing.entries.push_back({"Tone position", translated(l, "Tone routing이 Use tone position일 때 EQ를 첫 Stage 앞이나 전체 Stage 뒤에 둡니다.", "With Use tone position selected, places the EQ before the first stage or after all preamp stages.")});
    routing.entries.push_back({"Tone routing", translated(l, "After stage 1~4로 특정 단 뒤에 EQ를 삽입합니다. 선택한 단이 Active stages보다 뒤라면 마지막 활성 단 뒤에 둡니다.", "After stage 1–4 inserts the EQ after that stage, capped at the active stage count.")});
    pages.push_back(std::move(routing));
    auto shaping = common[input];
    shaping.entries.push_back({"Tight frequency / Tight low reduction", translated(l, "포화 전 저역 셸프의 주파수와 감쇠량입니다. 저음을 덜 밀어 넣으면 팜뮤트가 덜 뭉개집니다.", "Set the frequency and cut of the low shelf before clipping. Cutting bass can tighten palm-muted notes.")});
    shaping.entries.push_back({"Bright frequency / Bright", translated(l, "포화 전 고역 셸프의 주파수와 증감량입니다. 피킹의 고역이 왜곡을 구동하는 정도를 바꿉니다.", "Set the frequency and gain of the pre-saturation high shelf, changing how strongly pick transients drive clipping.")});
    pages.push_back(std::move(shaping));
    pages.push_back(page(l, "Master stage", "프리앰프 Stage를 지난 신호에 마지막 포화와 EQ를 적용합니다.", "Applies final saturation and voicing after the preamp stages.", {
        {"Master drive / Master curve", "마스터 포화단의 입력 게인과 파형 변환 곡선입니다. Custom은 Stage와 같은 9점 곡선을 사용합니다.", "Set the drive and transfer curve of the master stage. Custom uses the same nine points as the preamp stages."},
        {"Master hardness / Positive threshold / Negative threshold", "Hardness는 곡선의 구동 강도, 두 Threshold는 양·음 반주기의 포화 기준을 조절합니다.", "Hardness controls how strongly the curve is driven. The two thresholds set the limiting references for the positive and negative halves."},
        {"Master bias / Master asymmetry", "Bias는 곡선 입력의 중심을 옮기고 Asymmetry는 양·음의 제한 기준을 반대 방향으로 움직입니다.", "Bias offsets the curve input. Asymmetry changes the positive and negative limiting references in opposite directions."},
        {"Master blend", "마스터 포화단 직전 신호와 포화 후 신호를 섞습니다.", "Blends the signal entering the master stage with its saturated output."},
        {"Presence / Presence frequency", "마스터 뒤 고역 셸프의 증감량과 기준 주파수입니다.", "Set high-shelf gain and frequency after master saturation."},
        {"Depth / Depth frequency", "마스터 뒤 저역 셸프의 증감량과 기준 주파수입니다.", "Set low-shelf gain and frequency after master saturation."}
    }));
    pages.push_back(common[output]);
    pages.push_back(common[curve]);
    pages.push_back(moduleIO(l, Kind::amp));
    return pages;
}

std::vector<Article> reverbPages(HelpLanguage l)
{
    return {
        page(l, "Reverb",
            "원음 뒤에 공간의 반사와 잔향을 더합니다. 새 페달의 기본 음색은 Chamber입니다. 기본 체인에서는 POWER로 켭니다.",
            "Adds reflections and a decaying tail to the dry signal. New pedals start in Chamber. Use POWER to engage Reverb in the default chain.", {
            {"Type / VERB PRESETS", "Type은 현재 노브 값을 유지하면서 잔향의 종류를 바꿉니다. VERB PRESETS에서 장비를 고르면 타입과 추천 설정을 함께 불러옵니다.",
                                    "Type changes the reverb while retaining the knob settings. An equipment preset loads both a type and its suggested settings."},
            {"Size", "내부에서 소리가 되돌아오는 간격을 바꿉니다. 올리면 공간이 더 크게 들립니다. Classic의 Legacy에서는 잔향 길이에도 영향을 줍니다.",
                     "Changes the spacing of internal returns. Increase it for a larger space. In Classic with Legacy, it also affects tail length."},
            {"Decay (s) / Decay / nominal RT60", "중역 잔향이 60 dB 줄어드는 목표 시간입니다(0.1~20초). TARGET RT60은 대역별 목표값입니다. 실제 길이는 필터와 타입에 따라 달라집니다.",
                                               "Sets a 0.1–20 second target for the mids to decay by 60 dB. TARGET RT60 shows the targets by band. Filters and reverb type affect the actual decay."},
            {"Pre-delay (ms)", "원음 뒤에 잔향이 시작될 때까지 0~200 ms를 더합니다. 늘리면 피킹과 잔향 사이의 간격이 벌어집니다.",
                               "Adds 0–200 ms before the reverb begins. Increase it to separate the pick attack from the tail."},
            {"Algorithm", "Classic에서만 Legacy, Chamber network, Diffuse plate를 선택합니다. Legacy는 Decay, 입력 필터, 초기 반사, 대역별 감쇠와 확산 설정을 사용하지 않습니다.",
                          "Only Classic offers Legacy, Chamber network and Diffuse plate. Legacy bypasses Decay, input filtering, early reflections, decay bands and diffusion controls."}
        }),
        page(l, "Tail & diffusion",
            "Room과 Chamber는 짧고 조밀한 반사, Hall은 넓은 울림, Ambient는 천천히 퍼지는 잔향에 어울립니다.",
            "Room and Chamber suit close reflections, Hall gives a sense of scale, and Ambient creates a slowly spreading tail.", {
            {"Diffusion", "반사가 서로 섞이는 정도입니다. 올리면 개별 반사의 윤곽이 흐려지고 잔향이 매끄러워집니다.",
                          "Controls how much reflections merge. Higher values soften distinct echoes into a smoother tail."},
            {"Reflection density", "반사음의 분포와 내부 경로 간격을 바꿉니다. Plate와 Spring에는 별도의 탱크 설정이 있습니다.",
                                   "Adjusts the distribution of reflections and the spacing of internal paths. Plate and Spring have dedicated tank controls."},
            {"Build-up", "입력 확산 경로의 길이를 바꿔 잔향이 차오르는 속도를 조절합니다(0~150 ms).",
                         "Changes the length of the input diffusion paths and how quickly the tail develops, from 0 to 150 ms."},
            {"Rise shape", "Room·Chamber·Hall·Ambient에서 길고 짧은 경로의 비율을 바꿉니다. 올리면 긴 경로 쪽에 더 많은 신호가 들어갑니다.",
                           "Balances short and long paths in Room, Chamber, Hall and Ambient. Higher values feed more signal into the longer paths."},
            {"Damping", "고역이 잔향 안에서 줄어드는 정도입니다. 올리면 음 끝이 더 빨리 어두워집니다.",
                        "Controls high-frequency loss in the tail. Increase it for a darker decay."},
            {"Width", "잔향의 좌우 폭입니다. 0은 모노, 1은 원래의 스테레오 폭입니다.",
                      "Controls the stereo spread of the wet signal. Zero sums to mono and 1 preserves the full spread."}
        }),
        page(l, "Early reflections",
            "잔향이 퍼지기 전에 들리는 첫 반사음입니다. Room·Chamber·Hall·Ambient와 Classic의 두 네트워크 알고리즘에서 조절합니다.",
            "These are the first arrivals before the diffuse tail. Available in Room, Chamber, Hall, Ambient and both network algorithms in Classic.", {
            {"Early reflection level", "초기 반사의 레벨을 −60~+6 dB로 맞춥니다.", "Trims the initial reflections from −60 to +6 dB."},
            {"Early reflection pattern", "Compact는 촘촘한 반사, Wide는 넓은 간격, Slap은 뒤늦게 돌아오는 뚜렷한 반사를 만듭니다.",
                                         "Compact groups the arrivals closely. Wide spaces them out. Slap gives a distinct later return."},
            {"Early reflection spread", "초기 반사의 좌우 시간차와 레벨 차이를 조절합니다.", "Sets timing and level differences between the left and right early reflections."},
            {"Early to late blend", "0은 초기 반사만, 1은 후기 잔향만 출력합니다. 값이 1이면 초기 반사 레벨을 바꿔도 직접 들리지 않습니다.",
                                    "At 0 you hear the early reflections alone. At 1 only the late tail is heard, so Early reflection level has no direct effect."}
        }),
        page(l, "Plate tank / Spring tank",
            "Plate는 금속판처럼 조밀한 잔향을, Spring은 줄을 칠 때 튀어 오르는 듯한 스프링 울림을 만듭니다.",
            "Plate produces a dense metallic tail. Spring adds a bouncing, resonant response to the pick attack.", {
            {"Plate / Tank diffusion", "전면 Tank diffusion은 탱크 안에서 되돌아오는 잔향을 섞습니다. Plate tank의 Diffusion과 Build-up은 탱크로 들어가기 전의 확산을 조절합니다.",
                                       "The front-panel Tank diffusion controls scattering inside the feedback paths. Diffusion and Build-up in Plate tank shape the signal before it enters those paths."},
            {"Spring / Dwell", "스프링을 울리는 입력 강도입니다. 올리면 강한 피킹에 더 진한 포화가 생깁니다.",
                               "Sets how hard the input drives the springs. Increase it for stronger saturation on loud attacks."},
            {"Springs", "동시에 울리는 스프링 수를 1~3개로 정합니다. 한 개일 때는 가운데에서 울립니다.", "Selects one to three springs. A single spring is centred."},
            {"Dispersion", "주파수별로 돌아오는 시간의 차이를 바꿔 스프링 특유의 휘어지는 울림을 조절합니다.",
                           "Changes the timing differences between frequencies that give a spring its characteristic sweep."},
            {"Drip", "피킹 직후 짧고 밝게 튀는 소리를 강조합니다.", "Emphasises the short, bright splash immediately after the pick."}
        }),
        page(l, "Decay bands / Filtering",
            "Decay bands는 주파수에 따라 잔향이 사라지는 시간을 바꿉니다. Filtering은 잔향에 들어오고 나가는 주파수 범위를 정합니다.",
            "Decay bands set how long different frequencies ring. Filtering limits which frequencies enter and leave the reverb.", {
            {"Low decay ratio / High decay ratio", "중역 Decay에 대한 저역과 고역의 시간 배율입니다. 1보다 작으면 더 짧게 울립니다. 고역은 Damping의 영향도 받습니다.",
                                                   "Scale bass and treble decay relative to the midrange Decay. Values below 1 shorten the tail. Damping also shortens high-frequency decay."},
            {"Low crossover / High crossover", "각각 저역과 중역, 중역과 고역을 나누는 기준 주파수(Hz)입니다.",
                                              "Set the bass-to-mid and mid-to-treble boundaries in Hz."},
            {"Input low cut / Input high cut", "잔향에 들어가는 저음과 고음을 줄입니다(Hz). Classic의 Legacy에서는 적용되지 않습니다.",
                                               "Reduce bass and treble feeding the reverb in Hz. These filters are inactive in Classic with Legacy."},
            {"Low cut / High cut", "완성된 잔향의 저역과 고역을 잘라냅니다(Hz). 원음의 음색은 유지됩니다.",
                                   "Filter the low and high ends of the wet return in Hz. The dry tone is unchanged."}
        }),
        page(l, "Motion / Freeze & trails",
            "Motion은 Room·Chamber·Hall·Ambient·Plate에 표시됩니다. Freeze와 Bypass trails는 모든 타입에서 사용할 수 있습니다.",
            "Motion is available in Room, Chamber, Hall, Ambient and Plate. All types support Freeze and Bypass trails.", {
            {"Mod rate / Mod depth", "Mod rate는 내부 지연이 흔들리는 속도(0.03~4 Hz), Mod depth는 흔들리는 폭입니다. 깊이가 0이면 변조가 없습니다.",
                                     "Mod rate sets the speed of delay variation from 0.03 to 4 Hz. Mod depth sets its amount. At zero depth there is no modulation."},
            {"Freeze", "기존 잔향을 붙잡고 새 음이 들어가는 것을 막습니다. 해제하면 다시 새 소리를 받아 감쇠합니다. Classic은 알고리즘마다 유지 특성이 다릅니다.",
                       "Sustains the current tail and stops fresh input. Release Freeze to resume normal input and decay. Hold behaviour varies among Classic algorithms."},
            {"Bypass trails", "페달을 끌 때 기존 잔향이 계속 들리게 합니다. 새 음은 원음으로 통과합니다. Freeze를 켜 두면 잔향이 계속 남을 수 있습니다.",
                              "Lets the current tail ring out when you switch the pedal off. New notes pass dry. Freeze can keep the tail sounding."}
        }),
        page(l, "Ducking",
            "원음이 클 때 잔향을 줄여 피킹을 또렷하게 유지합니다. Ducking이 0이면 감쇄하지 않습니다.",
            "Reduces the reverb while you play to keep the pick attack clear. Zero Ducking disables attenuation.", {
            {"Ducking detector", "Legacy instantaneous는 좌우의 순간 입력에 바로 반응합니다. Envelope는 더 큰 쪽의 레벨을 따라 양쪽 잔향을 함께 조절합니다.",
                                 "Legacy instantaneous responds to each channel separately. Envelope follows the louder input and controls both returns together."},
            {"Ducking", "입력에 따라 잔향을 줄이는 양입니다. 올릴수록 연주 중 잔향이 더 작아집니다.", "Sets how much the wet signal recedes as the input gets louder."},
            {"Duck threshold", "Envelope에서 감쇄를 시작할 입력 레벨(dB)입니다.", "Sets the input level in dB where Envelope starts ducking."},
            {"Duck attack / Duck release", "Envelope에서 입력이 커질 때 잔향을 줄이는 시간과 작아질 때 복귀하는 시간(ms)입니다.",
                                          "In Envelope, set how quickly the reverb ducks and returns as the input rises and falls, in ms."}
        }),
        page(l, "Dry / Wet",
            "Reverb levels는 MIX 한 개로 원음과 잔향을 섞거나 두 레벨을 독립적으로 조절하는 설정입니다.",
            "Reverb levels lets you use one MIX control or adjust the dry signal and reverb independently.", {
            {"Separate Dry / Wet", "현재 두 레벨을 유지하면서 Dry와 Wet으로 분리합니다. Dry는 원음, Wet은 잔향입니다. 각 레벨은 0~1입니다.",
                                   "Splits MIX into Dry and Wet without changing either level. Each control ranges from 0 to 1."},
            {"Combine Dry / Wet", "두 레벨을 유지하면서 MIX와 Linked level로 합칩니다. Dry 0.6, Wet 0.4이면 MIX는 40%, Linked level은 1입니다.",
                                  "Rejoins the controls while retaining their levels. Dry 0.6 and Wet 0.4 give 40% MIX and a Linked level of 1."},
            {"MIX / Linked level", "MIX는 잔향의 비율입니다. 연결 상태의 Input / output에서 Linked level로 전체 양을 조절합니다. 각 경로는 최대 1로 제한됩니다.",
                                  "MIX sets the wet proportion. In linked mode, Input / output offers Linked level for the combined amount. Each path is capped at 1."},
            {"Wet trim", "원음과 섞기 전 잔향만 −24~+12 dB 조절합니다. 분리 상태에서도 적용됩니다.",
                         "Trims only the reverb by −24 to +12 dB before mixing. Also works with separate levels."},
            {"INPUT / OUTPUT / Polarity / POWER", "INPUT과 OUTPUT은 모듈 전후 게인(dB)입니다. Polarity는 전체 출력의 극성을 뒤집고 POWER는 페달을 켜거나 끕니다.",
                                                  "INPUT and OUTPUT set gain in dB before and after the module. Polarity inverts the whole output. POWER engages or bypasses the pedal."}
        })};
}


std::vector<Article> delayPages(HelpLanguage l)
{
    return {
        page(l, translated(l, "딜레이 전면 노브", "Delay front-panel knobs"),
             "Time은 에코 간격, Feedback은 되돌아오는 반복량을 정합니다. 전면의 레벨 노브는 모드에 따라 Dry·Wet 두 개 또는 MIX 한 개로 표시됩니다.",
             "Time sets the echo interval and Feedback sets how much returns to the delay. The front panel shows either separate Dry and Wet knobs or a single MIX knob.", {
            {"Time", "Tempo sync가 Off일 때 기본 에코 간격을 ms로 정합니다. Multi-tap에서는 각 탭이 자체 시간이나 음표를 사용합니다.", "Sets the base echo interval in milliseconds with Tempo sync off. Multi-tap uses each tap’s own time or note value."},
            {"Tempo sync / Division", "동기를 켜고 Division에서 음표를 고릅니다. 점음표는 기본 길이의 1.5배, T(트리플렛·셋잇단음표)는 2/3입니다. 120 BPM에서 1/8은 250 ms, 1/8 T는 약 167 ms입니다. 호스트 템포가 없으면 Internal BPM을 사용합니다.", "With sync on, select a note in Division. Dotted notes last 1.5 times the straight value and T (triplet) notes last two thirds. At 120 BPM, 1/8 is 250 ms and 1/8 T is about 167 ms. Internal BPM supplies the tempo when the host supplies none."},
            {"Feedback", "에코를 다시 딜레이에 보내는 양입니다. 0이면 첫 에코 또는 지정한 탭만 들리고, 올릴수록 반복이 오래갑니다.", "Sets how much echo returns to the delay line. At zero you hear the first echo or the programmed taps. Higher settings extend the repeats."},
            {"Ducking", "연주하는 동안 에코의 출력만 낮추는 양입니다. 0이면 덕킹이 꺼집니다.", "Turns the echo output down while you play. Zero disables ducking."},
            {"Dry", "직접음 레벨입니다. 100%는 원래 크기, 0%는 에코만 듣는 센드/리턴 설정입니다.", "Sets direct level. 100% passes the direct signal at unity. Use 0% on an echo-only return."},
            {"Wet", "에코 출력 레벨입니다. Dry와 독립적이어서 원음 크기를 유지하면서 에코만 올릴 수 있습니다. 둘 다 0%면 출력이 무음입니다.", "Sets echo level independently of Dry. Raise it to add echoes at a fixed direct level. Both at 0% silence the engaged slot."},
            {"MIX", "합친 모드에서 에코의 비율을 조절합니다. 0%는 원음만, 50%는 두 경로에 같은 레벨, 100%는 에코만 보냅니다.", "In combined mode, sets the wet share. At 0% only the direct signal passes, at 50% both paths have equal gain, and at 100% only echoes pass."}
        }),
        page(l, translated(l, "Dry/Wet 분리·합치기", "Dry/Wet · Combine / Separate"),
             "딜레이 하단 설정 목록의 첫 버튼이 전면 노브를 바꿉니다. 버튼에는 누르면 실행할 동작이 표시됩니다.",
             "The first button in the delay’s bottom row of settings switches the front-panel controls. Its label shows the action it will perform.", {
            {"Combine Dry / Wet", "합치기 버튼입니다. Dry 80%와 Wet 40%를 합치면 두 레벨은 그대로이고 MIX에는 에코 비율인 약 33%가 표시됩니다.", "Combines Dry and Wet into one MIX knob. With Dry at 80% and Wet at 40%, MIX reads about 33% wet and both paths keep their levels."},
            {"Separate Dry / Wet", "분리하기 버튼입니다. 현재 들리는 레벨을 두 노브에 표시합니다. 위 예에서 MIX를 50%로 돌린 뒤 분리하면 Dry와 Wet은 각각 60%입니다.", "Reopens the two knobs at their current levels. In the example above, turning MIX to 50% before separating gives Dry 60% and Wet 60%."},
            {"Input / output → Linked level", "합친 모드의 레벨 합계입니다. 기본 1×는 100%이며 위 예에서는 1.2×입니다. 한 경로가 100% 한도에 닿으면 MIX 비율을 유지하도록 두 경로를 함께 제한합니다. 둘 다 0%에서 합치면 무음이 유지됩니다. Linked level을 올리면 다시 소리가 납니다.", "Sets the combined level. The default 1× is 100%, and the example uses 1.2×. If a path would exceed 100%, both gains scale down together to preserve the MIX ratio. Combining two muted paths keeps them silent. Raise Linked level to hear them again."},
            {"Delay levels · Logic automation", "Logic에서 같은 슬롯의 Mix 자동화는 합친 모드의 MIX 비율, 분리 모드의 Wet 레벨을 조절합니다. Delay Dry는 분리 모드의 원음 레벨을 조절합니다.", "In Logic, slot Mix automation controls the MIX ratio when combined and the Wet level when separate. Delay Dry controls the direct level in separate mode."}
        }),
        page(l, "DELAY PRESETS", "Echo character의 세 프리셋은 에코의 EQ·포화·테이프 흔들림을 설정합니다. 시간, Feedback, 라우팅, Dry/Wet은 유지합니다.",
             "The three Echo character presets set echo EQ, saturation and tape motion while retaining timing, feedback, routing and dry/wet levels.", {
            {"Clean Digital", "첫 에코와 반복 대역을 20 Hz~20 kHz로 넓게 열고 포화와 흔들림을 끕니다. 피킹의 윤곽이 반복에서도 선명합니다.", "Opens both bands to 20 Hz–20 kHz and sets saturation and motion to zero for clear pick attacks."},
            {"Analog Echo", "첫 에코는 100 Hz~3.6 kHz에 포화 6 dB, 피드백은 170 Hz~2.4 kHz에 8 dB입니다. 반복될수록 더 어둡고 둥글어집니다.", "The first echo uses 100 Hz–3.6 kHz and 6 dB of drive. The loop uses 170 Hz–2.4 kHz and 8 dB, making successive echoes darker and rounder."},
            {"Tape Echo", "첫 에코는 55 Hz~8.5 kHz에 포화 3 dB, 피드백은 95 Hz~5.2 kHz에 4 dB입니다. Wow와 Flutter가 느리고 빠른 피치 흔들림을 겹칩니다.", "The first echo uses 55 Hz–8.5 kHz and 3 dB of drive. The loop uses 95 Hz–5.2 kHz and 4 dB. Wow and flutter add slow and fast pitch movement."}
        }),
        page(l, "Timing & routing", "라우팅에 따라 실제로 쓰는 시간 노브가 달라집니다.", "Routing determines which time controls are active.", {
            {"Routing · Stereo / Mono", "Stereo는 좌우 입력을 따로 지연합니다. Mono는 좌우 입력의 평균을 양쪽에 같은 기본 시간으로 보냅니다.", "Stereo delays the two inputs separately. Mono feeds their average to both channels using the same base time."},
            {"Routing · Ping-pong / Multi-tap", "Ping-pong은 모노 입력을 왼쪽에서 시작해 반복마다 반대편으로 보냅니다. Multi-tap은 지정한 여러 시점의 에코를 합칩니다.", "Ping-pong starts the summed input on the left and sends each repeat to the opposite side. Multi-tap combines echoes at several programmed times."},
            {"Triplet division", "전면 Division에서 1/16 T, 1/8 T, 1/4 T, 1/2 T를 고를 수 있습니다. Logic 자동화에서는 Triplet division이 셋잇단음표를 지정하고 Use Division은 기존 Division 자동화를 따릅니다.", "The front Division menu includes 1/16 T, 1/8 T, 1/4 T and 1/2 T. In host automation, Triplet division selects one of these or Use Division to follow the original Division lane."},
            {"Right time / Right offset", "Stereo와 Ping-pong에서 Offset from left는 기본 시간에 Right offset(ms)을 더합니다. Independent는 오른쪽의 Right time(ms)을 그대로 사용합니다.", "In Stereo and Ping-pong, Offset from left adds Right offset in milliseconds to the base time. Independent uses the right-hand Right time in milliseconds."},
            {"Time changes", "Pitch glide는 시간을 움직일 때 피치가 휘고, Crossfade는 기존 시간과 새 시간의 에코를 짧게 교차시킵니다.", "Pitch glide bends pitch when time changes. Crossfade briefly blends the old and new delay times."},
            {"Active taps / Tap 1–4", "Multi-tap에서 앞쪽부터 사용할 탭 수를 정합니다. Tap level은 탭 볼륨, Tap pan은 좌우 위치입니다.", "Sets how many taps play in Multi-tap mode, starting with Tap 1. Tap level sets each tap’s gain and Tap pan sets its stereo position."},
            {"Tap 1 division / Tap 2 division / Tap 3 division / Tap 4 division", "각 Tap 설정에서 Milliseconds를 고르면 Tap time의 ms 값, 음표를 고르면 템포에 맞춘 시간을 사용합니다. 한 탭은 ms, 다른 탭은 점음표나 트리플렛으로 설정할 수 있습니다. 전면 Tempo sync와 독립적이며 최대 지연은 3900 ms입니다.", "Choose Milliseconds to use Tap time, or choose a note to follow tempo. Each tap can use milliseconds, straight, dotted or triplet notes independently of the front Tempo sync switch. The maximum interval is 3900 ms."}
        }),
        page(l, "First echo", "새로 들어온 신호가 처음 에코가 될 때의 음색입니다.", "Shapes newly recorded input on its way to the first echo.", {
            {"Echo colour path", "Independent는 첫 에코에 전용 EQ와 포화를 한 번 적용합니다. Legacy는 첫 에코부터 Repeat EQ를 사용하고 첫 에코 전용 노브는 쉬게 됩니다.", "Independent applies the first-echo EQ and saturation to new input once. Legacy uses repeat EQ from the first echo onward and bypasses the first-echo controls."},
            {"First echo low cut / First echo high cut", "Low cut을 올리면 첫 에코의 저역이 줄고, High cut을 내리면 고역이 부드러워집니다. 이 음색이 다음 반복의 출발점입니다.", "Raise low cut to thin the first echo or lower high cut to soften its top end. This coloured signal is the starting point for subsequent repeats."},
            {"First echo saturation / First echo curve", "첫 에코에 넣을 포화량과 곡선입니다. 0 dB는 포화가 꺼집니다. Tanh·Atan은 완만하고 Hard clip은 피크를 단단히 제한하며 Foldback은 파형을 접습니다.", "Set the drive and curve on the first echo. At 0 dB saturation is off. Tanh and Atan round peaks, Hard clip limits them sharply, and Foldback folds the waveform."}
        }),
        page(l, "Repeats & colour", "딜레이에서 나온 소리가 되돌아갈 때마다 적용되는 설정입니다.", "These controls shape the feedback loop and the stereo echo output.", {
            {"Repeat low cut / Repeat high cut", "Low cut은 되돌아가는 소리의 저역, High cut은 고역을 줄입니다. 여러 번 통과하면 감쇠가 누적됩니다.", "Low cut removes bass and high cut removes treble from the returning signal. Their effect accumulates over successive passes."},
            {"Repeat saturation / Repeat saturation curve", "되먹임 신호에 적용하는 포화량과 곡선입니다. Independent에서 첫 에코를 그대로 두고 이후 반복에만 왜곡을 더할 수 있습니다.", "Set the amount and curve of saturation on recirculated audio. In Independent mode this can add distortion to later echoes while keeping the first echo clean."},
            {"Feedback limit", "루프에 되돌려 보내는 비율의 상한(0~99.95%)입니다. 일반 반복은 Feedback과 상한 중 낮은 값을 사용합니다. Freeze에서도 이 상한이 적용됩니다. 예를 들어 60%면 Freeze 중에도 반복이 점점 작아집니다. 0%에서는 새 입력의 첫 에코 또는 지정된 탭만 들립니다.", "Caps the loop return at 0–99.95%. Normal repeats use the lower of Feedback and this ceiling. Freeze also obeys the ceiling, so at 60% even held repeats decay. At 0% an incoming note plays only its first echo or programmed taps."},
            {"Cross feedback", "반대쪽 채널로 되돌리는 비율입니다. Ping-pong은 항상 전량을 반대편으로 보냅니다.", "Sets the fraction fed back into the opposite channel. Ping-pong always sends the full return across."},
            {"Width", "에코 출력의 스테레오 폭입니다. 0은 모노 합산, 1은 원래 에코 폭입니다.", "Sets echo output width. 0 sums to mono and 1 preserves the full stereo image."},
            {"Freeze", "새 입력을 차단하고 Feedback limit만큼 되돌립니다. 기본값은 99.95%입니다. 루프의 EQ·포화는 계속 적용되어 잔향이 변할 수 있습니다.", "Stops recording new input and recirculates at Feedback limit (99.95% by default). Loop EQ and saturation continue to reshape the held echoes."},
            {"Bypass trails", "켜 두면 페달을 바이패스할 때 이미 쌓인 에코가 이어지고 새 연주는 드라이 신호로 지나갑니다.", "Lets existing echoes ring out when the pedal is bypassed while new playing passes dry."}
        }),
        page(l, "Tape motion", "두 개의 주기적인 움직임이 에코를 읽는 시간을 흔듭니다. 세 프리셋 모두에서 직접 조절할 수 있습니다.",
             "Two periodic motions vary the echo read time. Both can be edited with any character preset.", {
            {"Wow depth / Wow rate", "Depth(ms)는 느린 음정 출렁임의 폭, Rate(Hz)는 그 속도입니다. Depth가 0이면 Wow는 꺼집니다.", "Depth in ms sets the amount of slow pitch drift and Rate in Hz sets its speed. Zero depth disables wow."},
            {"Flutter depth / Flutter rate", "Depth(ms)는 빠른 미세 떨림의 폭, Rate(Hz)는 속도입니다. Wow와 별도로 켜거나 끌 수 있습니다.", "Depth in ms sets the amount of fast pitch shimmer and Rate in Hz sets its speed. Flutter can be used independently of wow."}
        }),
        page(l, "Ducking", "입력 레벨을 감지해서 연주 사이의 빈 공간에 에코가 떠오르게 합니다.", "The detector follows your input so echoes can come forward in the gaps between notes.", {
            {"Ducking detector / Ducking", "Legacy instantaneous는 순간 입력 크기, Envelope는 시간에 따라 추적한 레벨을 사용합니다. Ducking은 에코를 줄이는 양입니다.", "Legacy instantaneous uses the current input peak. Envelope tracks input over time. Ducking sets how much to reduce the audible echoes."},
            {"Duck threshold", "Envelope 모드에서 에코가 작아지기 시작하는 입력 레벨입니다.", "In Envelope mode, sets the input level above which the echoes are turned down."},
            {"Duck attack / Duck release", "Envelope에서 Attack은 연주가 커질 때 에코가 작아지는 속도, Release는 입력이 작아진 뒤 에코가 돌아오는 속도입니다.", "In Envelope mode, attack sets how quickly echoes dip as you play louder. Release sets how quickly they return as your input falls."}
        }),
        moduleIO(l, Kind::delay)
    };
}

std::vector<Article> gatePages(HelpLanguage l)
{
    return {
        page(l, "Gate controls", "연주가 시작되면 게이트가 열리고 신호가 작아지면 잡음을 줄입니다.",
             "The gate opens when a note starts and attenuates noise as the signal falls.", {
            {"Threshold", "게이트가 열리는 기준 레벨입니다. 낮출수록 작은 음도 통과합니다.", "Sets the opening level in dB. Lower values let softer notes through."},
            {"Ratio", "Expander에서 기준 아래의 신호를 줄이는 비율입니다. Hard gate에서는 꺼집니다.", "Controls downward expansion below the threshold. Inactive in Hard gate mode."},
            {"Attack", "열릴 때 원래 레벨로 돌아가는 속도입니다. 짧게 하면 피킹이 선명해집니다.", "Sets how quickly the gate restores gain. Short attacks let more of the pick through."},
            {"Hold", "닫힘 기준 아래에서 감쇄를 시작하기 전까지 기다리는 시간입니다. Guitar에서는 기준 이상으로 돌아오면 다시 셉니다.", "Sets the delay before closing. Guitar restarts the timer when the signal recovers to the closing threshold."},
            {"Release", "Hold가 끝난 뒤 소리가 줄어드는 속도입니다. 길수록 음 끝이 부드럽습니다.", "Sets how quickly gain falls after Hold. Longer times soften the end of a note."},
            {"Range / Maximum reduction", "최대 감쇄량입니다. 0 dB에서는 게이트가 소리를 줄이지 않습니다.", "Limits attenuation. At 0 dB the gate applies no reduction."},
            {"Pick sensitivity", "Guitar에서 순간적으로 커지는 피킹에 더 민감하게 반응합니다. 너무 높이면 충격 잡음에도 열릴 수 있습니다.", "In Guitar, helps short attacks open the gate. A high setting can also admit sudden noise."},
            {"Sustain preserve", "Guitar에서 충분히 길게 울린 음의 닫힘 기준을 잠시 낮춰 끝음을 보호합니다.", "In Guitar, temporarily lowers the closing threshold following a sustained note."}
        }),
        page(l, "Envelope", "게이트가 열리고 닫힐 때의 반응을 정합니다.", "Sets the opening and closing behaviour.", {
            {"Response", "Guitar는 피킹과 음의 감쇠를 추적합니다. Legacy는 0.20.0까지의 검출과 Hold 방식을 유지합니다.", "Guitar tracks picking and decay. Legacy retains the detector and Hold behaviour through 0.20.0."},
            {"Gate mode", "Expander는 작은 신호를 비율에 따라 줄입니다. Hard gate는 닫힐 때 Range만큼 줄입니다.", "Expander attenuates according to Ratio. Hard gate targets the full Range on closing."},
            {"Hysteresis", "열림과 닫힘 기준의 차이입니다. 값을 키우면 작은 변화에 반복해서 여닫히는 현상이 줄어듭니다.", "Sets the gap between opening and closing levels. Increase it to reduce chatter."},
            {"Knee", "Expander의 기준 부근에서 감쇄량이 변하는 구간을 부드럽게 합니다.", "Softens the transition into downward expansion near the threshold."},
            {"Attack curve / Release curve", "열림과 닫힘을 각각 게인 지수형, 게인 선형 또는 dB 지수형으로 조절합니다.", "Selects exponential gain, linear gain or exponential dB separately for opening and closing."},
            {"Adaptive release", "Guitar에서 신호가 깊게 떨어지면 더 빨리 닫고 기준에 가까우면 천천히 닫습니다. 0은 고정 Release입니다.", "In Guitar, deep drops close faster and shallow decays close slower. At zero the Release time is fixed."},
            {"Makeup", "감쇄를 적용한 처리 신호의 레벨을 조절합니다.", "Trims the processed signal after attenuation."}
        }),
        page(l, "Detector", "검출 경로는 게이트를 여닫는 신호를 만듭니다.", "The detector controls when the gate opens and closes.", {
            {"Detector source", "Module input은 현재 위치에서 검출합니다. Chain input은 드라이브 앞의 체인 원음으로 뒤쪽 게이트를 제어할 수 있습니다.", "Module input reads this slot. Chain input lets the dry guitar trigger a gate placed after distortion."},
            {"Detector listen", "검출 필터를 통과한 신호를 듣습니다. 설정 후 꺼야 게이트 출력을 들을 수 있습니다.", "Auditions the filtered detector signal. Turn it off to hear the gated output."},
            {"Stereo link", "0은 좌우 독립 검출, 1은 더 큰 쪽으로 양쪽을 함께 제어합니다.", "At 0 each channel acts independently. At 1 the louder side controls both."},
            {"RMS blend", "낮추면 순간 피크, 올리면 평균 에너지에 더 민감하게 반응합니다.", "Blends instantaneous peaks with averaged RMS energy."},
            {"RMS integration", "RMS 검출의 평균 시간입니다. RMS blend가 0이면 사용하지 않습니다.", "Sets RMS averaging time. Inactive when RMS blend is zero."},
            {"Detector low cut / Detector high cut", "검출 신호의 저역과 고역을 잘라 험이나 히스의 영향을 줄입니다.", "Filters low and high frequencies out of the detector to reduce hum and hiss triggering."},
            {"Focus frequency / Emphasis", "Guitar에서 검출할 중심 대역과 증감량을 정합니다. Emphasis가 0 dB이면 효과가 없습니다.", "In Guitar, boosts or cuts the selected detector band only. At 0 dB the focus filter is idle."}
        }),
        page(l, "Noise & meters", "기타 볼륨을 연주할 때와 같게 두고 줄을 손으로 뮤트한 채 잡음을 측정합니다.", "Keep the guitar at playing volume and mute the strings while measuring noise.", {
            {"Transparent Clean / Blues Sustain", "Transparent Clean은 약한 피킹에 빠르게 열립니다. Blues Sustain은 열림과 닫힘 기준 사이를 11 dB로 넓혀 긴 음을 더 오래 유지합니다.", "Transparent Clean opens quickly for light picking. Blues Sustain uses 11 dB of hysteresis to keep fading notes audible for longer."},
            {"Tight Metal", "팜뮤트의 어택에 빠르게 열리고 쉼에서 깊게 닫히는 하드 게이트입니다. 아주 약한 음이 끊기면 Threshold를 낮추세요.", "A fast hard gate for palm-muted attacks and deep attenuation between notes. Lower Threshold if very soft notes drop out."},
            {"Learn noise", "오디오가 흐르는 동안 약 1.5초간 검출 레벨을 측정합니다. 측정 중 다시 누르면 취소합니다.", "Samples the detector for about 1.5 seconds while audio is running. Press again to cancel."},
            {"Apply threshold", "측정한 잡음에 Hysteresis와 6 dB 여유를 더한 권장값을 Threshold에 적용합니다. 손을 뗐을 때 잡음이 커지면 그 상태에서도 다시 측정해 비교하세요.", "Applies the noise estimate plus Hysteresis and 6 dB of clearance. If noise rises when you let go of the strings, also measure hands off and compare."},
            {"Noise tracking", "Guitar에서 양쪽 게이트가 닫혀 있을 때만 열림 기준을 최대 6 dB 올립니다. 연주 중에는 보정량을 유지합니다.", "In Guitar, raises the threshold by up to 6 dB while both gates are closed. Holds the correction during playing."},
            {"DET / GR", "민트색은 검출 레벨, 주황색은 감쇄량입니다. Open과 Close는 현재 열림·닫힘 기준입니다.", "Mint shows detector level and amber shows gain reduction. Open and Close indicate the current thresholds."},
            {"OPEN / HOLD / CLOSING / CLOSED", "열림, 닫힘 대기, 감쇄 진행, 감쇄 도달 상태입니다. 좌우가 독립일 때는 검출 신호가 큰 쪽을 표시합니다.", "Open, waiting, attenuating and settled. With independent channels the status follows the stronger detector."}
        }),
        moduleIO(l, Kind::gate)};
}
std::vector<Article> eqPages(HelpLanguage l)
{
    return {
        page(l, "Five-band EQ", "각 페이더를 ±12 dB 범위에서 조절합니다. 더블클릭하면 해당 대역만 0 dB로 돌아갑니다.",
             "Each fader adjusts one band by up to 12 dB in either direction. Double-click to reset that band.", {
            {"Bass / 100 Hz", "낮은 줄의 무게감을 조절합니다. 내리면 팜뮤트의 저음 울림이 줄어듭니다.", "A low shelf controls the weight of low strings. Cut to reduce palm-mute boom."},
            {"Low Mid / 250 Hz", "코드의 두께를 조절합니다. 내리면 뭉치는 중저역이 줄어듭니다.", "Controls chord thickness. Cut to clear up muddy low mids."},
            {"Mid / 800 Hz", "기타 소리의 중심을 조절합니다. 올리면 멜로디가 앞으로 나옵니다.", "Sets midrange presence. Boost to bring a melody forward."},
            {"High Mid / 2.5 kHz", "피킹과 줄의 윤곽을 조절합니다. 내리면 날카로운 어택이 부드러워집니다.", "Shapes pick attack and definition. Cut to soften a sharp attack."},
            {"Treble / 6.4 kHz", "고역 전체의 밝기를 조절합니다. 내리면 드라이브의 거친 고역이 줄어듭니다.", "A high shelf controls brightness. Cut to soften distortion fizz."},
            {"Flat / 0 dB", "입출력과 MIX는 유지하고 다섯 대역을 모두 0 dB로 돌립니다.", "Resets all five bands to 0 dB while retaining input, output and MIX."}
        }),
        moduleIO(l, Kind::eq),
        page(l, "Legacy / Six", "이전 프로젝트와 프리셋의 6밴드 EQ에 적용됩니다.", "These controls apply to the six-band EQ in older sessions and presets.", {
            {"EQ layout", "저장한 EQ 형식을 유지합니다. 새 EQ는 다섯 대역으로 시작합니다.", "Restores the saved EQ type. New EQ pedals use five bands."},
            {"Enabled / Type", "밴드를 켜고 필터 종류를 고릅니다.", "Switches a band on and selects its filter."},
            {"Frequency / Gain / Q", "주파수와 증감량을 조절합니다. Q를 높이면 대역폭이 좁아집니다.", "Sets frequency and gain. Higher Q narrows the band."},
            {"HP / LP slope / Shelf shape", "컷 필터의 기울기와 셸프의 전환 특성을 고릅니다.", "Sets the cut slope or shelf transition shape."},
            {"Band audition", "선택한 대역만 따로 듣습니다.", "Isolates the selected frequency range."},
            {"Channels / Gain scale", "처리할 채널과 밴드 게인의 전체 배율입니다.", "Sets channel routing and scales the band gains."},
            {"Spectrum / Spectrum floor / Spectrum averaging", "입출력 표시 방식, 표시 하한과 평균 시간을 설정합니다.", "Selects the traces, minimum level and averaging time."},
            {"EQ graph range", "응답 곡선의 세로 표시 범위를 정합니다.", "Sets the vertical scale of the response plot."}
        })};
}
std::vector<Article> compressorPages(HelpLanguage l)
{
    return {
        page(l, "PRESS / Compressor", "피킹과 지속음의 음량 차이를 줄입니다. 전면 노브와 오른쪽 계기로 압축 정도를 확인합니다.",
             "Reduce the level difference between the pick and the ringing note. Use the front controls with the meters on the right.", {
            {"Threshold", "압축이 시작되는 기준 레벨입니다. 낮출수록 약한 연주까지 압축됩니다.", "Sets the reference level in dB. Lower it to catch softer notes."},
            {"Ratio", "기준을 넘은 입력과 출력 변화량의 비입니다. 4대 1에서는 기준 위로 4 dB 커진 입력이 안정된 뒤 약 1 dB 커집니다. 부드러운 경계와 곡선 보정에 따라 달라집니다.", "Sets the compression ratio. With a straight hard knee at 4 to 1, a steady 4 dB rise above threshold produces a 1 dB rise."},
            {"Attack", "압축이 걸리는 시간입니다. 길게 설정하면 처음 튕기는 소리가 더 많이 통과합니다.", "Longer times let more pick attack through before gain falls."},
            {"Release", "압축이 풀리는 기준 시간입니다. 너무 길면 다음 음까지 눌릴 수 있습니다.", "Sets the base recovery time. Long values can carry attenuation into the next note."},
            {"Wampler Ego / Open Pick", "피킹의 첫 부분을 살리는 설정입니다. Pick preserve로 피킹 감도를 조절하고 MIX로 원음을 섞습니다.", "Keeps the pick attack distinct. Adjust Pick preserve for the transient and MIX for the amount of dry signal."},
            {"Teletronix LA-2A / Smooth Level", "짧은 피크를 줄이고 긴 음에서 천천히 복귀합니다. Sustain으로 남는 음을, Slow blend로 느린 복귀 비율을 조절합니다.", "Tames brief peaks and releases gradually after held notes. Sustain lifts a fading note and Slow blend sets the share of slow recovery."},
            {"COMP PRESETS", "기존 강도 3종과 장비 성향을 참고한 설정 8종을 제공합니다. 선택하면 이 페달의 입출력과 세부 노브를 함께 설정합니다.", "Choose three original starting points or eight equipment-inspired settings. Loading a preset also sets this pedal’s levels and detailed controls."}
        }),
        page(l, "Detector", "어떤 신호를 기준으로 압축할지 정합니다. 검출 필터는 압축 반응을 바꿉니다.",
             "Choose the signal that drives gain reduction. These filters shape the detector.", {
            {"Detection", "Feed-forward는 압축 전 신호를 읽습니다. Feedback은 검출 신호에 직전 압축 게인을 반영해 다음 감쇄량을 정합니다.", "Feed-forward senses the incoming level. Feedback applies the preceding gain to the detector signal before calculating the next reduction."},
            {"Detector source", "Module input은 현재 페달의 입력, Chain input은 체인 앞의 신호를 사용합니다. 앞단의 알고리즘 지연은 보정됩니다.", "Module input follows this pedal’s input. Chain input uses the start of the chain with compensation for upstream processing latency."},
            {"Detector low cut", "검출 저역을 줄여 팜뮤트의 저음에 압축이 과하게 걸리는 것을 줄입니다.", "Reduces triggering by bass energy such as palm mutes."},
            {"Detector high cut", "피크가 줄에 닿는 날카로운 고역의 영향을 줄입니다.", "Reduces sensitivity to the bright edge of the pick."},
            {"RMS blend", "0은 순간 피크, 1은 평균 에너지에 반응합니다.", "Zero follows instantaneous peaks. One follows RMS level."},
            {"RMS integration", "RMS를 평균하는 시간입니다. 길수록 짧은 변화에 둔감해집니다.", "A longer averaging time makes the RMS detector less sensitive to short changes."},
            {"Stereo link", "0에서는 좌우를 따로 압축합니다. 1에서는 양쪽 중 큰 검출값을 공유합니다.", "Zero treats channels independently. One shares the larger detector value."},
            {"Detector listen", "Wet에 검출 신호를 보냅니다. MIX를 최대로 올리면 검출음만 들립니다.", "Routes the filtered detector to Wet. Turn MIX fully up to hear it alone."}
        }),
        page(l, "Curve & timing", "정적 곡선과 목표 감쇄량에 도달하는 방식을 조절합니다.",
             "Shape the static curve and the way gain approaches its target.", {
            {"Knee", "Threshold 주변에서 압축 비율이 서서히 바뀌는 폭입니다. 0 dB에서는 즉시 꺾입니다.", "Sets the transition width around Threshold. Zero gives a hard knee."},
            {"Maximum reduction", "목표 감쇄량의 상한입니다. 0 dB로 두면 압축이 풀립니다.", "Caps target gain reduction. At zero the compressor returns to unity gain."},
            {"Curve bend", "양수는 기준을 크게 넘는 음을 더 강하게 누르고 음수는 완만하게 누릅니다.", "Positive values compress loud peaks more. Negative values ease the slope above the knee."},
            {"Hold", "감쇄량이 줄어들기 전에 현재 게인을 유지하는 시간입니다.", "Holds gain before recovery starts."},
            {"Attack curve / Release curve", "Exponential gain은 선형 게인의 차이를 따라가고, Linear gain은 일정 속도로 이동합니다. Exponential dB는 데시벨 차이를 따라갑니다.", "Exponential gain follows the difference in linear gain. Linear gain moves at a fixed rate. Exponential dB follows the difference in decibels."},
            {"Adaptive release", "감쇄가 약하면 더 빨리 풀리고 강하면 Release 설정 시간에 가까워집니다.", "Light reduction recovers faster. Deep reduction approaches the selected Release time."},
            {"Recovery", "Single은 기본 복귀만 사용합니다. Dual은 길게 누른 코드에 천천히 풀리는 감쇄를 추가합니다.", "Single uses the main release. Dual adds a slower envelope that builds during sustained notes."},
            {"Slow release", "Dual에서 느린 복귀 시간입니다. 기본 Release보다 짧게 설정하면 기본 시간을 사용합니다.", "Sets the second recovery time in Dual, with the main Release as its minimum."},
            {"Slow blend", "Dual에서 느리게 풀리는 압축을 섞는 양입니다.", "Blends in the slower recovery in Dual."}
        }),
        page(l, "Touch & colour", "피킹의 앞부분과 그 뒤에 남는 음을 따로 조절합니다. 음색 조절은 Wet에만 적용됩니다.",
             "Shape the pick separately from the ringing note. Colour affects the wet path.", {
            {"Pick preserve", "급격히 커지는 첫 음에서 압축을 덜어 피킹을 살립니다. 0%에서는 Attack 설정만 따릅니다.", "Reduces compression during a rapid onset to preserve pick definition. At zero only the normal attack acts."},
            {"Sustain", "처음보다 약해진 음에 더할 최대 게인입니다. 아주 작은 신호에서는 증폭이 줄어듭니다.", "Sets the maximum lift for a falling note. The lift tapers off at very low levels."},
            {"Saturation", "압축 후 부드럽게 포화된 소리를 섞습니다. 0이면 포화 단계를 건너뜁니다.", "Blends in soft saturation after compression. Zero bypasses the saturation stage."},
            {"Headroom", "낮출수록 작은 입력에도 포화가 시작됩니다. Saturation이 켜진 상태에서 적용됩니다.", "Lower values drive the saturation stage harder. Active when Saturation is above zero."},
            {"Harmonic bias", "0은 대칭 포화입니다. 양쪽으로 돌리면 반대 방향으로 비대칭이 생겨 짝수 배음도 더해집니다.", "Zero gives symmetric saturation. Moving either way adds opposite asymmetry and even harmonics."},
            {"Tone", "약 1.6 kHz 위쪽의 밝기를 조절합니다. 검출 필터와 독립적으로 작동합니다.", "Cuts or boosts brightness above about 1.6 kHz independently of the detector."}
        }),
        page(l, "Makeup & meters", "압축량과 최종 음량을 구별해 표시합니다. 출력에는 보상, 음색, 원음 혼합이 함께 반영됩니다.",
             "The reduction meter measures attenuation. Output includes makeup, colour and the dry blend.", {
            {"Makeup", "압축 후 Wet에 수동으로 더하거나 뺄 게인입니다.", "Adds or subtracts gain on the compressed path."},
            {"Auto makeup", "수동 Makeup에 자동 보상을 더합니다.", "Adds automatic compensation to manual Makeup."},
            {"Makeup mode", "Tracked는 실제 감쇄량을 따라 최대 12 dB를 보상합니다. Legacy는 예전 프로젝트를 위해 Threshold와 Ratio로 일정한 값을 계산합니다.", "Tracked follows actual reduction up to 12 dB. Legacy recalls the fixed threshold and ratio formula for older sessions."},
            {"Auto depth", "Tracked에서 복구할 감쇄량의 비율입니다. 0은 보상하지 않습니다.", "Sets how much reduction Tracked compensates. Zero adds no gain."},
            {"STATIC", "가로는 입력, 세로는 압축 후의 목표 레벨입니다. 주황선은 Threshold입니다. 시간 반응, 보상, 음색과 MIX는 제외합니다.", "The horizontal axis is input and the vertical axis is target output. Amber marks Threshold. Timing, makeup, colour and MIX are excluded."},
            {"IN / OUT", "페달 입구와 출구의 피크 레벨입니다. 단위는 dBFS입니다.", "Peak levels at the pedal input and output in dBFS."},
            {"GR / PK", "GR은 두 채널 중 큰 내부 감쇄량입니다. 흰 표시와 PK는 최대 감쇄량을 0.6초간 유지합니다. MIX나 보상 후 출력 차이와 다를 수 있습니다.", "GR shows the greater channel reduction before makeup or MIX. PK and the white marker hold the maximum for 0.6 seconds."}
        }),
        moduleIO(l,Kind::compressor)
    };
}

std::vector<Article> plusPages(HelpLanguage l)
{
    return {
        page(l, "Reverb+", "페달 한 대마다 한 가지 효과를 씁니다. 두 효과를 겹치려면 페달을 복제해 각각 설정합니다.",
             "One effect runs per pedal. Duplicate the pedal to layer two effects in series.", {
            {"Effect", "Cloud, Shimmer, Reverse를 선택합니다. 모드를 바꾸면 잔향을 새로 시작하며 각 모드의 노브 값은 유지됩니다.",
             "Select Cloud, Shimmer or Reverse. Switching starts a fresh tail and recalls each mode’s own controls."},
            {"FX PRESETS", "모드별 두 가지 음색 중 하나를 불러옵니다. 선택한 모드와 공통 노브를 함께 설정합니다.",
             "Loads one of two sounds per mode and sets the common controls along with that mode."}
        }),
        page(l, "Cloud", "여러 겹으로 흩어진 반사가 긴 잔향으로 이어집니다.",
             "A moving cluster of early reflections feeds a long, diffuse tail.", {
            {"Cloud decay", "잔향망에서 소리가 감쇠하는 목표 시간입니다. 입력 확산이 길면 반사가 더 남습니다.", "Target decay time in seconds. The input diffuser can extend the audible tail."},
            {"Pre-delay", "기타를 친 뒤 잔향으로 들어가기 전까지의 간격입니다.", "Delays the signal entering the reverb, leaving room for the pick attack."},
            {"Input diffusion", "높이면 첫 반사가 여러 번 겹치며 피킹의 윤곽이 흐려집니다.", "Spreads each incoming attack across more reflections."},
            {"Tank diffusion", "후기 잔향이 여러 지연 경로로 퍼지는 양입니다.", "Controls how strongly the delay lines exchange energy in the tail."},
            {"Low end", "잔향으로 들어가는 저역을 줄이거나 키웁니다.", "Cuts or boosts bass entering the reverb."},
            {"Tone", "높이면 고역이 더 오래 남습니다.", "Higher values retain more treble on each pass."},
            {"Mod depth", "입력 확산기의 지연 시간이 흔들리는 폭입니다.", "Sets the delay swing of the input diffuser."},
            {"Rate", "흔들림이 초당 반복되는 횟수입니다.", "Sets modulation cycles per second."},
            {"Stereo phase", "왼쪽과 오른쪽의 변조 주기가 시작되는 각도 차이입니다.", "Offsets the right modulation cycle from the left in degrees."}
        }),
        page(l, "Shimmer", "두 보이스가 만드는 음정과 비율을 지정합니다.",
             "Tune and blend two independent pitch voices.", {
            {"Shimmer decay", "피치 변환 전 잔향망의 감쇠 시간입니다. 되먹임에 따라 실제 길이가 달라집니다.", "Sets the base decay in seconds. Pitch regeneration changes the audible duration."},
            {"Voice 1 / Voice 2", "각 보이스를 켜거나 끕니다. 둘 다 끄면 잔향만 남습니다.", "Switches each voice on or off. With both off, only the unshifted reverb remains."},
            {"Pitch 1 / Pitch 2", "보이스별 음정을 반음 단위로 정합니다. +12는 한 옥타브 위, −12는 한 옥타브 아래입니다.", "Transposes each voice in semitones. +12 is one octave up and −12 is one octave down."},
            {"Detune 1 / Detune 2", "각 음정을 최대 ±50센트까지 미세 조정합니다.", "Fine-tunes each interval by up to 50 cents in either direction."},
            {"Balance", "두 보이스가 켜져 있을 때 왼쪽 끝은 1번, 오른쪽 끝은 2번만 들립니다.", "With both voices active, turn left for voice 1 and right for voice 2."},
            {"Amount", "Wet 속 피치 변환 비율입니다. 0에서는 음정 변화가 사라집니다.", "Controls pitch contribution inside the wet path. Zero removes all shifting."}
        }),
        page(l, "Pitch routing", "Shimmer에서 음정 변환을 적용할 위치를 고릅니다.",
             "Choose where Shimmer changes pitch.", {
            {"Pitch routing", "Input은 처음에 한 번, Regen은 잔향이 돌아올 때마다 변환합니다. Input + Regen은 두 경로를 함께 사용합니다.", "Input shifts the incoming sound once. Regen shifts each return. Input + Regen uses both paths."},
            {"Pitch feedback", "되돌아오는 잔향 중 다시 변환할 양입니다. Input에서는 작동하지 않습니다.", "Sets how much of each return is shifted again. Inactive in Input mode."},
            {"Pitch low cut", "피치 변환에 들어가는 저음을 줄입니다.", "Removes bass before pitch shifting."},
            {"Pitch high cut", "반복할 때 고음이 쌓이는 양을 줄입니다.", "Rolls off treble before shifting to tame bright repeats."}
        }),
        page(l, "Reverse", "지난 구간을 거꾸로 읽습니다. 화면은 한 구간의 길이를 표시합니다. 원음은 즉시 지나가며 역재생이 들리는 시점은 연주 위치에 따라 달라집니다.",
             "Plays the preceding window backwards. The display gives the window length. Dry passes immediately. Reverse onset depends on where the note falls within the window.", {
            {"Tempo sync", "Free는 직접 시간을 정하고 Sync는 호스트 템포를 따릅니다. 변경은 다음 구간부터 적용됩니다.", "Free uses milliseconds. Sync follows host tempo. Changes take effect at the next boundary."},
            {"Reverse time", "Free에서 한 구간의 길이를 50~2000ms로 정합니다.", "Sets a 50–2000 ms window in Free."},
            {"Division", "일반·점음표·셋잇단음표를 선택합니다. 120 BPM에서 4분음표는 500ms이며 최대 길이는 2초입니다.", "Select straight, dotted or triplet timing. A quarter at 120 BPM is 500 ms. Windows are capped at two seconds."},
            {"Envelope shape", "높이면 상승 구간 후반에 소리가 집중됩니다.", "Higher values concentrate the swell near the end of the attack."},
            {"Attack", "한 구간에서 소리가 커지는 시간의 비율입니다.", "Sets the percentage of the window spent swelling in."},
            {"Release", "끝부분에서 소리를 줄이는 시간의 비율입니다.", "Sets the percentage spent fading out."},
            {"Crossfade", "구간 경계에서 앞뒤 소리를 겹쳐 이음새를 부드럽게 합니다. 최대 구간의 45%입니다.", "Blends adjacent windows at the seam, up to 45% of the window."},
            {"Reverse decay", "뒤집기 전 잔향의 감쇠 시간입니다.", "Sets the reverb decay before reversal."},
            {"Forward blend", "Wet 안에서 정방향 잔향을 섞습니다. 0은 역방향, 1은 정방향입니다.", "Blends forward reverb within Wet. Zero is all reverse and one is all forward."}
        }),
        page(l, "Wet & trails", "세 모드에서 공유하는 잔향 출력과 바이패스 설정입니다.",
             "These wet output and bypass controls are common to all three modes.", {
            {"Width", "0은 모노 합산, 1은 원래의 스테레오 폭입니다.", "Zero sums the wet signal to mono. One preserves the full stereo image."},
            {"Wet low cut", "잔향의 저음을 깎습니다.", "Filters bass out of the wet output."},
            {"Wet high cut", "잔향의 고음을 깎습니다.", "Filters treble out of the wet output."},
            {"Bypass trails", "페달을 끌 때 기존 잔향을 끝까지 흘려보낼지 선택합니다.", "Lets the existing tail ring out when the pedal is bypassed."},
            {"Ducking", "연주 중 잔향을 낮추는 강도입니다. 0은 꺼짐입니다.", "Attenuates reverb while you play. Zero disables ducking."},
            {"Duck threshold", "잔향을 줄이기 시작하는 입력 레벨입니다.", "Sets the input level above which ducking begins."},
            {"Duck attack", "연주가 커질 때 잔향을 낮추는 속도입니다.", "Sets how quickly a louder input pushes the tail down."},
            {"Duck release", "연주가 잦아들 때 잔향이 돌아오는 시간입니다.", "Sets how slowly the tail comes back after playing subsides."}
        }),
        page(l, "Levels", "원음과 잔향의 비율을 유지한 채 조작 방식을 바꿀 수 있습니다.",
             "Switch level controls while retaining the current dry and wet gains.", {
            {"Levels", "Separate Dry / Wet으로 두 노브를 분리하고 Combine Dry / Wet으로 다시 합칩니다.", "Separate Dry / Wet gives independent knobs. Combine Dry / Wet restores a single mix knob."},
            {"Dry", "분리 상태에서 원음의 크기입니다.", "Sets the direct level in separate mode."},
            {"Wet", "분리 상태에서 잔향의 크기입니다.", "Sets the effect level in separate mode."},
            {"Wet trim", "모드 공통으로 잔향만 dB 단위로 보정합니다.", "Offsets only the wet level in dB in either control mode."},
            {"Linked level", "합친 상태에서 MIX 비율을 유지하며 두 신호를 함께 키우거나 줄입니다.", "Scales both linked gains while preserving the MIX ratio."}
        }),
        moduleIO(l, Kind::reverbPlus)
    };
}

std::vector<Article> modulationPages(HelpLanguage l)
{
    return {
        page(l, translated(l, "효과 선택과 입출력", "Effect & I/O"),
             "Phase Shifter 한 대에서 사용할 효과와 원음에 섞을 양을 정합니다.",
             "Choose one effect for this pedal and blend it with the direct guitar signal.", {
            {"Effect", "Chorus·Phaser·Flanger 중 하나를 고릅니다. 전면 노브와 상세 메뉴가 선택한 효과에 맞춰 바뀝니다. 모드를 오가도 전용 노브의 값은 기억하며, Rate·Feedback·MIX 등 공통 노브는 세 모드가 공유합니다.",
                       "Select Chorus, Phaser or Flanger. The front controls and detail menus follow the selection. Each mode keeps its own settings when you switch. Rate, Feedback, MIX and the other shared controls carry across modes."},
            {"MIX", "0은 원음, 1은 효과음입니다. 0.50은 두 신호를 같은 비율로 섞습니다. Phaser와 Flanger에서는 이때 서로 상쇄되는 음역이 뚜렷하게 들립니다.",
                    "0 gives the direct signal and 1 gives the effect alone. At 0.50 both paths have equal gain, making the frequency notches in Phaser and Flanger easy to hear."},
            {"INPUT / OUTPUT", "Input / output 메뉴에서 INPUT은 페달에 들어오는 레벨을, OUTPUT은 원음과 효과음을 섞은 뒤 다음 장비로 보내는 레벨을 조절합니다.",
                               "In the Input / output menu, INPUT sets the level entering the pedal. OUTPUT sets the level sent to the next device after mixing."},
            {"Polarity", "섞인 출력 전체의 극성을 뒤집습니다.", "Inverts the polarity of the mixed output."},
            {"POWER", "페달을 켜거나 바이패스합니다.", "Engages or bypasses the pedal."}
        }),
        page(l, translated(l, "코러스 · Chorus", "Chorus"),
             "조금씩 다른 시간에 흔들리는 기타 소리를 겹쳐 한 음을 두텁게 만듭니다.",
             "Layers modulated copies of the guitar to thicken a note.", {
            {"Depth", "각 보이스의 지연 시간이 기준점에서 흔들리는 폭(0~12 ms)입니다. 올리면 음정의 흔들림이 커집니다. 0에서는 보이스가 고정된 지연음을 냅니다.",
                      "Sets how far voice delays move around their base time (0–12 ms). Higher values produce more pitch movement. At zero, the voices remain at fixed delays."},
            {"Voices", "겹칠 보이스 수를 1~4개로 정합니다. 개별 설정은 해당 번호까지 사용됩니다.", "Sets the number of layered voices from 1 to 4. The individual voice settings apply up to that number."},
            {"Base delay", "모든 보이스가 공유하는 기준 지연(2~30 ms)입니다. 각 Voice delay offset은 이 값에 더해집니다.", "Sets the common delay time (2–30 ms) before each voice’s delay offset is added."},
            {"Voice spread", "보이스 사이의 변조 시작 위상 간격입니다. 0이면 이 간격이 사라지고, 올리면 여러 보이스가 한 주기의 서로 다른 지점에서 움직입니다.",
                             "Spaces the voices around the modulation cycle. Zero removes this spacing. Raise it to stagger the motion of multiple voices."},
            {"Voice rate spread / Voice depth spread", "Motion & sync 메뉴에서 보이스 사이의 속도 차이와 깊이 차이를 각각 조절합니다. 0이면 공통 Rate와 Depth를 따르며, 보이스가 두 개 이상일 때 차이가 생깁니다.",
                                                       "In Motion & sync, set the differences in speed and depth across voices. Zero uses the common Rate and Depth. The spread takes effect with two or more voices."}
        }),
        page(l, translated(l, "코러스 보이스 1–4", "Chorus · Voice 1–4"),
             "각 Voice 메뉴는 해당 보이스 한 개를 조절합니다. 예를 들어 Voices가 2면 Voice 1과 2가 들립니다.",
             "Each Voice menu controls one copy. With Voices set to 2, Voice 1 and Voice 2 are audible.", {
            {"Voice phase", "해당 보이스의 변조 주기 시작점을 0~360° 옮깁니다.", "Offsets this voice within its modulation cycle by 0–360°."},
            {"Voice delay offset", "해당 보이스의 기준 지연에 −20~+20 ms를 더합니다. 음수로 내리면 이 보이스가 더 일찍 들립니다. 최종 지연 범위는 1~80 ms입니다.",
                                   "Adds −20 to +20 ms to this voice’s base delay. Negative values bring it earlier. The resulting delay is limited to 1–80 ms."},
            {"Voice level", "이 보이스가 코러스 합산에 기여하는 레벨(−60~0 dB)입니다.", "Sets this voice’s contribution to the chorus sum (−60 to 0 dB)."},
            {"Voice balance", "한 보이스의 좌우 밸런스입니다. −1은 왼쪽, 0은 중앙, +1은 오른쪽입니다.", "Balances one voice between channels. −1 is left, 0 is centred and +1 is right."}
        }),
        page(l, translated(l, "페이저 · Phaser", "Phaser"),
             "4단 올패스 필터가 위상을 바꿉니다. 이 소리를 원음과 섞으면 두 음역이 움푹 파이고, 그 위치가 움직입니다.",
             "Four all-pass stages rotate phase. Blending their output with the direct signal produces two frequency notches that move with the sweep.", {
            {"Centre frequency", "스윕의 중심 주파수(100~4,000 Hz)입니다. 올리면 움직임이 더 높은 음역으로 옮겨갑니다.", "Sets the sweep centre (100–4,000 Hz). Raise it to shift the movement higher in the guitar’s spectrum."},
            {"Phase sweep", "중심 위아래의 이동 폭(0~3옥타브)입니다. 중심 1 kHz에서 1옥타브면 500 Hz부터 2 kHz까지 움직입니다. 0에서는 위상 필터가 한 위치에 머뭅니다.",
                            "Sets excursion above and below the centre (0–3 octaves). One octave around 1 kHz sweeps from 500 Hz to 2 kHz. At zero the filter stays at a fixed position."}
        }),
        page(l, translated(l, "플랜저 · Flanger", "Flanger"),
             "아주 짧게 지연된 소리를 원음과 섞어 일정한 간격으로 여러 음역을 깎습니다. 지연 시간이 움직이면 이 빗살 모양도 함께 움직입니다.",
             "A very short delay mixed with the direct signal creates a series of evenly spaced notches. Modulating the delay sweeps this comb through the spectrum.", {
            {"Comb delay", "빗살 간격을 결정하는 기준 지연(0.2~8 ms)입니다. 시간이 짧을수록 간격이 넓어지고, 길수록 촘촘해집니다.", "Sets the base delay (0.2–8 ms). Shorter times space the notches farther apart. Longer times bring them closer together."},
            {"Flange sweep", "기준 지연에서 위아래로 움직이는 비율(0~95%)입니다. Comb delay가 2 ms일 때 50%면 1~3 ms를 오갑니다. 0에서는 빗살 위치가 고정됩니다.",
                             "Sets excursion as a percentage of the base delay (0–95%). At 2 ms, a 50% sweep moves between 1 and 3 ms. Zero keeps the comb stationary."}
        }),
        page(l, translated(l, "움직임과 박자", "Motion & sync"),
             "전면 Rate와 Motion & sync 메뉴의 파형·동기 설정은 세 모드가 공유합니다.",
             "All three modes share the modulation rate and waveform.", {
            {"Rate", "Tempo sync가 꺼졌을 때의 속도(0.05~10 Hz)입니다. 1 Hz는 1초에 한 번 왕복합니다.", "Sets free-running speed (0.05–10 Hz) with Tempo sync off. At 1 Hz the sweep completes one cycle per second."},
            {"Waveform", "Sine은 양 끝에서 부드럽게 방향을 바꾸고, Triangle은 두 끝 사이를 일정한 기울기로 오갑니다.", "Sine eases into each turning point. Triangle rises and falls with a constant slope between the endpoints."},
            {"Tempo sync / LFO cycle", "Tempo sync를 켜면 LFO cycle에서 한 주기를 ¼~8박으로 지정합니다. 120 BPM에서 1 beat는 0.5초입니다. 호스트 템포를 쓸 수 없으면 상단 TEMPO 값을 따릅니다.",
                                      "Enable Tempo sync and choose the length of a cycle in LFO cycle, from ¼ to 8 beats. At 120 BPM, 1 beat takes half a second. Without host tempo, the pedal follows the top-panel TEMPO setting."},
            {"Stereo phase", "0°면 좌우가 함께 움직이고 180°면 반 주기 어긋납니다. Chorus에서는 Voices & filtering, Phaser와 Flanger에서는 Motion & sync에서 조절합니다.",
                             "At 0° the channels sweep together and at 180° they are half a cycle apart. Find it under Voices & filtering for Chorus or Motion & sync for Phaser and Flanger."}
        }),
        page(l, translated(l, "피드백·필터·스테레오 폭", "Feedback, filtering & width"),
             "Chorus에서는 Voices & filtering과 전면 Width를 사용합니다. Phaser·Flanger에서는 Feedback이 전면에 있고 필터와 Width는 Stereo & filtering에 있습니다.",
             "Chorus has a Voices & filtering menu and a front-panel Width knob. Phaser and Flanger put Feedback on the front panel and the filters and Width under Stereo & filtering.", {
            {"Feedback", "처리한 소리를 되돌려 보내는 비율(−0.8~+0.8)입니다. 0은 되먹임을 끄고, 절댓값을 키우면 공진이 강해집니다. 음수는 되돌아가는 신호의 극성을 뒤집어 강조되는 음색을 바꿉니다.",
                         "Sets the amount fed back (−0.8 to +0.8). Zero switches off feedback. A larger magnitude increases resonance. Negative values invert the returning signal, changing which frequencies stand out."},
            {"Wet low cut / Wet high cut", "Low cut을 올리면 효과음의 저음이 줄고, High cut을 내리면 고음이 부드러워집니다. Chorus에서는 되먹임도 이 필터를 통과합니다. Phaser·Flanger에서는 효과 출력에 적용됩니다.",
                                          "Raise low cut to remove bass from the effect, or lower high cut to soften the treble. Chorus also filters the feedback signal. In Phaser and Flanger these filters shape the wet output."},
            {"Width", "효과음의 좌우 폭입니다. 0이면 효과음을 모노로 합치고, 1이면 효과의 좌우 차이를 모두 유지합니다. MIX로 더하는 원음은 원래의 폭을 유지합니다.",
                      "Sets wet stereo width. Zero sums the wet channels to mono. At 1 their full separation is retained. The direct sound added by MIX keeps its original width."}
        }),
        page(l, translated(l, "장비 프리셋 · PRESET", "Gear presets"),
             "전면 PRESET 메뉴에서 모듈 설정을 저장하거나 시작 음색을 고릅니다.",
             "Use the PRESET menu to recall a starting sound or save your pedal settings.", {
            {"Save this gear / Load gear preset", "선택한 효과와 공통·모드별 노브를 장비 프리셋(.ugcp)에 함께 저장하고 복원합니다. 예전 코러스 프리셋은 Chorus로 열립니다.",
                                                  "Save or recall the selected effect, shared controls and mode-specific settings in a gear preset (.ugcp). Older chorus presets open in Chorus mode."},
            {"Starting point / Gentle · Balanced · Intense", "Chorus에서는 페달 설정을 초기화한 뒤 Depth·Voices·MIX를 설정합니다. Phaser와 Flanger에서는 선택한 모드의 스윕 폭과 Feedback·MIX를 조절합니다.",
                                                             "In Chorus, a starting point resets the pedal and sets Depth, Voices and MIX. In Phaser and Flanger it sets the active sweep depth, Feedback and MIX."},
            {"Reset controls", "이 페달의 공통 설정과 세 모드의 값을 기본값으로 돌리고 Chorus를 선택합니다.", "Restores this pedal’s common settings and all three modes’ defaults, and selects Chorus."}
        })
    };
}

std::vector<Article> cabinetPages(HelpLanguage l)
{
    return {
        page(l, translated(l, "캐비넷 전면 노브", "Cabinet front-panel knobs"),
             "캐비넷은 스피커 음색을 만든 뒤 선택한 위치의 마이크로 수음합니다.", "The cabinet shapes the speaker signal before optional microphone pickup.", {
            {"Speakers", "1 x 12와 2 x 12 중에서 고릅니다. 2 x 12는 저역 바디와 중역 응답을 바꾸며 3D 화면에 두 번째 콘이 생깁니다.", "Selects 1 x 12 or 2 x 12. The pair changes low-end body and midrange response and shows a second cone in the 3D view."},
            {"Microphone pickup / Microphones", "Pickup을 켜면 마이크를 거친 소리가 들립니다. 1 mic은 A, 2 mics는 A와 B를 합칩니다. Pickup을 끄면 스피커 응답만 들립니다.", "Enables the microphone pickup stage. 1 mic uses A and 2 mics combines A and B. Switch pickup off to hear the speaker response alone."},
            {"Low cut / High cut", "스피커에서 통과시킬 주파수 범위입니다. Low cut을 올리면 저음이 줄고 High cut을 내리면 고음이 줄어듭니다.", "Set the speaker passband. Raise Low cut to remove bass and lower High cut to roll off treble."},
            {"OUTPUT", "스피커와 수음 세팅을 거친 모듈의 최종 출력 레벨입니다.", "Sets the final level of the cabinet module."}
        }),
        page(l, "CAB PRESETS", "장비 프리셋은 스피커 수, 공진·컷·콘 가장자리의 응답, 마이크 배치와 출력 레벨을 함께 불러옵니다.",
             "Equipment presets recall speaker count, resonance, cuts, cone-edge response, microphone setup and output trim together.", {
            {"Fender ’65 Deluxe Reverb / Jensen C12K", "1 x 12에 C414 계열 마이크 한 대를 씁니다. 트위드보다 고역 컷이 높아 밝은 소리가 남습니다.", "One 12-inch speaker and a C414-style mic. Its higher treble cutoff leaves more top end than the tweed preset."},
            {"Fender ’57 Custom Deluxe / Eminence Alnico", "1 x 12에 R-121 계열 리본을 콘 가장자리 쪽에 놓아 부드러운 고역과 중저역을 얻습니다.", "One 12-inch speaker with an R-121-style ribbon towards the cone edge for softer highs and fuller low mids."},
            {"Orange PPC112 / Vintage 30", "1 x 12와 SM57 계열 조합입니다. 3 kHz 부근을 강조하고 가장자리로 갈수록 고역이 줄어듭니다.", "Pairs one 12-inch speaker with an SM57-style mic, a pronounced peak near 3 kHz and a darker cone edge."},
            {"VOX V212C / G12M Greenback", "2 x 12와 C414 계열 한 대를 조합해 중역을 넓게 강조합니다.", "Pairs two 12-inch speakers and one C414-style mic with a broad midrange lift."},
            {"Marshall 1936 / G12T-75", "2 x 12에서 SM57과 R-121 계열을 섞습니다. 스피커 중역은 살짝 파여 있습니다.", "Blends SM57- and R-121-style pickup on a 2 x 12 with a modest midrange dip."},
            {"MESA Rectifier Horizontal / Vintage 30", "2 x 12에서 SM57과 MD 421-II 계열을 섞습니다. Orange와 콘 가장자리 성향을 공유하며 저역 공진과 수음 배치가 다릅니다.", "Blends SM57- and MD 421-II-style pickup on a 2 x 12. It shares the Orange cone-edge contour and has its own low resonance and mic setup."}
        }),
        page(l, "3D mic placement", "캐비넷 그림 또는 3D mic placement 버튼을 눌러 수음 위치를 편집합니다.",
             "Click the cabinet picture or the 3D mic placement button to edit pickup geometry.", {
            {"MIC A / MIC B · PICKUP · 2 MICS", "MIC A/B 또는 그림의 A/B 표시로 편집 대상을 고릅니다. + MIC B는 수음과 두 번째 마이크를 함께 켭니다. 2 MICS를 끄면 A만 사용하고 B 설정은 보관합니다.", "Choose a mic with its button or A/B badge. + MIC B enables pickup and the second mic. Turning off 2 MICS keeps B's settings while using A alone."},
            {"CONE / DISTANCE / ANGLE", "3D나 FRONT의 CONE에서 콘을 클릭해 수음 위치를 정하거나 캡슐을 끕니다. 다른 콘으로 옮기면 대상도 바뀝니다. X/Y는 가로·세로 이동, DISTANCE와 Z는 거리, ANGLE과 원형 손잡이는 축외 각도를 조절합니다.", "In 3D or FRONT, use CONE to click a pickup point or drag the capsule between speakers. X/Y restrict movement to one axis. DISTANCE or Z changes depth. ANGLE or the ring adjusts off-axis tilt."},
            {"Level / Pan / Invert polarity", "선택한 마이크의 레벨과 좌우 밸런스를 조절합니다. Invert polarity는 해당 마이크의 극성을 반전합니다. 두 마이크를 섞을 때 저음의 변화를 비교할 수 있습니다.", "Set the selected mic's level and stereo balance. Invert polarity flips only this mic. Compare low-end cancellation with both mics active."},
            {"Copy A to B / Copy B to A · Reset A / Reset B", "Copy는 선택한 마이크의 모델·위치·음색·믹스를 상대 마이크에 덮어쓰고 두 대를 켭니다. Reset은 선택한 마이크만 기본값으로 되돌립니다. 스피커 개수와 공통 응답 모드는 유지합니다.", "Copy overwrites the other mic's model, position, tone and mix and enables both mics. Reset restores only the selected mic's defaults. Speaker count and the shared response mode stay unchanged."},
            {"Cone position / Cone azimuth / Target speaker", "Position은 중심(0)에서 가장자리(1)까지의 거리입니다. Azimuth는 콘 주위 방향, Target speaker는 기준 콘을 고릅니다. 두 콘은 같은 응답을 사용해 반지름·거리·각도가 같으면 위치 방향이나 대상만 바꿔도 음색은 같습니다.", "Position runs from centre (0) to edge (1). Azimuth rotates placement around the cone. Target speaker anchors the mic to a cone. Both cones use the same radial response, so changing only azimuth or target gives the same tone."},
            {"3D / FRONT / SIDE", "3D와 FRONT는 위치 조절로, SIDE는 거리 조절로 시작합니다. SIDE에서 캡슐을 왼쪽으로 끌면 멀어지고 오른쪽으로 끌면 가까워집니다. 우클릭 또는 Option 드래그로 회전하고 스크롤로 확대·축소합니다.", "3D and FRONT start in CONE mode. SIDE starts in DISTANCE mode. Drag the capsule left to move farther away or right to move closer. Right-drag or Option-drag to orbit and scroll to zoom."}
        }),
        page(l, "Mic A / Mic B", "각 마이크에서 종류와 수음 위치·레벨을 따로 정합니다. Mic response는 두 마이크가 공유합니다.",
             "Each mic has independent pickup and level controls. Both share the Mic response setting.", {
            {"Mic response", "Reference는 마이크마다 다른 주파수·근접·축외 응답을 사용합니다. Legacy는 이전 프로젝트의 수음 음색을 재현합니다.", "Reference uses model-specific frequency, proximity and off-axis responses. Legacy recalls the earlier pickup voicing."},
            {"Microphone type · Shure SM57 / Sennheiser MD 421-II", "SM57은 피킹이 돋보이는 프레즌스, MD 421-II는 두터운 바디와 좀 더 둥근 중고역이 특징입니다.", "SM57 emphasises upper-mid bite and pick attack. MD 421-II has fuller body and a rounder presence lift."},
            {"Microphone type · Royer R-121 / AKG C414 XLII", "R-121은 부드러운 고역과 강한 근접 효과를 냅니다. C414 XLII는 고역이 더 열려 있고 공기감이 두드러집니다.", "R-121 has smooth highs and pronounced proximity bass. C414 XLII has a more open, airy top end."},
            {"Distance / Proximity amount", "Distance는 1~200 cm의 수음 거리로 음량, 저역, 도착 시간을 바꿉니다. 두 마이크의 거리 차는 합친 소리의 위상에도 영향을 줍니다. Proximity amount는 Reference에서 근접 효과의 양을 조절합니다.", "Distance (1–200 cm) changes level, bass and arrival time. Unequal mic distances affect phase when mixed. Proximity amount scales distance-dependent bass in Reference mode."},
            {"Off-axis angle / Off-axis colour", "각도가 0°이면 정면, 90°이면 옆을 향합니다. Reference에서 각도는 지향성에 따른 레벨과 고역을 바꿉니다. Off-axis colour는 각도에 따른 음색 변화량을 조절합니다.", "0° is on axis and 90° is side-on. In Reference, angle changes directional level and treble. Off-axis colour scales the tonal change with angle."},
            {"Mic level / Stereo balance / Polarity", "각각 마이크 레벨, 좌우 밸런스, 해당 마이크의 극성 반전입니다. A와 B를 섞을 때 Polarity에 따라 겹치는 대역이 보강되거나 상쇄될 수 있습니다.", "Set individual mic gain, left/right balance and polarity. Inverting one mic can reinforce or cancel frequencies when A and B are combined."}
        }),
        page(l, "Cone placement / Speaker cuts", "콘 위 위치에 따른 고역 변화와 스피커 전체의 대역 제한을 조절합니다.",
             "Controls treble variation across the cone and the overall speaker passband.", {
            {"Cone edge treble loss", "Reference 수음에서 콘 가장자리로 옮길 때 줄어드는 고역 셸프의 양입니다. 중심에서는 이 감쇠가 0입니다.", "Sets high-shelf loss towards the cone edge in Reference pickup. At the centre this loss is zero."},
            {"Cone edge roll-off", "Reference에서 가장자리로 갈수록 마이크의 고역 차단 주파수를 얼마나 내릴지 정합니다.", "Sets how far the mic low-pass cutoff falls as it moves towards the edge in Reference pickup."},
            {"Low cut slope / High cut slope", "각 컷의 기울기를 독립적으로 12·24·36·48 dB/oct로 고릅니다. 기울기가 클수록 통과 대역 밖이 빠르게 줄어듭니다.", "Choose 12, 24, 36 or 48 dB/oct separately for each cut. Steeper slopes remove out-of-band frequencies more quickly."}
        }),
        page(l, "Resonance / Speaker voicing", "스피커의 공진과 중고역 굴곡을 만듭니다. 각 Q는 높을수록 좁은 대역에 작용합니다.",
             "Shapes speaker resonance and mid/high contours. Higher Q concentrates each band into a narrower frequency range.", {
            {"Low resonance / Resonance gain / Resonance Q", "저역 공진의 중심 주파수, 증감량, 폭입니다. 저음의 울림이 어디서 얼마나 두드러질지 정합니다.", "Set the frequency, gain and width of the low resonance that gives the cabinet its bass body."},
            {"Mid peak / Mid gain / Mid Q", "중역 벨 EQ의 중심 주파수·증감량·폭을 조절합니다.", "Set the centre frequency, gain and width of the midrange bell."},
            {"Notch frequency / Notch depth / Notch Q", "깎을 대역의 중심·감쇠량·폭입니다. 거슬리는 공진을 좁게 파낼 수 있습니다.", "Set the centre, depth and width of a cut, for example to reduce a narrow resonance."},
            {"High peak / High gain / High peak Q", "고역 벨 EQ의 중심 주파수·증감량·폭입니다. 피킹이 두드러지는 대역을 조절합니다.", "Set the frequency, gain and width of the upper bell to shape pick definition."},
            {"Extra resonance / Extra notch", "Enabled로 추가 밴드를 켭니다. Frequency는 중심, Gain은 증감량, Q는 폭입니다. Extra notch의 Gain은 감쇠만 허용합니다.", "Enabled activates each additional band. Frequency sets its centre, Gain sets its level and Q sets its width. The extra notch is cut-only."}
        }),
        moduleIO(l, Kind::cabinet)
    };
}
} // namespace

const char *helpModuleName(Kind kind)
{
    switch (kind)
    {
        case Kind::nam: return "NAM";
        case Kind::ir: return "IR / WAV";
        case Kind::preamp: return "MIC PREAMP";
        case Kind::reverb: return "REVERB";
        case Kind::gate: return "GATE";
        case Kind::eq: return "EQ";
        case Kind::compressor: return "COMPRESSOR";
        case Kind::drive: return "DRIVE";
        case Kind::amp: return "AMP";
        case Kind::cabinet: return "CABINET";
        case Kind::delay: return "DELAY";
        case Kind::reverbPlus: return "REVERB+";
        case Kind::chorus: return "PHASE SHIFTER";
        default: return nullptr;
    }
}

const std::vector<Article> &articles(Kind kind, HelpLanguage language)
{
    using Pages = std::vector<Article>;
    using Languages = std::array<Pages, 2>;
    const size_t i = language == HelpLanguage::english ? 1 : 0;
    switch (kind)
    {
        case Kind::nam:
        {
            static const Languages pages{namPages(HelpLanguage::korean), namPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::ir:
        {
            static const Languages pages{irPages(HelpLanguage::korean), irPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::preamp:
        {
            static const Languages pages{preampPages(HelpLanguage::korean), preampPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::reverb:
        {
            static const Languages pages{reverbPages(HelpLanguage::korean), reverbPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::gate:
        {
            static const Languages pages{gatePages(HelpLanguage::korean), gatePages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::eq:
        {
            static const Languages pages{eqPages(HelpLanguage::korean), eqPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::compressor:
        {
            static const Languages pages{compressorPages(HelpLanguage::korean), compressorPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::drive:
        {
            static const Languages pages{drivePages(HelpLanguage::korean), drivePages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::amp:
        {
            static const Languages pages{ampPages(HelpLanguage::korean), ampPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::cabinet:
        {
            static const Languages pages{cabinetPages(HelpLanguage::korean), cabinetPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::delay:
        {
            static const Languages pages{delayPages(HelpLanguage::korean), delayPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::reverbPlus:
        {
            static const Languages pages{plusPages(HelpLanguage::korean), plusPages(HelpLanguage::english)};
            return pages[i];
        }
        case Kind::chorus:
        {
            static const Languages pages{modulationPages(HelpLanguage::korean), modulationPages(HelpLanguage::english)};
            return pages[i];
        }
        default:
        {
            static const Pages empty;
            return empty;
        }
    }
}
} // namespace ugc::ui
