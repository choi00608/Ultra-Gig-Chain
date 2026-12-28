#include "Dsp.h"

namespace ugc
{
// Reverb and Reverb+ are mutually exclusive in a single processing lane.
// Reuse its delay lines and validity counter. No large clears on mode switches.
void NetworkReverb::processPlusTank(juce::AudioBuffer<float> &b, const float *p)
{
    const int mode = (int)p[plus::mode];
    const bool cloud = mode == plus::cloud, shimmer = mode == plus::shimmer;
    const float ms = (float)rate * .001f;
    const float decay = p[cloud ? plus::cloudDecay : shimmer ? plus::shimmerDecay : plus::reverseDecay];
    const float scale = cloud ? 1.f : shimmer ? .83f : .42f;
    constexpr float lengths[]{21.73f, 27.83f, 33.19f, 40.43f, 49.37f, 56.77f, 64.91f, 76.57f};
    float delays[8], gain[8];
    for (int i = 0; i < 8; ++i)
    {
        delays[i] = std::round(ms * lengths[i] * scale);
        gain[i] = std::exp(-6.9077553f * delays[i] / (decay * (float)rate));
    }
    const float angle = .78539816f * (cloud ? p[plus::tank] : .93f);
    const float cs = std::cos(angle), sn = std::sin(angle);
    const auto pole = [this](float hz)
    { return 1.f - std::exp(-juce::MathConstants<float>::twoPi * hz / (float)rate); };
    const float colour = cloud ? p[plus::tone] : .75f;
    const float cut = pole(1000.f + colour * 14500.f);
    const float lowPole = pole(320.f);
    const float bass = cloud ? juce::Decibels::decibelsToGain(p[plus::lowEnd]) - 1.f : 0;
    const float diff = cloud ? p[plus::diffusion] : .73f;
    const float pitchHP = pole(p[plus::pitchHP]), pitchLP = pole(p[plus::pitchLP]);
    const bool enabled[] = {shimmer && p[plus::voice1] > .5f, shimmer && p[plus::voice2] > .5f};
    const float amount = enabled[0] || enabled[1] ? p[plus::amount] : 0;
    const bool inputShift = amount > 0 && p[plus::routing] != 1;
    const bool regen = amount > 0 && p[plus::routing] != 0 && p[plus::feedback] > 0;
    const float fraction = enabled[0] ? (enabled[1] ? p[plus::balance] : 0.f) : 1.f;
    const float grain = 64.f * ms;
    float step[2]{};
    for (int v = 0; v < 2; ++v)
        if (enabled[v])
            step[v] = (1.f - std::exp2((p[plus::pitch1+v] + .01f * p[plus::cents1+v]) / 12.f)) / grain;

    if (shimmer)
        for (int path = 0; path < 2; ++path)
            if (!(path == 0 ? inputShift : regen))
                for (int c = 0; c < 2; ++c)
                    voice.pitchLow[path][c] = voice.pitchHigh[path][c] = 0;

    for (int j = 0; j < b.getNumSamples(); ++j)
    {
        float x[]{b.getSample(0,j), b.getSample(1,j)};
        float line[8], pickup[2]{};
        for (int i = 0; i < 8; ++i)
        {
            const float y = read(lines, i, delays[i]);
            high[i] += cut * (y - high[i]);
            line[i] = (y + (.38f - .31f * colour) * (high[i] - y)) * gain[i];
            pickup[i & 1] += (i & 2 ? -.5f : .5f) * line[i];
        }
        if (shimmer)
        {
            // Two staggered, complementary Hann windows per voice. The phase
            // increment is the slope of the read delay, in samples per sample.
            float head[2][2]{}, weight[2]{};
            for (int v = 0; v < 2; ++v)
                if (enabled[v] && (inputShift || regen))
                {
                    const float phase = voice.pitchPhase[v];
                    head[v][0] = 2 + grain * phase;
                    head[v][1] = 2 + grain * (phase < .5f ? phase + .5f : phase - .5f);
                    weight[v] = .5f - .5f * std::cos(phase * juce::MathConstants<float>::twoPi);
                    const float next = phase + step[v];
                    voice.pitchPhase[v] = next - std::floor(next);
                }
            for (int c = 0; c < 2; ++c)
            {
                auto pitch = [&](int path, float source)
                {
                    float &lowPass = voice.pitchLow[path][c], &highPass = voice.pitchHigh[path][c];
                    lowPass += pitchHP * (source - lowPass);
                    highPass += pitchLP * (source - lowPass - highPass);
                    const int channel = path * 2 + c;
                    diffusion.setSample(channel, write, highPass);
                    float shifted = 0;
                    for (int v = 0; v < 2; ++v)
                        if (enabled[v])
                        {
                            const float a = read(diffusion, channel, head[v][0]);
                            const float b2 = read(diffusion, channel, head[v][1]);
                            shifted += (v ? fraction : 1-fraction) * (b2 + weight[v] * (a - b2));
                        }
                    return shifted;
                };
                if (inputShift)
                    x[c] += amount * (pitch(0, x[c]) - x[c]);
                else
                    diffusion.setSample(c, write, 0);
                if (regen)
                {
                    // Replace a bounded share of the circulating signal. Neither
                    // adding a second voice nor increasing Decay doubles loop gain.
                    const float shifted = std::tanh(pitch(1, pickup[c]));
                    const float mix = .72f * amount * p[plus::feedback];
                    for (int i = c; i < 8; i += 2)
                        line[i] += mix * ((i & 4 ? -.4f : .4f) * shifted - line[i]);
                }
                else
                    diffusion.setSample(c+2, write, 0);
            }
        }
        else if (cloud)
        {
            for (int c = 0; c < 2; ++c)
            {
                low[c] += lowPole * (x[c] - low[c]);
                x[c] += bass * low[c];
                const float phase = voice.phase + c * p[plus::phase] / 360.f;
                const float motion = ms * p[plus::mod] * std::sin(phase * juce::MathConstants<float>::twoPi);
                for (int stage = 0; stage < 3; ++stage)
                {
                    auto &mem = stage == 2 ? early : diffusion;
                    const int ch = stage == 2 ? c : stage * 2 + c;
                    const float t = ms * (stage == 0 ? 4.7f : stage == 1 ? 12.9f : 22.1f) * (1 + .087f * c);
                    const float prior = read(mem, ch, t + motion * (stage == 1 ? -1.23f : .68f));
                    const float g = diff * (.77f - stage * .045f);
                    const float v = x[c] + g * prior;
                    mem.setSample(ch, write, v);
                    x[c] = prior - g * v;
                }
            }
            voice.phase += p[plus::rate] / (float)rate;
            if (voice.phase >= 1) voice.phase -= 1;
        }
        // Three orthogonal butterfly stages vary the scattering without feeding
        // modulation or an extra gain factor into the decay loop.
        for (int stride = 1; stride <= 4; stride *= 2)
            for (int i = 0; i < 8; ++i)
                if (!(i & stride))
                {
                    const float a = line[i], v = line[i + stride];
                    line[i] = cs * a + sn * v;
                    line[i + stride] = sn * a - cs * v;
                }
        for (int i = 0; i < 8; ++i)
            lines.setSample(i, write, line[(i+3) % 8] + (i & 4 ? -.5f : .5f) * x[i & 1]);
        for (int c = 0; c < 2; ++c)
        {
            const float tail = pickup[c] * std::sqrt(std::clamp(2.f / decay, .12f, 3.f));
            const float wet = cloud ? .33f * x[c] + .88f * tail
                            : shimmer ? .16f * x[c] + 1.12f * tail
                                      : .58f * x[c] + .66f * tail;
            b.setSample(c, j, wet);
        }
        if (++write == lines.getNumSamples()) write = 0;
        valid = std::min(valid + 1, lines.getNumSamples());
    }
}

void SlotDSP::processPlus(juce::AudioBuffer<float> &b, const float *p, double bpm)
{
    const int mode = (int)p[plus::mode];
    if (mode == plus::cloud)
    {
        const float samples = p[plus::preDelay] * (float)sr * .001f;
        for (int j=0; j<b.getNumSamples(); ++j)
        {
            const float l = b.getSample(0,j), r = b.getSample(1,j);
            if (samples > 0)
                for (int c=0; c<2; ++c)
                    b.setSample(c,j,read(samples,c));
            push(l,r);
        }
    }
    networkReverb.processPlusTank(b,p);
    const int target = (int)std::round(plus::windowMs(p[plus::sync] > .5f, p[plus::time],
                                                      (int)p[plus::division], bpm) * sr * .001);
    filters[0].set(3,p[plus::hp],.707,0,sr);
    filters[1].set(4,p[plus::lp],.707,0,sr);
    const float attack = (float)std::exp(-1000. / (sr * p[plus::duckAttack]));
    const float release = (float)std::exp(-1000. / (sr * p[plus::duckRelease]));
    const float trim = juce::Decibels::decibelsToGain(p[plus::trim]);
    for (int j=0; j<b.getNumSamples(); ++j)
    {
        float wet[]{b.getSample(0,j), b.getSample(1,j)};
        if (mode == plus::reverse)
        {
            // At the boundary latch the next duration. Reading 1+2n samples back
            // traverses the just-completed window in reverse. Dry never waits.
            auto &w = reverseWindow;
            if (w.position >= w.length)
            {
                w.previous = w.length;
                w.length = target;
                w.position = 0;
            }
            const float cross = std::min((float)sr * p[plus::crossfade] * .001f, w.length * .45f);
            const float a = std::min(1.f, w.position / cross);
            const float fade = a * a * (3.f - 2.f * a);
            const float u = (float)w.position / w.length;
            const float up = p[plus::attack] > 0 ? std::min(1.f, 100.f * u / p[plus::attack]) : 1.f;
            // Extend the release through the overlap. The previous reader
            // must resume at its last envelope level, not jump back to unity.
            const float releaseSamples = w.length * .01f * p[plus::release];
            const float down = std::min(1.f, (w.length-w.position+cross) / (releaseSamples+cross));
            const float oldCross = std::min((float)sr * p[plus::crossfade] * .001f, w.previous * .45f);
            const float oldGain = w.previous > 0 ? oldCross / (w.previous * .01f * p[plus::release] + oldCross) : 0.f;
            const float envelope = down * (up + p[plus::shape] * (up*up*up - up));
            const float back = 1.f + 2.f * w.position;
            for (int c=0; c<2; ++c)
            {
                // Both heads advanced during the last window. Continue exactly
                // one sample before its final read, including on tempo changes.
                const float old = fade < 1 && w.previous > 0
                                      ? read(back + 2.f * w.previous, c) * (1.f - fade) * oldGain : 0.f;
                const float rev = old + read(back,c) * fade * envelope;
                b.setSample(c,j,rev + (wet[c]-rev) * p[plus::forward]);
            }
            push(wet[0],wet[1]);
            ++w.position;
        }
        const float peak = std::max(std::abs(dry.getSample(0,j)), std::abs(dry.getSample(1,j)));
        duckEnvelope = peak + (peak > duckEnvelope ? attack : release) * (duckEnvelope - peak);
        float gain = trim;
        if (p[plus::duck] > 0)
        {
            const float excess = juce::Decibels::gainToDecibels(duckEnvelope, -120.f) - p[plus::threshold];
            if (excess > 0)
                gain *= juce::Decibels::decibelsToGain(-p[plus::duck] * excess);
        }
        const float mid = .5f * (b.getSample(0,j)+b.getSample(1,j));
        for (int c=0; c<2; ++c)
        {
            const float v = mid + p[plus::width] * (b.getSample(c,j)-mid);
            b.setSample(c,j,filters[1].tick(filters[0].tick(v,c),c) * gain);
        }
    }
}
} // namespace ugc
