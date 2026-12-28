#include "Dsp.h"

namespace ugc
{
float comp::reduction(float detectorDb, const float *p)
{
    // In feedback the detected signal already includes the previous gain.
    // For a hard knee, GR = (R - 1) * (input - GR - threshold).
    const float slope = p[topology] > .5f ? p[ratio] - 1 : 1 - 1 / p[ratio];
    const float d = detectorDb - p[threshold];
    const float half = p[knee] * .5f;
    float over = std::max(0.f, d);
    if (half > 0 && std::abs(d) < half)
        over = (d + half) * (d + half) / (4 * half);
    // Smoothly vary the slope above the knee. Both endpoints are monotonic.
    if (p[contour] != 0)
        over *= 1 + .55f * p[contour] * over / (over + 12.f);
    return std::min(p[range], slope * over);
}

float comp::staticReduction(float inputDb, const float *p)
{
    if (p[topology] < .5f)
        return reduction(inputDb, p);
    float lo = 0, hi = p[range];
    for (int i = 0; i < 16; ++i)
    {
        const float mid = (lo + hi) * .5f;
        if (reduction(inputDb - mid, p) > mid)
            lo = mid;
        else
            hi = mid;
    }
    return (lo + hi) * .5f;
}

void SlotDSP::processDynamics(juce::AudioBuffer<float> &b, const juce::AudioBuffer<float> &raw,
                              Kind k, const float *p)
{
    const bool compressor = k == Kind::compressor;
    const bool feedback = compressor && p[comp::topology] > .5f;
    const bool dual = compressor && p[comp::recovery] > .5f;
    const bool track = compressor && p[comp::autoMakeup] > .5f && p[comp::compensation] > .5f;
    const bool touch = compressor && (p[comp::preserve] > 0 || p[comp::sustain] > 0);
    const bool colour = compressor && p[comp::colour] > 0;
    const bool tone = compressor && p[comp::tone] != 0;
    const auto pole = [this](float ms) { return (float)std::exp(-1.0 / (sr * ms * .001)); };
    const auto dbgain = [](float db) { return std::pow(10.f, db * .05f); };
    const float slowRelease = dual ? pole(std::max(p[comp::slowTime], p[comp::release])) : 0;
    const float memoryAttack = dual ? pole(85) : 0;
    const float body = touch ? pole(36) : 0;
    const float fast = touch ? pole(1.4f) : 0;
    const float tail = touch ? pole(380) : 0;
    const float trackRise = track ? pole(240) : 0;
    const float trackFall = track ? pole(65) : 0;
    const float drive = colour ? dbgain(-p[comp::headroom]) : 1;
    const float bias = colour ? .55f * p[comp::harmonics] : 0;
    const float centre = std::tanh(bias);
    const float scale = 1 / (drive * (1 - centre * centre));
    const float tilt = tone ? dbgain(p[comp::tone]) - 1 : 0;
    const float tonePole = (float)std::exp(-juce::MathConstants<double>::twoPi * 1600 / sr);
    filters[0].set(3, p[8], .707, 0, sr);
    filters[1].set(4, p[9], .707, 0, sr);
    const float attack = std::exp(-1.f / (float)(sr * p[3] * .001));
    const float release = std::exp(-1.f / (float)(sr * p[4] * .001));
    const float rmsCoeff = pole(p[16]);
    const bool guitar = !compressor && p[gate::response] > .5f;
    const bool focus = guitar && p[gate::emphasis] != 0;
    if (colour)
        filters[2].set(3, 10, .707, 0, sr);
    else if (focus)
        filters[2].set(0, p[gate::focusHz], .85, p[gate::emphasis], sr);
    else
        filters[2].reset();
    const float peakDecay = guitar ? pole(5) : 0, bodyDecay = guitar ? pole(32) : 0;
    const float tailBuild = guitar ? pole(90) : 0, tailDecay = guitar ? pole(360) : 0;
    const float shortRelease = guitar ? pole(p[4] * .22f) : release;
    const float longRelease = guitar ? pole(p[4] * 2.5f) : release;
    const float meterDecay = compressor ? 0 : pole(45);
    const bool tracking = guitar && p[gate::tracking] > .5f;
    if (!tracking)
        dynamics.offset = 0;
    // Start the new detector closed. Opening uses Attack even when the first
    // block after a transport reset contains a note. Legacy starts at unity.
    if (guitar && dynamics.meter.phase == gate::idle)
        gain[0] = gain[1] = dbgain(-p[gate::range]);
    if (!compressor && dynamics.guitar != guitar)
    {
        dynamics.guitar = guitar;
        dynamics.warmup = 0;
        for (auto &channel : dynamics.channel) channel = {};
        for (auto &remaining : hold) remaining = 0;
    }
    const float openDb = std::min(0.f, p[0] + dynamics.offset);
    const float closeDb = compressor ? 0 : openDb - p[gate::hysteresis];
    const int ready = (int)(sr * .025);
    const float holdSamples = (float)(sr * p[5] * .001);
    float lastLevel[2]{}, lastClose[2]{}, lastTarget[2]{};
    bool timing[2]{};
    float makeup = p[12];
    if (compressor && p[13] > .5f && !track)
        makeup += -.5f * p[0] * (1 - 1 / p[1]);
    const float makeupGain = dbgain(makeup);
    auto &state = dynamics;
    float lowestGain = 1;
    for (int j = 0; j < b.getNumSamples(); ++j)
    {
        float level[2]{}, listen[2]{}, lift[2]{};
        for (int c = 0; c < 2; ++c)
        {
            float x = p[10] > .5f ? raw.getSample(c, j) : b.getSample(c, j);
            if (feedback)
                x *= gain[c];
            x = filters[1].tick(filters[0].tick(x, c), c);
            if (focus)
                x = filters[2].tick(x, c);
            listen[c] = x;
            envelope[c] = rmsCoeff * envelope[c] + (1 - rmsCoeff) * x * x;
            level[c] = std::abs(x) * (1 - p[7]) + std::sqrt(envelope[c]) * p[7];
        }
        const float linked = std::max(level[0], level[1]);
        if (!compressor)
        {
            state.meterGain = std::max(linked, state.meterGain * meterDecay);
            if (guitar && state.warmup < ready) ++state.warmup;
        }
        for (int c = 0; c < 2; ++c)
        {
            const float detection = level[c] * (1 - p[11]) + linked * p[11];
            auto &ch = state.channel[c];
            float effectiveRelease = release;
            float pickBoost = 0;
            if (guitar)
            {
                // Short peak memory bridges waveform crossings. Measure pick contrast
                // against the recent body, never against an empty detector on startup.
                ch.peak = std::max(detection, ch.peak * peakDecay);
                ch.body = ch.peak + bodyDecay * (ch.body - ch.peak);
                if (state.warmup >= ready)
                {
                    const float rise = (ch.peak - 1.6f * ch.body) / (ch.peak + 1.e-7f);
                    pickBoost = 10 * p[gate::sensitivity] * std::max(0.f, rise);
                }
            }
            const float db = 20 * std::log10(std::max(1.e-9f, guitar ? ch.peak : detection));
            float reduction = 0;
            if (compressor)
            {
                reduction = comp::reduction(db, p);
                if (touch)
                {
                    // Compare fast and body envelopes to separate attacks from
                    // decaying notes. Fade the lift out below the useful signal.
                    auto &a = state.fastLevel[c];
                    auto &v = state.bodyLevel[c];
                    a = detection + fast * (a - detection);
                    v = detection + body * (v - detection);
                    auto &peak = state.tail[c];
                    peak = std::max(a, peak * tail);
                    const float transient = std::clamp((a - v) / (a + .00001f), 0.f, 1.f);
                    reduction *= 1 - p[comp::preserve] * transient;
                    const float falling = std::clamp((peak - a) / (peak + .00001f), 0.f, 1.f);
                    const float active = std::clamp((a - .0005f) * 250.f, 0.f, 1.f);
                    lift[c] = p[comp::sustain] * falling * active * (1 - transient);
                }
            }
            else
            {
                lastLevel[c] = db;
                lastClose[c] = closeDb;
                if (guitar)
                {
                    // Only an established note earns a lower closing threshold.
                    // The extension expires even if residual noise stays constant.
                    if (db >= openDb)
                        ch.tail = 1 + tailBuild * (ch.tail - 1);
                    else
                        ch.tail *= tailDecay;
                    const float tailDb = 12 * p[gate::sustain] * ch.tail;
                    const float closeAt = closeDb - tailDb;
                    if (db + pickBoost >= openDb)
                        open[c] = true;
                    if (open[c] && db + pickBoost >= closeAt)
                        hold[c] = holdSamples;
                    else if (open[c])
                    {
                        // A return to the hysteresis band restarts the full countdown.
                        hold[c] = std::min(hold[c], holdSamples);
                        if (hold[c] > 0) hold[c] -= 1;
                        else open[c] = false;
                    }
                    lastClose[c] = open[c] ? closeAt : closeDb;
                    timing[c] = open[c] && db + pickBoost < closeAt;
                    // A deep drop closes quickly. A shallow decay near the lower
                    // threshold releases gently. Interpolate time constants in pole space.
                    const float depth = std::clamp((closeDb - db - 3) / 15, 0.f, 1.f);
                    const float shaped = longRelease + depth * (shortRelease - longRelease);
                    effectiveRelease += p[gate::adaptive] * (shaped - release);
                }
                else
                {
                    if (db >= openDb)
                    {
                        open[c] = true;
                        hold[c] = holdSamples;
                    }
                    else if (db < closeDb)
                    {
                        if (hold[c] > 0) --hold[c];
                        else open[c] = false;
                    }
                    timing[c] = open[c] && db < closeDb;
                }
                if (!open[c])
                {
                    const float distance = std::max(0.f, openDb - db);
                    const float softDistance = p[2] > 0 && distance < p[2]
                                                   ? distance * distance / (2 * p[2])
                                                   : distance - p[2] * .5f;
                    reduction = p[14] > .5f ? p[6] : std::max(0.f, softDistance * (p[1] - 1));
                }
            }
            float target = dbgain(-std::min(p[6], reduction));
            if (!compressor) lastTarget[c] = target;
            if (k == Kind::compressor && p[14] > .5f)
                effectiveRelease =
                    (float)std::exp(-1.0 / (sr * p[4] * .001 * (.35 + .65 * (1 - gain[c]))));
            float coeff = k == Kind::gate ? (target > gain[c] ? attack : effectiveRelease)
                                          : (target < gain[c] ? attack : effectiveRelease);
            if (k == Kind::compressor)
            {
                if (target < gain[c])
                    hold[c] = (float)(sr * p[5] * .001);
                else if (hold[c] > 0)
                {
                    --hold[c];
                    target = gain[c];
                }
            }
            const bool attacking = k == Kind::gate ? target > gain[c] : target < gain[c];
            // Limit the per-sample loop step at very fast attacks and high ratios.
            if (feedback)
                coeff = std::max(coeff, 1 - .6f / p[comp::ratio]);
            const int curve = (int)p[attacking ? 17 : 18];
            if (curve == 1)
                gain[c] += std::clamp(target - gain[c], -(1 - coeff), 1 - coeff);
            else if (curve == 2)
            {
                const float currentDb = juce::Decibels::gainToDecibels(gain[c], -90.f);
                const float targetDb = juce::Decibels::gainToDecibels(target, -90.f);
                gain[c] = dbgain(targetDb + coeff * (currentDb - targetDb));
            }
            else
                gain[c] = target + coeff * (gain[c] - target);
            if (dual)
            {
                // A second envelope builds up on held notes but barely moves
                // for a single pick. Keep the fast path independent of this mix.
                float &memory = state.slow[c];
                const float speed = target < memory ? memoryAttack : slowRelease;
                memory = target + speed * (memory - target);
            }
            else
                state.slow[c] = gain[c];
        }
        float applied[2]{};
        for (int c = 0; c < 2; ++c)
        {
            applied[c] = gain[c];
            if (dual)
                applied[c] += p[comp::memory] * std::min(0.f, state.slow[c] - gain[c]);
            lowestGain = std::min(lowestGain, applied[c]);
        }
        float compensation = 1;
        if (track)
        {
            // A shared estimate avoids changing stereo balance. Track only
            // real reduction, never amplify silence or chase individual picks.
            const float gr = -juce::Decibels::gainToDecibels(.5f * (applied[0] + applied[1]), -90.f);
            const float wanted = std::min(12.f, gr * p[comp::autoDepth]);
            const float coeff = wanted > state.compensationDb ? trackRise : trackFall;
            state.compensationDb = wanted + coeff * (state.compensationDb - wanted);
            compensation = dbgain(std::min(state.compensationDb, wanted));
        }
        else
            state.compensationDb = 0;
        for (int c = 0; c < 2; ++c)
        {
            float x = b.getSample(c, j) * applied[c] * makeupGain;
            if (compressor)
            {
                if (touch && lift[c] > 0)
                    x *= dbgain(lift[c]);
                x *= compensation;
                if (colour)
                {
                    const float shaped = (std::tanh(drive * x + bias) - centre) * scale;
                    x += p[comp::colour] * filters[2].tick(shaped - x, c);
                }
                auto &low = state.toneLow[c];
                low = x + tonePole * (low - x);
                x += tilt * (x - low);
            }
            b.setSample(c, j, p[15] > .5f ? listen[c] : x);
        }
    }
    if (!compressor)
    {
        auto &meter = state.meter;
        meter.level = juce::Decibels::gainToDecibels(state.meterGain, -120.f);
        meter.openDb = openDb;
        const int loud = lastLevel[1] > lastLevel[0] ? 1 : 0;
        meter.closeDb = lastClose[loud];
        meter.phase = open[loud] ? (timing[loud] ? gate::holding : gate::opened)
                                 : (gain[loud] > lastTarget[loud] * 1.03f + .0001f ? gate::closing : gate::closed);
        if (tracking && !open[0] && !open[1] && state.warmup >= ready)
        {
            // Follow quiet sections only. Never lower the user's threshold or
            // chase a playing note. The correction is bounded and is not saved.
            const float wanted = std::clamp(meter.level + p[13] + 6 - p[0], 0.f, 6.f);
            const float seconds = wanted > state.offset ? .45f : 2.f;
            state.offset += (wanted - state.offset) * (1 - std::exp(-(float)b.getNumSamples() / (float)(seconds * sr)));
        }
    }
    const float left = dual ? gain[0] + p[comp::memory] * std::min(0.f, state.slow[0] - gain[0]) : gain[0];
    const float right = dual ? gain[1] + p[comp::memory] * std::min(0.f, state.slow[1] - gain[1]) : gain[1];
    state.current = -juce::Decibels::gainToDecibels(std::min(left, right), -90.f);
    const float peak = -juce::Decibels::gainToDecibels(lowestGain, -90.f);
    if (peak >= state.peak)
    {
        state.peak = peak;
        state.peakHold = (int)(sr * .6);
    }
    else if ((state.peakHold -= b.getNumSamples()) <= 0)
    {
        state.peak = std::max(peak, state.peak - (float)(24 * b.getNumSamples() / sr));
        state.peakHold = 0;
    }
}
} // namespace ugc
