#include "Dsp.h"
#include "AmpGain.h"
#if JUCE_MAC
#include <Accelerate/Accelerate.h>
#endif
namespace ugc
{
static constexpr double pi = 3.14159265358979323846;
static float dbgain(float d)
{
    return std::pow(10.f, d * .05f);
}
void Biquad::set(int type, double hz, double q, double db, double sr, int shelfShape)
{
    const std::array<double, 6> key{(double)type, hz, q, db, sr, (double)shelfShape};
    if (key == coefficientKey)
        return;
    coefficientKey = key;
    hz = std::clamp(hz, 1., sr * .45);
    q = std::clamp(q, .1, 12.);
    double w = 2 * pi * hz / sr, c = std::cos(w), s = std::sin(w), alpha = s / (2 * q),
           A = std::pow(10., db / 40), aa0 = 1, bb0 = 1, bb1 = 0, bb2 = 0, aa1 = 0, aa2 = 0;
    if ((type == 1 || type == 2) && shelfShape > 0)
    {
        const double slope = shelfShape == 1 ? .5 : shelfShape == 2 ? 1. : 1.25;
        alpha = s * .5 * std::sqrt(std::max(.01, (A + 1 / A) * (1 / slope - 1) + 2));
    }
    switch (type)
    {
    case 0:
        bb0 = 1 + alpha * A;
        bb1 = -2 * c;
        bb2 = 1 - alpha * A;
        aa0 = 1 + alpha / A;
        aa1 = -2 * c;
        aa2 = 1 - alpha / A;
        break;
    case 1:
    {
        double t = 2 * std::sqrt(A) * alpha;
        bb0 = A * ((A + 1) - (A - 1) * c + t);
        bb1 = 2 * A * ((A - 1) - (A + 1) * c);
        bb2 = A * ((A + 1) - (A - 1) * c - t);
        aa0 = (A + 1) + (A - 1) * c + t;
        aa1 = -2 * ((A - 1) + (A + 1) * c);
        aa2 = (A + 1) + (A - 1) * c - t;
        break;
    }
    case 2:
    {
        double t = 2 * std::sqrt(A) * alpha;
        bb0 = A * ((A + 1) + (A - 1) * c + t);
        bb1 = -2 * A * ((A - 1) + (A + 1) * c);
        bb2 = A * ((A + 1) + (A - 1) * c - t);
        aa0 = (A + 1) - (A - 1) * c + t;
        aa1 = 2 * ((A - 1) - (A + 1) * c);
        aa2 = (A + 1) - (A - 1) * c - t;
        break;
    }
    case 3:
        bb0 = (1 + c) / 2;
        bb1 = -(1 + c);
        bb2 = bb0;
        aa0 = 1 + alpha;
        aa1 = -2 * c;
        aa2 = 1 - alpha;
        break;
    case 4:
        bb0 = (1 - c) / 2;
        bb1 = 1 - c;
        bb2 = bb0;
        aa0 = 1 + alpha;
        aa1 = -2 * c;
        aa2 = 1 - alpha;
        break;
    case 5:
        bb0 = 1;
        bb1 = -2 * c;
        bb2 = 1;
        aa0 = 1 + alpha;
        aa1 = -2 * c;
        aa2 = 1 - alpha;
        break;
    case 6:
        bb0 = alpha;
        bb1 = 0;
        bb2 = -alpha;
        aa0 = 1 + alpha;
        aa1 = -2 * c;
        aa2 = 1 - alpha;
        break;
    }
    b0 = bb0 / aa0;
    b1 = bb1 / aa0;
    b2 = bb2 / aa0;
    a1 = aa1 / aa0;
    a2 = aa2 / aa0;
    identity = b0 == 1 && b1 == a1 && b2 == a2;
}
void SlotDSP::prepare(double r, int requestedQuality)
{
    sr = r;
    // The outgoing reverse reader can look back two 2 s windows plus
    // twice the 100 ms overlap, as the write and read heads move apart.
    ring.setSize(2, (int)(r * 4.2) + 8);
    for (int q = 0; q < 4; ++q)
    {
        oversamplers[(size_t)q] = std::make_unique<juce::dsp::Oversampling<float>>(
            2, (size_t)q, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversamplers[(size_t)q]->initProcessing(chunkSize);
    }
    quality = std::clamp(requestedQuality, 0, 3);
    independentEcho.reset(r, .02);
    structureWet.reset(r, .005);
    reverb.setSampleRate(r);
    networkReverb.prepare(r);
    cabinetDSP.prepare(r);
    for (auto *s : {&inGain, &outGain, &wet, &send, &dryLevel})
        s->reset(r, .02);
    reset();
}
void SlotDSP::setQuality(int q)
{
    q = std::clamp(q, 0, 3);
    if (quality != q)
    {
        quality = q;
        reset();
    }
}
void SlotDSP::resetDynamics(float initialGain)
{
    dynamics = {};
    dynamics.slow[0] = dynamics.slow[1] = initialGain;
    for (int c = 0; c < 2; ++c)
    {
        envelope[c] = hold[c] = 0;
        gain[c] = initialGain;
        open[c] = false;
    }
    filters[0].reset();
    filters[1].reset();
    filters[2].reset();
}
void SlotDSP::reset()
{
    characterDSP.reset();
    cabinetDSP.reset();
    for (auto &f : filters)
        f.reset();
    if (oversamplers[(size_t)quality])
        oversamplers[(size_t)quality]->reset();
    // A reverb is cleared when leaving/entering its active lifetime. Other kinds
    // do not dirty it; avoid touching its large buffers during nonlinear graph edits.
    if (last == Kind::reverb)
        reverb.reset();
    networkReverb.reset();
    reverseWindow = {};
    parametersReady = false;
    structureWet.setCurrentAndTargetValue(1);
    phase = 0;
    delayTaps = {};
    echoPathReady = false;
    voicePhase.fill(0);
    allpassMemory = {};
    phaserFeedback = {};
    tapePhase.fill(0);
    duckEnvelope = 0;
    stopped = false;
    write = valid = dryWrite = 0;
    resetDynamics(1);
    for (int c = 0; c < 2; ++c)
    {
        previous[c] = 0;
        std::fill(std::begin(dryRing[c]), std::end(dryRing[c]), 0);
    }
    inGain.setCurrentAndTargetValue(1);
    outGain.setCurrentAndTargetValue(1);
    wet.setCurrentAndTargetValue(0);
    send.setCurrentAndTargetValue(1);
    dryLevel.setCurrentAndTargetValue(1);
}
float SlotDSP::read(float d, int c) const
{
    d = std::clamp(d, 1.f, (float)ring.getNumSamples() - 2);
    int whole = (int)d;
    if (whole > valid)
        return 0;
    float fraction = d - whole;
    int a = write - whole;
    if (a < 0)
        a += ring.getNumSamples();
    const int b = a == 0 ? ring.getNumSamples() - 1 : a - 1;
    return ring.getSample(c, a) * (1 - fraction) + (whole + 1 <= valid ? ring.getSample(c, b) * fraction : 0);
}
void SlotDSP::primeCommon(Kind kind, float input, float output, float mix, float dryGain, bool enabled, bool polarity)
{
    last = kind;
    inGain.setCurrentAndTargetValue(dbgain(input));
    outGain.setCurrentAndTargetValue(dbgain(output) * (polarity ? -1 : 1));
    wet.setCurrentAndTargetValue(enabled ? mix : 0);
    dryLevel.setCurrentAndTargetValue(enabled ? dryGain : 1);
}
void SlotDSP::push(float a, float b)
{
    ring.setSample(0, write, a);
    ring.setSample(1, write, b);
    if (++write == ring.getNumSamples())
        write = 0;
    valid = std::min(valid + 1, ring.getNumSamples());
}
float SlotDSP::shape(float x, int curve, float hard, float pos, float neg, float bias, float asym,
                     const float *points, float interpolation)
{
    x = (x + bias) * hard;
    float limit = x >= 0 ? pos * (1 + asym * .5f) : neg * (1 - asym * .5f);
    float t = x / std::max(.05f, limit), y = 0;
    switch (curve)
    {
    case 0:
        y = std::tanh(t);
        break;
    case 1:
        y = (2.f / (float)pi) * std::atan(t);
        break;
    case 2:
        t = std::clamp(t, -1.5f, 1.5f);
        y = t - t * t * t / 6.75f;
        break;
    case 3:
        y = std::clamp(t, -1.f, 1.f);
        break;
    case 4:
        y = std::abs(std::abs(std::fmod(t - 1, 4.f)) - 2) - 1;
        break;
    default:
    {
        float ix = (std::clamp(t, -1.f, 1.f) + 1) * 4;
        int j = std::min(7, (int)ix);
        float u = ix - j;
        u += interpolation * (u * u * (3 - 2 * u) - u);
        y = points[j] + (points[j + 1] - points[j]) * u;
        break;
    }
    }
    return y * limit / hard;
}
// Process a stage as a block so the system vector math library can evaluate the
// same tanh curve efficiently. Filter/envelope states still advance in sample order.
static void shapeBlock(juce::dsp::AudioBlock<float> &block, float drive, float headroom, int curve,
                       float hard, float pos, float neg, float bias, float asym, const float *points,
                       float interpolation)
{
    const int count = (int)block.getNumSamples();
    for (int c = 0; c < 2; ++c)
    {
        auto *data = block.getChannelPointer(c);
#if JUCE_MAC
        if (curve == 0)
        {
            std::array<float, chunkSize * 8> limits;
            const float positive = pos * (1 + asym * .5f), negative = neg * (1 - asym * .5f);
            for (int j = 0; j < count; ++j)
            {
                const float x = (data[j] * drive / headroom + bias) * hard;
                limits[j] = x >= 0 ? positive : negative;
                data[j] = x / std::max(.05f, limits[j]);
            }
            vvtanhf(data, data, &count);
            for (int j = 0; j < count; ++j)
                data[j] = data[j] * limits[j] / hard;
            continue;
        }
#endif
        for (int j = 0; j < count; ++j)
            data[j] = SlotDSP::shape(data[j] * drive / headroom, curve, hard, pos, neg, bias, asym, points,
                                     interpolation);
    }
}
void SlotDSP::process(juce::AudioBuffer<float> &b, const juce::AudioBuffer<float> &raw, Kind k,
                      const float *p, float input, float output, float mix, bool enabled, bool polarity,
                      double bpm, IRBank *ir)
{
    if (k != last)
    {
        reset();
        last = k;
    }
    const auto &definition = specs(k);
    jassert(definition.size() <= maxParams);
    // Derive targets before the existing parameter and wet/dry smoothers. Never
    // write linked values back into APVTS (including during offline automation).
    std::array<float, maxParams> linked;
    const int profileIndex = k == Kind::amp ? ampGain::profileIndex : pedalDrive::profileIndex;
    if ((k == Kind::drive || k == Kind::amp) && p[profileIndex] > 0 && p[profileIndex + 1] != 5.f)
    {
        std::copy_n(p, definition.size(), linked.begin());
        const auto &profile = k == Kind::amp ? ampGain::profile(p[profileIndex]) : pedalDrive::profile(p[profileIndex]);
        for (const auto &track : profile.tracks)
        {
            float &value = track.target == pedalDrive::mix ? mix : linked[track.target];
            value = track.applied(value, p[profileIndex + 1], k);
        }
        p = linked.data();
    }
    auto structural = [&](size_t i) { return structuralParameter(k, i); };
    // Kernel editing belongs to the IR worker; do not glide its metadata independently.
    auto continuous = [&](size_t i)
    {
        return definition[i].step == 0 && !(k == Kind::reverbPlus && i == plus::time) &&
               !(hasSplitLevels(k) &&
            (i == size_t(levelIndex(k) + 1) || i == size_t(levelIndex(k) + 2))) && !(k == Kind::ir && ((i >= 1 && i <= 10) || i >= 20)) &&
               !(k == Kind::delay && p[16] > .5f &&
                 (i == 0 || i == 3 || i == 15 || (i >= 23 && i < delay::path && (i - 23) % 3 == 0)));
    };
    if (!parametersReady)
    {
        for (size_t i = 0; i < definition.size(); ++i)
        {
            currentParams[i] = rawTargets[i] = p[i];
            evaluatedSmoothValues[i] = std::numeric_limits<float>::quiet_NaN();
            smoothParams[i].reset(sr, smoothingMs * .001);
            smoothParams[i].setCurrentAndTargetValue(
                definition[i].logarithmic ? std::log(std::max(p[i], .00001f)) : p[i]);
        }
        parametersReady = true;
    }
    bool structureChanged = false, moving = false;
    for (size_t i = 0; i < definition.size(); ++i)
    {
        if (structural(i))
            structureChanged |= currentParams[i] != p[i];
        else if (continuous(i))
        {
            if (rawTargets[i] != p[i])
            {
                rawTargets[i] = p[i];
                float target = definition[i].logarithmic ? std::log(std::max(p[i], .00001f)) : p[i];
                if (smoothParams[i].getTargetValue() != target)
                {
                    float previous = smoothParams[i].getCurrentValue();
                    smoothParams[i].reset(sr, smoothingMs * .001);
                    smoothParams[i].setCurrentAndTargetValue(previous);
                    smoothParams[i].setTargetValue(target);
                }
            }
            moving |= smoothParams[i].isSmoothing();
        }
        else
        {
            currentParams[i] = p[i];
            if (definition[i].step == 0)
            {
                const float target = rawTargets[i] == p[i]       ? smoothParams[i].getTargetValue()
                                     : definition[i].logarithmic ? std::log(std::max(p[i], .00001f))
                                                                 : p[i];
                rawTargets[i] = p[i];
                evaluatedSmoothValues[i] = std::numeric_limits<float>::quiet_NaN();
                smoothParams[i].setCurrentAndTargetValue(target);
            }
        }
    }
    structureWet.setTargetValue(structureChanged ? 0 : 1);
    int offset = 0;
    while (offset < b.getNumSamples())
    {
        if (structureChanged && structureWet.getCurrentValue() <= 0)
        {
            for (size_t i = 0; i < definition.size(); ++i)
                if (structural(i))
                    currentParams[i] = p[i];
            for (auto &filter : filters)
                filter.reset();
            characterDSP.reset();
            cabinetDSP.reset();
            if (k == Kind::chorus)
            {
                allpassMemory = {};
                phaserFeedback = {};
                valid = 0;
            }
            if (k == Kind::reverb || k == Kind::reverbPlus)
            {
                networkReverb.reset();
                reverseWindow = {};
                duckEnvelope = 0;
                if (k == Kind::reverb)
                    reverb.reset();
                valid = 0;
            }
            if (nonlinear(k))
                oversamplers[(size_t)quality]->reset();
            structureChanged = false;
            structureWet.setTargetValue(1);
        }
        int count = std::min(b.getNumSamples() - offset,
                             moving || structureChanged || structureWet.isSmoothing() ? 16 : chunkSize);
        for (size_t i = 0; i < definition.size(); ++i)
            if (continuous(i))
            {
                float value = smoothParams[i].getCurrentValue();
                if (evaluatedSmoothValues[i] != value)
                {
                    evaluatedSmoothValues[i] = value;
                    currentParams[i] = definition[i].logarithmic ? std::exp(value) : value;
                }
                smoothParams[i].skip(count);
            }
        float *channels[2] = {b.getWritePointer(0, offset), b.getWritePointer(1, offset)};
        float *detectorChannels[2] = {const_cast<float *>(raw.getReadPointer(0, offset)),
                                      const_cast<float *>(raw.getReadPointer(1, offset))};
        juce::AudioBuffer<float> segment(channels, 2, count), detectorSegment(detectorChannels, 2, count);
        processCore(segment, detectorSegment, k, currentParams.data(), input, output, mix, enabled, polarity,
                    bpm, ir);
        offset += count;
    }
}
void SlotDSP::processCore(juce::AudioBuffer<float> &b, const juce::AudioBuffer<float> &raw, Kind k,
                          const float *p, float input, float output, float mix, bool enabled, bool polarity,
                          double bpm, IRBank *ir)
{
    int n = b.getNumSamples();
    bool nl = nonlinear(k);
    if (ir && ir->kind != k)
        ir = nullptr;
    int delay = nl ? latency() : k == Kind::nam && ir ? ir->latency() : 0;
    inGain.setTargetValue(dbgain(input));
    outGain.setTargetValue(dbgain(output) * (polarity ? -1 : 1));
    bool trails = (k == Kind::reverbPlus && p[plus::trails] > .5f) ||
                  (k == Kind::delay && p[12] > .5f) || (k == Kind::reverb && p[8] > .5f) ||
                  (k == Kind::ir && p[19] > .5f && ir && (ir->hasA || ir->hasB));
    const auto levels = mixLevels(k, p, mix);
    wet.setTargetValue(enabled || trails ? levels.wet : 0);
    send.setTargetValue(enabled || !trails ? 1 : 0);
    dryLevel.setTargetValue(enabled ? levels.dry : 1.f);
    for (int j = 0; j < n; ++j)
    {
        float g = inGain.getNextValue(), inputSend = send.getNextValue();
        for (int c = 0; c < 2; ++c)
        {
            float x = b.getSample(c, j) * g;
            b.setSample(c, j, x * inputSend);
            dryRing[c][dryWrite] = x;
            dry.setSample(c, j, dryRing[c][(dryWrite - delay + 64) % 64]);
        }
        dryWrite = (dryWrite + 1) % 64;
    }
    bool run = enabled || wet.getCurrentValue() > .00001f;
    if (!run && !stopped)
    {
        if (k == Kind::compressor || k == Kind::gate)
            resetDynamics(1);
        characterDSP.reset();
        cabinetDSP.reset();
        // Discard old effect memory after the bypass fade, so it cannot return on re-enable.
        for (auto &filter : filters)
            filter.reset();
        valid = 0;
        allpassMemory = {};
        phaserFeedback = {};
        if (k == Kind::reverb)
            reverb.reset();
        networkReverb.reset();
        reverseWindow = {};
        if (k == Kind::reverbPlus) duckEnvelope = 0;
        if (oversamplers[(size_t)quality])
            oversamplers[(size_t)quality]->reset();
        if (ir)
        {
            ir->reset();
        }
        stopped = true;
    }
    if (run)
    {
        if (stopped && k == Kind::gate)
            resetDynamics(dbgain(-p[6]));
        stopped = false;
        if (k == Kind::eq && p[graphic::mode] > .5f)
        {
            for (int band = 0; band < graphic::count; ++band)
            {
                auto &filter = filters[band];
                const float gainDb = p[graphic::firstGain + band];
                if (gainDb == 0)
                {
                    filter.reset();
                    continue;
                }
                const auto &spec = graphic::bands[band];
                filter.set(spec.shape, spec.hz, spec.q, gainDb, sr);
                for (int channel = 0; channel < 2; ++channel)
                {
                    auto *samples = b.getWritePointer(channel);
                    for (int j = 0; j < n; ++j)
                        samples[j] = filter.tick(samples[j], channel);
                }
            }
        }
        else if (k == Kind::eq)
        {
            bool solo = false;
            for (int band = 0; band < 6; ++band)
                solo |= p[32 + band] > .5f;
            int counts[6]{};
            for (int band = 0; band < 6; ++band)
            {
                int z = 2 + band * 5, type = (int)p[z + 1];
                counts[band] =
                    solo ? (p[32 + band] > .5f ? 1 : 0)
                         : (p[z] > .5f ? ((type == 3 || type == 4) ? 1 + (int)p[38 + band] : 1) : 0);
                for (int stage = 0; stage < counts[band]; ++stage)
                    filters[band * 4 + stage].set(solo ? 6 : type, p[z + 2], p[z + 4], p[z + 3] * p[1], sr,
                                                  (int)p[44 + band]);
            }
            auto eq = [&](float x, int channel)
            {
                float result = solo ? 0.f : x;
                int auditionCount = 0;
                for (int band = 0; band < 6; ++band)
                {
                    if (solo && counts[band])
                    {
                        result += filters[band * 4].tick(x, channel);
                        ++auditionCount;
                    }
                    else if (!solo)
                        for (int stage = 0; stage < counts[band]; ++stage)
                            result = filters[band * 4 + stage].tick(result, channel);
                }
                return solo ? result / std::max(1, auditionCount) : result;
            };
            for (int j = 0; j < n; ++j)
            {
                float l = b.getSample(0, j), r = b.getSample(1, j);
                int target = (int)p[0];
                if (target >= 3)
                {
                    float m = (l + r) * .5f, side = (l - r) * .5f;
                    if (target == 3)
                        m = eq(m, 0);
                    else
                        side = eq(side, 1);
                    l = m + side;
                    r = m - side;
                }
                else
                {
                    if (target != 2)
                        l = eq(l, 0);
                    if (target != 1)
                        r = eq(r, 1);
                }
                b.setSample(0, j, l);
                b.setSample(1, j, r);
            }
        }
        else if (nl)
        {
            double rate = sr * (1 << quality);
            auto &oversampler = *oversamplers[(size_t)quality];
            filters[0].set(3, p[0], .707, 0, rate);
            filters[1].set(4, p[1], .707, 0, rate);
            int extended = k == Kind::amp ? 69 : 65;
            filters[2].set(1, p[extended + 4], .707, p[3], rate);
            filters[3].set(0, p[6], p[7], p[4], rate);
            filters[4].set(2, p[extended + 5], .707, p[5], rate);
            filters[5].set(3, p[8], .707, 0, rate);
            filters[6].set(4, p[9], .707, 0, rate);
            filters[7].set(3, 10, .707, 0, rate);
            int stages = (int)p[2], extension = k == Kind::amp ? 63 : 59;
            float driveGain[4]{}, stageLevel[4]{};
            filters[24].set(3, p[extension + 4], .707, 0, sr);
            filters[25].set(4, p[extension + 5], .707, 0, sr);
            // Keep the legacy dry path exact when both clean filters are at their open limits.
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < n; ++j)
                {
                    float x = dry.getSample(c, j);
                    if (p[extension + 4] > 20)
                        x = filters[24].tick(x, c);
                    if (p[extension + 5] < 20000)
                        x = filters[25].tick(x, c);
                    dry.setSample(c, j, x);
                }
            for (int st = 0; st < stages; ++st)
            {
                int z = 10 + st * 10;
                driveGain[st] = dbgain(p[z]);
                stageLevel[st] = dbgain(p[z + 7]);
                filters[8 + st * 2].set(3, p[z + 8], .707, 0, rate);
                filters[9 + st * 2].set(4, p[z + 9], .707, 0, rate);
            }
            for (int side = 0; side < 2; ++side)
            {
                int base = extended + 6 + side * 5, f = 26 + side * 3;
                filters[f].set(1, p[extended + 4], .707, p[base], rate);
                filters[f + 1].set(0, p[base + 3], p[base + 4], p[base + 1], rate);
                filters[f + 2].set(2, p[extended + 5], .707, p[base + 2], rate);
            }
            if (k == Kind::amp)
            {
                filters[16].set(2, p[90], .707, p[61], rate);
                filters[17].set(1, p[91], .707, p[62], rate);
                filters[32].set(1, p[86], .707, p[87], rate);
                filters[33].set(2, p[88], .707, p[89], rate);
            }
            float masterGain = k == Kind::amp ? dbgain(p[60]) : 1;
            const bool characterEnabled = hasCharacter(k);
            if (characterEnabled)
                characterDSP.configure(p + characterBase(k), rate);
            const float headroom = characterEnabled ? characterDSP.headroom() : 1;
            int toneAfter = k == Kind::amp && p[92] > .5f ? std::min(stages, (int)p[92]) : -1;
            juce::dsp::AudioBlock<float> block(b);
            auto up = oversampler.processSamplesUp(block);
            const int upCount = (int)up.getNumSamples();
            const bool pre = k == Kind::amp && p[59] < .5f && toneAfter < 0;
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < upCount; ++j)
                {
                    float x = up.getSample(c, j);
                    x = filters[1].tick(filters[0].tick(x, c), c);
                    for (int f = 26; f < 29; ++f)
                        x = filters[f].tick(x, c);
                    if (k == Kind::amp)
                        x = filters[33].tick(filters[32].tick(x, c), c);
                    up.setSample(c, j, x);
                }
            if (characterEnabled)
                characterDSP.beforeBlock(up);
            for (int c = 0; c < 2; ++c)
            {
                characterInputBuffer.copyFrom(c, 0, up.getChannelPointer(c), upCount);
                if (pre)
                    for (int j = 0; j < upCount; ++j)
                    {
                        float x = up.getSample(c, j);
                        for (int f = 2; f < 5; ++f)
                            x = filters[f].tick(x, c);
                        up.setSample(c, j, x);
                    }
            }
            for (int st = 0; st < stages; ++st)
            {
                if (p[extended + st] > .5f)
                {
                    const int z = 10 + st * 10;
                    for (int c = 0; c < 2; ++c)
                        stageDry.copyFrom(c, 0, up.getChannelPointer(c), upCount);
                    shapeBlock(up, driveGain[st], headroom, (int)p[z + 1], p[z + 2], p[z + 3], p[z + 4],
                               p[z + 5], p[z + 6], p + 50, p[extended + 16]);
                    for (int c = 0; c < 2; ++c)
                        for (int j = 0; j < upCount; ++j)
                        {
                            float x = up.getSample(c, j) * stageLevel[st] * headroom;
                            x = filters[9 + st * 2].tick(filters[8 + st * 2].tick(x, c), c);
                            const float clean = stageDry.getSample(c, j);
                            up.setSample(c, j, clean + p[extension + st] * (x - clean));
                        }
                }
                if (toneAfter == st + 1)
                    for (int c = 0; c < 2; ++c)
                        for (int j = 0; j < upCount; ++j)
                        {
                            float x = up.getSample(c, j);
                            for (int f = 2; f < 5; ++f)
                                x = filters[f].tick(x, c);
                            up.setSample(c, j, x);
                        }
            }
            if (!pre && toneAfter < 0)
                for (int c = 0; c < 2; ++c)
                    for (int j = 0; j < upCount; ++j)
                    {
                        float x = up.getSample(c, j);
                        for (int f = 2; f < 5; ++f)
                            x = filters[f].tick(x, c);
                        up.setSample(c, j, x);
                    }
            if (k == Kind::amp)
            {
                for (int c = 0; c < 2; ++c)
                    stageDry.copyFrom(c, 0, up.getChannelPointer(c), upCount);
                shapeBlock(up, masterGain, headroom, (int)p[93], p[94], p[97], p[98], p[95], p[96], p + 50,
                           p[extended + 16]);
                for (int c = 0; c < 2; ++c)
                    for (int j = 0; j < upCount; ++j)
                    {
                        const float clean = stageDry.getSample(c, j);
                        float x = clean + p[99] * (headroom * up.getSample(c, j) - clean);
                        up.setSample(c, j, filters[17].tick(filters[16].tick(x, c), c));
                    }
            }
#if !JUCE_INTEL
            if (characterEnabled)
                characterDSP.afterBlock(up, characterInputBuffer);
#endif
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < upCount; ++j)
                {
                    float x = up.getSample(c, j);
#if JUCE_INTEL
                    // Keep the harmonic path fused with its output filters on x86.
                    if (characterEnabled)
                        x = characterDSP.after(x, characterInputBuffer.getSample(c, j), c);
#endif
                    for (int f = 29; f < 32; ++f)
                        x = filters[f].tick(x, c);
                    for (int f = 5; f < 8; ++f)
                        x = filters[f].tick(x, c);
                    up.setSample(c, j, x);
                }
            oversampler.processSamplesDown(block);
        }
        else if (k == Kind::cabinet)
        {
            filters[0].set(3, p[0], .707, 0, sr);
            filters[1].set(4, p[1], .707, 0, sr);
            filters[2].set(0, p[2], p[4], p[3], sr);
            filters[3].set(0, p[5], p[7], p[6], sr);
            filters[4].set(0, p[8], p[10], p[9], sr);
            filters[5].set(0, p[11], p[15], p[12], sr);
            for (int stage = 0; stage < 3; ++stage)
            {
                filters[6 + stage].set(3, p[0], .707, 0, sr);
                filters[9 + stage].set(4, p[1], .707, 0, sr);
            }
            for (int band = 0; band < 2; ++band)
            {
                int z = 16 + band * 4;
                filters[12 + band].set(0, p[z + 1], p[z + 3], p[z + 2], sr);
            }
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < n; ++j)
                {
                    float x = b.getSample(c, j);
                    for (int f = 0; f < 6; ++f)
                        x = filters[f].tick(x, c);
                    for (int stage = 0; stage < (int)p[13]; ++stage)
                        x = filters[6 + stage].tick(x, c);
                    for (int stage = 0; stage < (int)p[14]; ++stage)
                        x = filters[9 + stage].tick(x, c);
                    for (int band = 0; band < 2; ++band)
                        if (p[16 + band * 4] > .5f)
                            x = filters[12 + band].tick(x, c);
                    b.setSample(c, j, x);
                }
            cabinetDSP.process(b, p);
        }
        else if (k == Kind::compressor || k == Kind::gate)
            processDynamics(b, raw, k, p);
        else if (k == Kind::nam)
        {
            if (ir)
                ir->render(b, p);
        }
        else if (k == Kind::ir)
        {
            if (ir)
                ir->render(b, p);
            filters[0].set(3, p[11], .707, 0, sr);
            filters[1].set(4, p[12], .707, 0, sr);
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < n; ++j)
                    b.setSample(c, j, filters[1].tick(filters[0].tick(b.getSample(c, j), c), c));
        }
        else if (k == Kind::chorus && p[modulation::mode] != modulation::chorus)
            processPhaserFlanger(b, p, bpm);
        else if (k == Kind::delay || k == Kind::chorus)
            processDelayChorus(b, k, p, bpm);
        else if (k == Kind::reverbPlus)
            processPlus(b, p, bpm);
        else if (k == Kind::reverb)
        {
            juce::Reverb::Parameters rp;
            rp.roomSize = p[0];
            rp.damping = p[1];
            rp.wetLevel = 1;
            rp.dryLevel = 0;
            rp.width = p[3];
            rp.freezeMode = p[7];
            reverb.setParameters(rp);
            const bool modern = p[space::type] > .5f;
            const bool network = modern || p[space::algorithm] > .5f;
            const float wetTrim = dbgain(p[space::trim]);
            filters[2].set(3, p[18], .707, 0, sr);
            filters[3].set(4, p[19], .707, 0, sr);
            const float duckAttack = (float)std::exp(-1 / (sr * p[25] * .001));
            const float duckRelease = (float)std::exp(-1 / (sr * p[26] * .001));
            for (int j = 0; j < n; ++j)
            {
                float l = b.getSample(0, j), r = b.getSample(1, j);
                if (network)
                {
                    l = filters[3].tick(filters[2].tick(l, 0), 0);
                    r = filters[3].tick(filters[2].tick(r, 1), 1);
                }
                float d = std::max(1.f, p[2] * (float)sr * .001f);
                b.setSample(0, j, p[2] > 0 ? read(d, 0) : l);
                b.setSample(1, j, p[2] > 0 ? read(d, 1) : r);
                push(l, r);
            }
            if (modern)
                networkReverb.processVoice(b, p);
            else if (network)
                networkReverb.process(b, p);
            else
                reverb.processStereo(b.getWritePointer(0), b.getWritePointer(1), n);
            filters[0].set(3, p[4], .707, 0, sr);
            filters[1].set(4, p[5], .707, 0, sr);
            for (int j = 0; j < n; ++j)
            {
                float peak = std::max(std::abs(dry.getSample(0, j)), std::abs(dry.getSample(1, j)));
                float coefficient = peak > duckEnvelope ? duckAttack : duckRelease;
                duckEnvelope = peak + coefficient * (duckEnvelope - peak);
                float duckGain = juce::Decibels::decibelsToGain(
                    -p[6] * std::max(0.f, juce::Decibels::gainToDecibels(duckEnvelope, -120.f) - p[24]));
                for (int c = 0; c < 2; ++c)
                {
                    float duck = p[27] > .5f ? duckGain : 1 / (1 + 4 * p[6] * std::abs(dry.getSample(c, j)));
                    b.setSample(c, j, filters[1].tick(filters[0].tick(b.getSample(c, j), c), c) * duck * wetTrim);
                }
            }
        }
    }
    bool numericalFault = false;
    for (int j = 0; j < n; ++j)
    {
        float originalWet = wet.getNextValue(), structure = structureWet.getNextValue();
        float m = originalWet * structure, g = outGain.getNextValue(),
              d = dryLevel.getNextValue() + originalWet * (1 - structure);
        for (int c = 0; c < 2; ++c)
        {
            float x = (dry.getSample(c, j) * d + b.getSample(c, j) * m) * g;
            const bool validSample = withinAudioNumericalRange(x);
            numericalFault |= !validSample;
            b.setSample(c, j, validSample ? x : 0);
        }
    }
    // Only retire the detector after the wet fade has ended. A quick
    // reversal during the fade keeps the envelope continuous.
    if (!enabled && (k == Kind::compressor || k == Kind::gate) && wet.getCurrentValue() == 0 && run)
    {
        resetDynamics(1);
        stopped = true;
    }
    if (numericalFault)
    {
        // Masking output alone leaves NaN in recursive filters forever. Recover only
        // this slot, without changing parameters, rebuilding kernels or freeing data.
        reset();
        if (k == Kind::ir && ir)
        {
            ir->reset();
            ir->fadeRemaining = 0;
        }
    }
}
} // namespace ugc
