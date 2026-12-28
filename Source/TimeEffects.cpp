#include "Dsp.h"
namespace ugc
{
static float modulationRate(const float *p, double bpm)
{
    static constexpr float beats[] = {.25f, .5f, 1, 2, 4, 8};
    return p[modulation::sync] > .5f ? (float)bpm / 60 / beats[std::clamp((int)p[modulation::division], 0, 5)]
                                     : p[modulation::rate];
}

void SlotDSP::processPhaserFlanger(juce::AudioBuffer<float> &b, const float *p, double bpm)
{
    const bool phaser = (int)p[modulation::mode] == modulation::phaser;
    const double phaseStep = modulationRate(p, bpm) / sr;
    const double stereoOffset = p[modulation::stereoPhase] / 360.;
    const float baseSamples = p[modulation::flangerDelay] * (float)(sr * .001);
    filters[0].set(3, p[modulation::lowCut], .707, 0, sr);
    filters[1].set(4, p[modulation::highCut], .707, 0, sr);
    auto sweepValue = [&](double position)
    {
        position -= std::floor(position);
        const float lfo = p[modulation::waveform] < .5f ? (float)std::sin(juce::MathConstants<double>::twoPi * position)
                                     : (float)(1 - 4 * std::abs(position - .5));
        if (!phaser)
            return baseSamples * (1 + .01f * p[modulation::flangerSweep] * lfo);
        const double hz = std::clamp(p[modulation::phaserCentre] * std::exp2((double)lfo * p[modulation::phaserSweep]),
                                     40., sr * .45);
        const float g = (float)std::tan(juce::MathConstants<double>::pi * hz / sr);
        return g / (1 + g);
    };

    // Interpolate the slow LFO's delay or filter coefficient between control points.
    float target[2] = {sweepValue(phase), sweepValue(phase + stereoOffset)};
    for (int start = 0; start < b.getNumSamples(); start += 16)
    {
        const int count = std::min(16, b.getNumSamples() - start);
        float value[2] = {target[0], target[1]};
        phase += count * phaseStep;
        phase -= std::floor(phase);
        target[0] = sweepValue(phase);
        target[1] = sweepValue(phase + stereoOffset);
        const float step[2] = {(target[0] - value[0]) / count, (target[1] - value[1]) / count};
        for (int j = start; j < start + count; ++j)
        {
            float input[2] = {b.getSample(0, j), b.getSample(1, j)}, wetSignal[2]{};
            for (int c = 0; c < 2; ++c)
            {
                float x;
                if (phaser)
                {
                    x = input[c] + p[modulation::feedback] * phaserFeedback[c];
                    for (auto &state : allpassMemory[c])
                    {
                        const float delta = (x - state) * value[c];
                        const float low = state + delta;
                        state = low + delta;
                        x = 2 * low - x;
                    }
                    phaserFeedback[c] = x;
                }
                else
                {
                    x = read(value[c], c);
                    input[c] += p[modulation::feedback] * x;
                }
                wetSignal[c] = filters[1].tick(filters[0].tick(x, c), c);
                value[c] += step[c];
            }
            if (!phaser)
                push(input[0], input[1]);
            const float mid = .5f * (wetSignal[0] + wetSignal[1]);
            for (int c = 0; c < 2; ++c)
                b.setSample(c, j, mid + (wetSignal[c] - mid) * p[modulation::width]);
        }
    }
}

float SlotDSP::tapRead(float samples, int tap, int channel, bool crossfade, float motion, bool noteTimed)
{
    // Move both read heads together during time changes. The LFO never retriggers a crossfade.
    auto readHead = [&](float base)
    {
        return read(base + motion, channel);
    };
    auto &t = delayTaps[(size_t)tap];
    const bool glide = !crossfade && t.current != 0 && (noteTimed || t.noteTimed || t.glideRemaining > 0);
    t.noteTimed = noteTimed;
    if (glide && samples != t.target)
    {
        t.glideRemaining = std::max(1, (int)(sr * .02));
        t.glideStep = (samples - t.current) / t.glideRemaining;
    }
    if (glide && t.glideRemaining > 0)
    {
        t.remaining = 0;
        t.target = samples;
        t.current = --t.glideRemaining == 0 ? samples : t.current + t.glideStep;
        return readHead(t.current);
    }
    t.glideRemaining = 0;
    if (!crossfade || t.current == 0)
    {
        t.current = t.target = t.from = samples;
        t.remaining = 0;
        return readHead(samples);
    }
    const int length = std::max(1, (int)(sr * .02));
    if (!t.remaining && std::abs(samples - t.current) > .01f)
    {
        t.from = t.current;
        t.target = samples;
        t.remaining = length;
    }
    if (!t.remaining)
        return readHead(t.current);
    float blend = 1.f - (float)t.remaining / length;
    float result = readHead(t.from) * (1 - blend) + readHead(t.target) * blend;
    if (--t.remaining == 0)
        t.current = t.target;
    return result;
}
void SlotDSP::processDelayChorus(juce::AudioBuffer<float> &b, Kind kind, const float *p, double bpm)
{
    const bool chorus = kind == Kind::chorus;
    const int mode = chorus ? 0 : (int)p[13];
    filters[0].set(3, p[chorus ? 8 : 6], .707, 0, sr);
    filters[1].set(4, p[chorus ? 9 : 7], .707, 0, sr);
    const bool independent = !chorus && p[delay::path] > .5f;
    if (!chorus)
    {
        if (!echoPathReady)
        {
            independentEcho.setCurrentAndTargetValue(independent ? 1.f : 0.f);
            echoPathReady = true;
        }
        if (independent && independentEcho.getCurrentValue() == 0.f)
        {
            filters[2].reset();
            filters[3].reset();
        }
        independentEcho.setTargetValue(independent ? 1.f : 0.f);
    }
    const bool firstPathActive = !chorus && (independent || independentEcho.isSmoothing());
    if (firstPathActive)
    {
        filters[2].set(3, p[delay::firstHP], .707, 0, sr);
        filters[3].set(4, p[delay::firstLP], .707, 0, sr);
    }
    static constexpr int shapes[]{0, 1, 3, 4};
    const float firstDrive = firstPathActive ? p[delay::firstDrive] : 0;
    const float firstGain = juce::Decibels::decibelsToGain(firstDrive);
    const int firstShape = firstPathActive ? shapes[std::clamp((int)p[delay::firstShape], 0, 3)] : 0;
    const bool motionActive = !chorus && (p[delay::wowDepth] > 0 || p[delay::flutterDepth] > 0);
    const double wowStep = motionActive ? p[delay::wowRate] / sr : 0;
    const double flutterStep = motionActive ? p[delay::flutterRate] / sr : 0;
    const float samplesPerMs = (float)(sr * .001);
    const bool freeze = !chorus && p[11] > .5f;
    const float feedback = chorus ? p[6] : delay::feedbackGain(p[4], freeze, p[delay::feedbackLimit]);
    const float attack = chorus ? 0 : (float)std::exp(-1 / (sr * p[19] * .001));
    const float release = chorus ? 0 : (float)std::exp(-1 / (sr * p[20] * .001));
    float readTimes[4]{};
    bool noteTimed[4]{};
    float levels[4]{};
    double increments[4]{};
    const float saturationGain = chorus ? 1 : juce::Decibels::decibelsToGain(p[8]);
    if (chorus)
    {
        const float rate = modulationRate(p, bpm);
        for (int v = 0; v < 4; ++v)
        {
            const float position = p[3] > 1 ? 2.f * v / (p[3] - 1) - 1 : 0;
            levels[v] = juce::Decibels::decibelsToGain(p[17 + v * 4]);
            increments[v] = rate * std::pow(2.f, position * p[13]) / sr;
        }
    }
    else
    {
        const float beatMs = 60000.f / (float)bpm;
        auto noteMs = [&](int note)
        {
            const auto index = std::clamp(note, 0, (int)std::size(delay::notes) - 1);
            return beatMs * delay::notes[index].beats;
        };
        if (mode == 3)
            for (int tap = 0; tap < (int)p[22]; ++tap)
            {
                const int z = 23 + tap * 3;
                const int division = (int)p[delay::tapDivisionBase + tap];
                noteTimed[tap] = division != 0;
                const float ms = noteTimed[tap] ? std::clamp(noteMs(division - 1), 1.f, 3900.f) : p[z];
                readTimes[tap] = ms * (float)sr * .001f;
                levels[tap] = juce::Decibels::decibelsToGain(p[z + 1]);
            }
        else
        {
            const int triplet = (int)p[delay::tripletDivision];
            const float leftMs = p[1] > .5f ? noteMs(delay::mainNote((int)p[2], triplet)) : p[0];
            const bool rightIndependent = mode != 1 && p[14] > .5f;
            const float rightMs = mode == 1 ? leftMs : rightIndependent ? p[15] : leftMs + p[3];
            readTimes[0] = std::clamp(leftMs, 1.f, 3900.f) * (float)sr * .001f;
            readTimes[1] = std::clamp(rightMs, 1.f, 3900.f) * (float)sr * .001f;
            noteTimed[0] = p[1] > .5f && triplet != 0;
            noteTimed[1] = noteTimed[0] && !rightIndependent;
        }
    }
    for (int j = 0; j < b.getNumSamples(); ++j)
    {
        float out[2]{}, repeats[2]{};
        const float split = firstPathActive ? independentEcho.getNextValue() : 0.f;
        float motion = 0;
        if (motionActive)
        {
            constexpr auto cycle = juce::MathConstants<double>::twoPi;
            motion = samplesPerMs * (float)(p[delay::wowDepth] * std::sin(cycle * tapePhase[0]) +
                                            p[delay::flutterDepth] * std::sin(cycle * tapePhase[1]));
            tapePhase[0] += wowStep;
            tapePhase[1] += flutterStep;
            for (auto &angle : tapePhase)
                if (angle >= 1)
                    angle -= 1;
        }
        float left = b.getSample(0, j), right = b.getSample(1, j);
        for (int c = 0; c < 2; ++c)
        {
            if (chorus)
            {
                const int voices = (int)p[3];
                for (int v = 0; v < voices; ++v)
                {
                    int z = 15 + v * 4;
                    float position = voices > 1 ? 2.f * v / (voices - 1) - 1 : 0;
                    double ph = voicePhase[v] + c * p[4] / 360 + v * p[5] / std::max(1, voices) + p[z] / 360;
                    ph -= std::floor(ph);
                    float lfo = p[7] < .5f ? (float)std::sin(juce::MathConstants<double>::twoPi * ph)
                                           : (float)(1 - 4 * std::abs(ph - .5));
                    float ms = std::clamp(p[2] + p[z + 1] + p[1] * (1 + position * p[14]) * lfo, 1.f, 80.f);
                    float pan = c == 0 ? 1 - std::max(0.f, p[z + 3]) : 1 + std::min(0.f, p[z + 3]);
                    out[c] += read(ms * (float)sr * .001f, c) * levels[v] * pan / voices;
                }
            }
            else if (mode == 3)
            {
                int taps = (int)p[22];
                for (int tap = 0; tap < taps; ++tap)
                {
                    int z = 23 + tap * 3;
                    float pan = c == 0 ? 1 - std::max(0.f, p[z + 2]) : 1 + std::min(0.f, p[z + 2]);
                    out[c] += tapRead(readTimes[tap], tap * 2 + c, c, p[16] > .5f, motion, noteTimed[tap]) * levels[tap] *
                              pan / taps;
                }
            }
            else
                out[c] = tapRead(readTimes[c], c, c, p[16] > .5f, motion, noteTimed[c]);
            // The loop always receives filtered repeats. Legacy also monitors that signal.
            repeats[c] = filters[1].tick(filters[0].tick(out[c], c), c);
            if (split == 0)
                out[c] = repeats[c];
            else if (split < 1)
                out[c] = repeats[c] + split * (out[c] - repeats[c]);
        }
        const float cross = chorus ? 0 : mode == 2 ? 1 : p[5];
        float fb[2] = {repeats[0] * (1 - cross) + repeats[1] * cross, repeats[1] * (1 - cross) + repeats[0] * cross};
        if (!chorus && p[8] > 0)
        {
            const float g = saturationGain;
            for (float &x : fb)
                x = shape(x * g, shapes[std::clamp((int)p[17], 0, 3)], 1, 1, 1, 0, 0, nullptr) / g;
        }
        float inLeft = left, inRight = right;
        if (!chorus && mode == 1)
            inLeft = inRight = (left + right) * .5f;
        if (!chorus && mode == 2)
        {
            inLeft = (left + right) * .5f;
            inRight = 0;
        }
        if (firstPathActive)
        {
            // Colour only newly recorded audio. Recirculated repeats bypass this stage.
            auto record = [&](float input, int c)
            {
                const float eq = filters[3].tick(filters[2].tick(freeze ? 0.f : input, c), c);
                float x = eq;
                if (firstDrive > 0)
                {
                    const float shaped = shape(eq * firstGain, firstShape, 1, 1, 1, 0, 0, nullptr) / firstGain;
                    x += std::min(firstDrive, 1.f) * (shaped - eq);
                }
                return split == 1.f ? x : input + split * (x - input);
            };
            inLeft = record(inLeft, 0);
            inRight = record(inRight, 1);
        }
        push((freeze ? 0 : inLeft) + fb[0] * feedback,
             (freeze ? 0 : inRight) + fb[1] * feedback);
        float duck = 1;
        if (!chorus)
        {
            float level = std::max(std::abs(left), std::abs(right));
            float coefficient = level > duckEnvelope ? attack : release;
            duckEnvelope = level + coefficient * (duckEnvelope - level);
            duck = p[21] < .5f
                       ? 1 / (1 + 4 * p[9] * level)
                       : juce::Decibels::decibelsToGain(
                             -p[9] *
                             std::max(0.f, juce::Decibels::gainToDecibels(duckEnvelope, -120.f) - p[18]));
        }
        float mid = (out[0] + out[1]) * .5f;
        for (int c = 0; c < 2; ++c)
            b.setSample(c, j, (mid + (out[c] - mid) * p[10]) * duck);
        if (chorus)
        {
            for (int v = 0; v < 4; ++v)
            {
                voicePhase[v] += increments[v];
                voicePhase[v] -= std::floor(voicePhase[v]);
            }
        }
    }
}
} // namespace ugc
