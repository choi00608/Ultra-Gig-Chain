#include "Dsp.h"
namespace ugc
{
void NetworkReverb::prepare(double sr)
{
    rate = sr;
    const int capacity = (int)(rate * .25) + 8;
    lines.setSize(8, capacity);
    early.setSize(2, capacity);
    diffusion.setSize(4, capacity);
    reset();
}
void NetworkReverb::reset()
{
    voice = {};
    write = valid = 0;
    std::fill(std::begin(low), std::end(low), 0);
    std::fill(std::begin(high), std::end(high), 0);
}
float NetworkReverb::read(const juce::AudioBuffer<float> &buffer, int channel, float delay) const
{
    delay = std::clamp(delay, 1.f, (float)buffer.getNumSamples() - 2);
    const int whole = (int)delay;
    if (whole > valid)
        return 0;
    int a = write - whole;
    if (a < 0)
        a += buffer.getNumSamples();
    const int b = a == 0 ? buffer.getNumSamples() - 1 : a - 1;
    return buffer.getSample(channel, a) * (1 - (delay - whole)) +
           (whole + 1 <= valid ? buffer.getSample(channel, b) * (delay - whole) : 0);
}
void NetworkReverb::process(juce::AudioBuffer<float> &buffer, const float *p)
{
    static const float lengths[] = {29.7f, 37.1f, 41.1f, 43.7f, 53.1f, 61.7f, 71.9f, 83.3f};
    static const float reflections[3][6] = {
        {3, 7, 11, 17, 23, 31}, {5, 19, 37, 47, 61, 79}, {18, 36, 54, 72, 90, 108}};
    float delay[8]{}, gains[8][3]{};
    const bool freeze = p[7] > .5f, plate = p[9] > 1.5f;
    const float scale = .25f + 1.75f * p[0];
    for (int i = 0; i < 8; ++i)
    {
        float ms = lengths[i] * scale * (plate ? .65f : 1.f) * (1 + (1 - p[12]) * (i % 2 ? .2f : -.2f));
        delay[i] = ms * (float)rate * .001f;
        for (int band = 0; band < 3; ++band)
        {
            float ratio = band == 0 ? p[20] : band == 2 ? p[21] * (1 - .75f * p[1]) : 1;
            gains[i][band] =
                freeze ? .9998f : std::min(.9998f, (float)std::pow(10., -3 * ms * .001 / (p[10] * ratio)));
        }
    }
    const float lowCoefficient = (float)(1 - std::exp(-juce::MathConstants<double>::twoPi * p[22] / rate));
    const float highCoefficient = (float)(1 - std::exp(-juce::MathConstants<double>::twoPi *
                                                       std::min(p[23], (float)rate * .45f) / rate));
    const float earlyGain = juce::Decibels::decibelsToGain(p[14]);
    const float diffuse = .15f + .65f * p[11];
    for (int j = 0; j < buffer.getNumSamples(); ++j)
    {
        float input[2] = {freeze ? 0 : buffer.getSample(0, j), freeze ? 0 : buffer.getSample(1, j)};
        for (int c = 0; c < 2; ++c)
            early.setSample(c, write, input[c]);
        float earlyOut[2]{};
        for (int tap = 0; tap < 6; ++tap)
        {
            float time = reflections[std::clamp((int)p[15], 0, 2)][tap] * scale * (float)rate * .001f;
            for (int c = 0; c < 2; ++c)
            {
                float own = read(early, c, time), other = read(early, 1 - c, time * (1 + .05f * p[16]));
                float pan = tap % 2 == c ? 1 : 1 - p[16];
                earlyOut[c] += (own * (1 - p[16] * .5f) + other * p[16] * .5f) * pan / 6;
            }
        }
        for (int stage = 0; stage < 2; ++stage)
            for (int c = 0; c < 2; ++c)
            {
                int line = stage * 2 + c;
                float delaySamples =
                    (.3f + p[13] * (stage ? .43f : .17f)) * (1 + c * .07f) * (float)rate * .001f;
                float delayed = read(diffusion, line, delaySamples);
                float v = input[c] + delayed * diffuse;
                diffusion.setSample(line, write, v);
                input[c] = delayed - diffuse * v;
            }
        float values[8]{}, sum = 0;
        for (int i = 0; i < 8; ++i)
        {
            float v = read(lines, i, delay[i]);
            low[i] += lowCoefficient * (v - low[i]);
            high[i] += highCoefficient * (v - high[i]);
            values[i] = low[i] * gains[i][0] + (high[i] - low[i]) * gains[i][1] + (v - high[i]) * gains[i][2];
            sum += values[i];
        }
        float late[2]{};
        for (int i = 0; i < 8; ++i)
        {
            // Keep feedback energy independent of diffusion: the input all-passes set diffusion.
            // The orthogonal Householder junction leaves decay to the three damping bands.
            float mixed = sum * .25f - values[i];
            lines.setSample(i, write, mixed + input[i % 2] * .25f * (i < 4 ? 1.f : -1.f));
            late[0] += values[i] * (i % 2 ? -.25f : .25f);
            late[1] += values[i] * (i % 4 < 2 ? .25f : -.25f);
        }
        float out[2]{};
        for (int c = 0; c < 2; ++c)
            out[c] = earlyOut[c] * earlyGain * (1 - p[17]) + late[c] * p[17];
        const float mid = (out[0] + out[1]) * .5f;
        for (int c = 0; c < 2; ++c)
            buffer.setSample(c, j, mid + (out[c] - mid) * p[3]);
        if (++write == lines.getNumSamples())
            write = 0;
        valid = std::min(valid + 1, lines.getNumSamples());
    }
}
} // namespace ugc
