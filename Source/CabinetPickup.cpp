#include "Dsp.h"
namespace ugc
{
namespace
{
// Broad response contours inferred from manufacturer literature, not measured captures.
// See MICROPHONE_DSP.md for reference conditions, assumptions and coefficient provenance.
struct MicVoice
{
    float highPass, bodyHz, bodyDb, presenceHz, presenceDb, presenceQ;
    float airHz, airDb, airQ, rollHz, rollDb, lowPass;
    float proximityHz, proximityScaleCm, proximityLimitDb, offAxisHz;
    std::array<float, 4> offAxisDb; // 0, 30, 60, 90 degrees, relative to the low-band polar gain
    float presenceLoss;
};
constexpr MicVoice voices[] = {{60,
                                250,
                                -1.5f,
                                5500,
                                5.5f,
                                1.1f,
                                9500,
                                2,
                                1.5f,
                                12000,
                                -7,
                                18000,
                                140,
                                1.5f,
                                10,
                                2700,
                                {0, -.8f, -4.5f, -11},
                                3},
                               {32,
                                180,
                                1,
                                4500,
                                3.5f,
                                .85f,
                                8000,
                                2,
                                1,
                                14000,
                                -5,
                                20000,
                                110,
                                3.5f,
                                12,
                                2200,
                                {0, -1.4f, -5.5f, -9.5f},
                                2},
                               {25,
                                180,
                                .5f,
                                3500,
                                -.6f,
                                .7f,
                                10000,
                                1.2f,
                                1,
                                14500,
                                -2.5f,
                                22000,
                                180,
                                12,
                                18,
                                6000,
                                {0, 0, -.2f, -.5f},
                                0},
                               {20,
                                200,
                                0,
                                3500,
                                1,
                                .75f,
                                10000,
                                2.7f,
                                .75f,
                                17000,
                                -2.5f,
                                22000,
                                100,
                                2,
                                9,
                                5000,
                                {0, -.3f, -1.8f, -4.5f},
                                .7f}};
float angularColour(const MicVoice &voice, float degrees)
{
    const float t = std::clamp(degrees / 30.f, 0.f, 3.f);
    const int i = std::min(2, (int)t);
    return voice.offAxisDb[i] + (voice.offAxisDb[i + 1] - voice.offAxisDb[i]) * (t - i);
}
} // namespace
void CabinetPickup::prepare(double sampleRate)
{
    sr = sampleRate;
    history.setSize(2, (int)std::ceil(sr * .006) + 8);
    history.clear();
    reset();
}
void CabinetPickup::reset()
{
    write = valid = 0;
    for (auto &key : configured)
        key.fill(std::numeric_limits<float>::quiet_NaN());
    directionalGain.fill(1);
    speakerBody.reset();
    speakerNotch.reset();
    for (auto &mic : micFilters)
        for (auto &filter : mic)
            filter.reset();
}
void CabinetPickup::process(juce::AudioBuffer<float> &buffer, const float *p)
{
    using namespace cabinet;
    const bool pair = p[speakers] > .5f, pickup = p[micEnabled] > .5f;
    if (!pair && !pickup)
        return; // Preserve the legacy one-speaker path exactly, with no pickup work.
    // Array voicing is intentionally gain compensated, rather than doubling the source level.
    speakerBody.set(1, 180, .707, pair ? 1.8 : 0, sr);
    speakerNotch.set(0, 1900, .8, pair ? -1.5 : 0, sr);
    const int count = pickup ? 1 + (int)p[micCount] : 0;
    const bool reference = p[response] > .5f;
    const int filterCount = reference ? 8 : 4;
    std::array<float, 2> delays{}, levels{}, balances{};
    for (int m = 0; m < count; ++m)
    {
        const auto *v = p + micBase + m * micStride;
        const int model = std::clamp((int)v[type], 0, 3);
        const float presence[] = {4, 2, -2, 1.5f}, frequency[] = {4800, 2800, 3500, 6500};
        const float cutoff[] = {12500, 11000, 8000, 18000}, proximity[] = {4, 5, 6, 2};
        const float offAxis = v[angle] / 90, edge = v[position], cm = v[distance];
        auto &f = micFilters[m];
        if (!reference)
        {
            // Keep the original operation order and four-filter path for saved sessions.
            configured[m][0] = -1;
            f[0].set(0, frequency[model], .8, presence[model], sr);
            f[1].set(1, 180, .707, proximity[model] / (1 + cm / 12), sr);
            f[2].set(2, 2600, .707, -8 * offAxis - 5 * edge, sr);
            f[3].set(4, cutoff[model] / (1 + .7f * offAxis + .35f * edge + cm * .001f), .707, 0, sr);
        }
        else
        {
            const float proximityAmount = p[voicingBase + m * voicingStride];
            const float colourAmount = p[voicingBase + m * voicingStride + 1];
            const std::array<float, 8> key{
                {(float)model, v[angle], cm, edge, proximityAmount, colourAmount, p[edgeLoss], p[edgeRoll]}};
            if (key != configured[m])
            {
                configured[m] = key;
                const auto &voice = voices[model];
                const double cosine =
                    std::clamp(std::cos(v[angle] * juce::MathConstants<double>::pi / 180), 0., 1.);
                // Front hemisphere only: SM57/421/C414 cardioid, R-121 horizontal figure eight.
                directionalGain[m] = (float)(model == 2 ? cosine : .5 * (1 + cosine));
                const float proximityDb = std::clamp(20.f * std::log10((1 + voice.proximityScaleCm / cm) /
                                                                       (1 + voice.proximityScaleCm / 200)),
                                                     0.f, voice.proximityLimitDb) *
                                          proximityAmount;
                f[0].set(3, voice.highPass, .707, 0, sr);
                f[1].set(0, voice.bodyHz, .65, voice.bodyDb, sr);
                f[2].set(0, voice.presenceHz, voice.presenceQ,
                         voice.presenceDb - voice.presenceLoss * (float)(1 - cosine) * colourAmount, sr);
                f[3].set(0, voice.airHz, voice.airQ, voice.airDb, sr);
                f[4].set(2, voice.rollHz, .707, voice.rollDb, sr);
                // Cone-edge filtering is a speaker-placement colour, independent of mic polar response.
                f[5].set(4, voice.lowPass / (1 + p[edgeRoll] * edge + cm * .0005f), .707, 0, sr);
                f[6].set(1, voice.proximityHz, .707, proximityDb, sr);
                f[7].set(2, voice.offAxisHz, .707, angularColour(voice, v[angle]) * colourAmount - p[edgeLoss] * edge,
                         sr);
            }
        }
        delays[m] = (float)(cm * .01 * sr / 343.0);
        // Gentle distance attenuation keeps distant pickup usable; level remains independently editable.
        levels[m] = juce::Decibels::decibelsToGain(v[level] - 10 * std::log10(1 + cm / 20)) / count *
                    (v[polarity] > .5f ? -1 : 1);
        if (reference)
            levels[m] *= directionalGain[m];
        balances[m] = v[pan];
    }
    for (int j = 0; j < buffer.getNumSamples(); ++j)
    {
        float source[2];
        for (int c = 0; c < 2; ++c)
        {
            source[c] = speakerNotch.tick(speakerBody.tick(buffer.getSample(c, j), c), c);
            history.setSample(c, write, source[c]);
        }
        valid = std::min(valid + 1, history.getNumSamples());
        for (int c = 0; c < 2; ++c)
        {
            float mixed = 0;
            for (int m = 0; m < count; ++m)
            {
                const int whole = (int)delays[m];
                const float fraction = delays[m] - whole;
                int a = write - whole;
                if (a < 0)
                    a += history.getNumSamples();
                const int b = a == 0 ? history.getNumSamples() - 1 : a - 1;
                float x = (whole < valid ? history.getSample(c, a) * (1 - fraction) : 0) +
                          (whole + 1 < valid ? history.getSample(c, b) * fraction : 0);
                for (int filter = 0; filter < filterCount; ++filter)
                    x = micFilters[m][filter].tick(x, c);
                const float balance =
                    c == 0 ? std::min(1.f, 1 - balances[m]) : std::min(1.f, 1 + balances[m]);
                mixed += x * levels[m] * balance;
            }
            buffer.setSample(c, j, pickup ? mixed : source[c]);
        }
        if (++write == history.getNumSamples())
            write = 0;
    }
}
} // namespace ugc
