#include "Dsp.h"

namespace ugc
{
namespace
{
struct Field
{
    float scale, earlyScale, direct, modulation, level;
    float path[8]; // ms at nominal Size
};
constexpr Field fields[] = {
    { .57f, .56f, 1.08f, .12f, .84f, {11.3f, 13.7f, 17.1f, 19.9f, 23.3f, 26.5f, 31.1f, 34.7f} },
    { .87f, .87f,  .92f, .35f, 1.0f, {17.3f, 21.1f, 23.9f, 28.1f, 31.7f, 37.9f, 42.1f, 47.9f} },
    {1.12f, 1.3f, .65f, .70f, 1.18f, {28.3f, 34.1f, 41.9f, 48.7f, 57.1f, 63.7f, 75.1f, 84.7f} },
    {1.35f, 1.6f, .34f, 1.5f, 1.27f, {36.1f, 43.9f, 49.7f, 55.1f, 66.7f, 74.3f, 87.1f, 98.3f} },
    { .53f,  .4f,    0, .42f,  .56f, { 5.1f,  6.7f, 24.7f, 29.3f,  9.3f, 12.1f, 32.9f, 26.3f} },
    {    1,    1,    0,    0,  .25f, {31.3f, 36.7f, 42.1f} }
};
constexpr float times[3][8] = {
    {2.9f, 5.3f, 8.7f, 11.1f, 15.7f, 19.3f, 24.7f, 32.1f},
    {5.1f, 12.7f, 18.1f, 24.3f, 35.1f, 43.9f, 56.3f, 68.7f},
    {14.1f, 27.7f, 39.1f, 48.3f, 56.9f, 66.1f, 75.7f, 84.3f}
};
}

// Only one voice runs per lane. Algorithm changes use the processor's two-lane crossfade.
void NetworkReverb::processVoice(juce::AudioBuffer<float> &b, const float *p)
{
    const int mode = (int)p[space::type];
    const bool plate = mode == space::plate, spring = mode == space::spring;
    const auto &field = fields[mode - 1];
    const float ms = (float)rate * .001f;
    const float size = .38f + p[space::size] * 1.04f;
    const float density = p[space::density], rise = p[space::shape];
    const float lo = 1 - std::exp(-juce::MathConstants<float>::twoPi * p[space::lowCross] / (float)rate);
    const float hi = 1 - std::exp(-juce::MathConstants<float>::twoPi *
                                  std::min(.45f, p[space::highCross] / (float)rate));
    const float seconds = p[space::decay];
    const float highRatio = p[space::highRatio] * (1 - .75f * p[space::damping]);
    const float diffusionGain = .16f + .62f * p[space::diffusion];
    const float mod = ms * field.modulation * p[space::depth];
    const float increment = p[space::rate] / (float)rate;
    const float holdTarget = p[space::freeze] > .5f ? 1.f : 0.f;
    const float step = 1.f / (10 * ms);
    const int springs = (int)p[space::springs];
    const float dispersion = p[space::dispersion];
    const float drive = .6f + 4.4f * p[space::dwell];
    const float drip = p[space::drip];
    const float springGain = 1.f / std::sqrt((float)springs);
    const float tank = .16f + .59f * p[space::tank];
    float lengths[8]{}, gains[8][3]{}, scatter[3]{};
    for (int i = 0; i < (spring ? springs : 8); ++i)
    {
        const float skew = (plate || spring) ? 1.f : 1.f + (i % 2 ? .12f : -.12f) * (1 - density);
        lengths[i] = std::round(ms * field.path[i] * size * skew);
        if (spring)
            scatter[i] = std::exp(-(.52f - .445f * dispersion) * (1.f + .13f * i) * 48.f / ms);
    }
    // Size/density automation can move a pickup thousands of samples. Fade between
    // fixed read heads rather than stepping or continuously stretching the feedback.
    const int paths = spring ? springs : 8;
    if (valid == 0)
        std::copy_n(lengths, paths, voice.current);
    if (voice.blend >= 1 && !std::equal(lengths, lengths + paths, voice.current))
    {
        std::copy_n(lengths, paths, voice.next);
        voice.blend = 0;
    }
    auto pickup = [&](int i, float position = 1.f, float offset = 0.f)
    {
        const float v = read(lines, i, voice.current[i] * position + offset);
        if (voice.blend >= 1)
            return v;
        const float to = read(lines, i, voice.next[i] * position + offset);
        return v + (to - v) * voice.blend;
    };
    const int channels = plate ? 2 : paths;
    for (int i = 0; i < channels; ++i)
    {
        float samples = lengths[i];
        if (plate)
            samples += lengths[i+2] + lengths[i+4] + lengths[i+6];
        const float logGain = -6.9077553f * samples / (seconds * (float)rate);
        gains[i][0] = std::exp(logGain / p[space::lowRatio]);
        gains[i][1] = std::exp(logGain);
        gains[i][2] = std::exp(logGain / highRatio);
    }
    // Fixed integral feedback paths preserve energy when frozen. Modulation is
    // on the feed-in diffusers and the stereo pickup taps, outside the loop.
    auto damp = [&](float v, int i)
    {
        low[i] += lo * (v - low[i]);
        high[i] += hi * (v - high[i]);
        const float filtered = low[i] * gains[i][0] + (high[i] - low[i]) * gains[i][1]
                               + (v - high[i]) * gains[i][2];
        return filtered + (v - filtered) * voice.hold;
    };
    auto scatterDelay = [&](juce::AudioBuffer<float> &mem, int i, float y, float x, float g)
    {
        const float v = x + g * y;
        mem.setSample(i, write, v);
        return y - g * v;
    };
    const auto *pattern = times[(int)p[space::pattern]];
    const float spread = p[space::spread];
    const float earlyGain = juce::Decibels::decibelsToGain(p[space::earlyLevel]) * (1 - p[space::blend]);
    const float build = field.scale * (.35f + .65f * p[space::buildUp] / 30.f);
    const float returnGain = field.level * std::sqrt(std::clamp(2.5f / seconds, .15f, 3.f));
    for (int j = 0; j < b.getNumSamples(); ++j)
    {
        voice.hold += std::clamp(holdTarget - voice.hold, -step, step);
        float x[2], out[2]{};
        for (int c = 0; c < 2; ++c)
            x[c] = b.getSample(c, j) * (1.f - voice.hold);
        if (spring)
        {
            // Staggered round trips, each with a cascade of dispersive all-passes.
            // The bright short pickup is independent of the long spring return.
            for (int i = 0; i < springs; ++i)
            {
                const float pan = springs == 1 ? 0.f : (i == 0 ? -.64f : i == 1 ? .64f : 0.f);
                const float excitation = .5f * ((1-pan)*x[0] + (1+pan)*x[1]);
                const float hit = std::tanh(drive * excitation) / std::sqrt(drive);
                const float bright = hit - voice.springTone[i];
                voice.springTone[i] += std::min(1.f, 11.04f / ms) * bright;
                float v = damp(pickup(i), i);
                const float a = scatter[i];
                for (auto &z : voice.springMemory[i])
                {
                    const float y = z - a * v;
                    z = v + a * y;
                    v = y;
                }
                lines.setSample(i, write, hit + drip * bright - v);
                const float tap = pickup(i, .37f);
                const float y = (v + drip * .78f * tap) * springGain;
                out[0] += (1-pan) * y;
                out[1] += (1+pan) * y;
            }
        }
        else
        {
            float lfo[2]{};
            for (int c = 0; c < 2; ++c)
            {
                // Smooth parabolic oscillator in quadrature.
                float a = voice.phase + .25f * c;
                if (a >= 1) a -= 1;
                a = a * 2 - 1;
                lfo[c] = 4 * a * (1 - std::abs(a)) * mod;
                early.setSample(c, write, x[c]);
                x[c] = scatterDelay(diffusion, c, read(diffusion, c, (3.7f + c * 1.2f) * ms * build + .35f * lfo[c]),
                                    x[c], diffusionGain);
                x[c] = scatterDelay(diffusion, c+2, read(diffusion, c+2, (7.9f - c * 1.6f) * ms * build - .51f * lfo[c]),
                                    x[c], diffusionGain);
            }
            voice.phase += increment;
            if (voice.phase >= 1) voice.phase -= 1;
            if (plate)
            {
                // Two cross-fed tanks. Each branch contains two lattice diffusers
                // interleaved with two delay lines. Output taps don't feed back.
                for (int c = 0; c < 2; ++c)
                {
                    float v = x[c] + damp(pickup(7-c), 1-c);
                    v = scatterDelay(lines, c, pickup(c), v, -tank);
                    lines.setSample(2+c, write, v);
                    v = pickup(2+c);
                    v = scatterDelay(lines, 4+c, pickup(4+c), v, tank * .82f);
                    lines.setSample(6+c, write, v);
                    out[c] = .58f * pickup(2+c, .19f, lfo[c])
                             - .42f * pickup(2+c, .83f)
                             + .54f * pickup(6+c, .67f, -lfo[c]);
                    out[c] += .31f * pickup(3-c, .52f)
                              + .38f * pickup(7-c, .37f);
                }
            }
            else
            {
                float reflection[2]{};
                for (int i = 0; i < 8; ++i)
                {
                    const float t = pattern[i] * size * field.earlyScale * ms;
                    const float w = (.46f - .034f * i) * (i < 3 ? 1.f : density);
                    for (int c = 0; c < 2; ++c)
                    {
                        const bool near = c == i % 2;
                        const float tap = read(early, c, near ? t : t * (1 + .09f * spread));
                        reflection[c] += tap * w * (near ? 1.f : 1.f - .78f * spread);
                    }
                }
                float v[8], sum = 0;
                for (int i = 0; i < 8; ++i)
                {
                    v[i] = damp(pickup(i), i);
                    sum += v[i];
                    const int c = i % 2;
                    const float tap = pickup(i, .64f + .035f * i, lfo[c]);
                    out[c] += (i & 2 ? -.5f : .5f) * tap;
                    out[1-c] += (i & 4 ? -.32f : .32f) * v[i];
                }
                for (int i = 0; i < 8; ++i)
                {
                    const int c = i % 2;
                    const float weight = (i & 4) ? .6f + .6f * rise : 1.f - .6f * rise;
                    const float feed = x[c] + reflection[c] * (.22f + .52f * rise);
                    lines.setSample(i, write, .25f * sum - v[i] + (i & 4 ? -.5f : .5f) * weight * feed);
                }
                for (int c = 0; c < 2; ++c)
                    out[c] = out[c] * p[space::blend] + reflection[c] * field.direct * earlyGain * 2.4f;
            }
        }
        const float mid = (out[0] + out[1]) * .5f;
        for (int c = 0; c < 2; ++c)
            b.setSample(c, j, (mid + (out[c] - mid) * p[space::width]) * returnGain);
        if (voice.blend < 1 && (voice.blend += step) >= 1)
            std::copy_n(voice.next, paths, voice.current);
        if (++write == lines.getNumSamples())
            write = 0;
        valid = std::min(valid + 1, lines.getNumSamples());
    }
}
} // namespace ugc
