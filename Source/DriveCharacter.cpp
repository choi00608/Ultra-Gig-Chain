#include "Dsp.h"
#if JUCE_MAC
#include <Accelerate/Accelerate.h>
#endif
namespace ugc
{
void DriveCharacter::reset()
{
    for (auto *filter : {&focus, &correction, &harmonicHP, &harmonicLP})
        filter->reset();
    for (int c = 0; c < 2; ++c)
        fast[c] = slow[c] = edgeMemory[c] = 0;
}
void DriveCharacter::configure(const float *p, double rate)
{
    using namespace character;
    if (configuredRate == rate && std::equal(values.begin(), values.end(), p))
        return;
    configuredRate = rate;
    std::copy_n(p, count, values.begin());
    const bool wasActive = active;
    active =
        p[amount] > 0 || p[focusGain] != 0 || p[edge] > 0 || p[touch] != 0 || p[sag] > 0 || p[clipBlend] != 1;
    headroomGain = juce::Decibels::decibelsToGain(p[character::headroom]);
    if (!active)
    {
        if (wasActive)
            reset();
        return;
    }
    focus.set(0, p[focusFreq], p[focusQ], p[focusGain], rate);
    correction.set(0, p[focusFreq], p[focusQ], -p[focusGain] * p[recover], rate);
    harmonicHP.set(3, p[hp], .707, 0, rate);
    harmonicLP.set(4, p[lp], .707, 0, rate);
    auto coefficient = [rate](double ms) { return (float)std::exp(-1.0 / (rate * ms * .001)); };
    fastAttack = coefficient(1);
    fastRelease = coefficient(20);
    slowAttack = coefficient(p[attack]);
    slowRelease = coefficient(p[release]);
    referenceGain = juce::Decibels::decibelsToGain(p[reference]);
    excitation = juce::Decibels::decibelsToGain(p[drive]);
    maximumStep = (float)(1.0 / (rate * p[edgeTime] * .001));
}
float DriveCharacter::before(float input, int c)
{
    using namespace character;
    if (!active)
        return input;
    if (values[touch] == 0 && values[sag] == 0)
        return focus.tick(input, c);
    float level = std::abs(input);
    fast[c] = level + (level > fast[c] ? fastAttack : fastRelease) * (fast[c] - level);
    slow[c] = level + (level > slow[c] ? slowAttack : slowRelease) * (slow[c] - level);
    float pick = std::max(0.f, fast[c] - slow[c]) / (fast[c] + referenceGain);
    float compression = slow[c] / (slow[c] + referenceGain);
    float gain = juce::Decibels::decibelsToGain(values[touch] * pick - values[sag] * compression);
    return focus.tick(input, c) * gain;
}
void DriveCharacter::beforeBlock(juce::dsp::AudioBlock<float> &block)
{
    using namespace character;
    if (!active)
        return;
    if (values[touch] == 0 && values[sag] == 0)
    {
        for (int c = 0; c < 2; ++c)
            for (size_t j = 0; j < block.getNumSamples(); ++j)
                block.setSample(c, j, focus.tick(block.getSample(c, j), c));
        return;
    }
    const int count = (int)block.getNumSamples();
    for (int c = 0; c < 2; ++c)
    {
#if JUCE_MAC
        if (values[touch] != 0 || values[sag] != 0)
        {
            std::array<float, chunkSize * 8> exponent, base, gains;
            for (int j = 0; j < count; ++j)
            {
                const float input = block.getSample(c, j), level = std::abs(input);
                fast[c] = level + (level > fast[c] ? fastAttack : fastRelease) * (fast[c] - level);
                slow[c] = level + (level > slow[c] ? slowAttack : slowRelease) * (slow[c] - level);
                const float pick = std::max(0.f, fast[c] - slow[c]) / (fast[c] + referenceGain);
                const float compression = slow[c] / (slow[c] + referenceGain);
                exponent[j] = (values[touch] * pick - values[sag] * compression) * .05f;
                base[j] = 10.f;
                block.setSample(c, j, focus.tick(input, c));
            }
            vvpowf(gains.data(), exponent.data(), base.data(), &count);
            for (int j = 0; j < count; ++j)
                block.setSample(c, j, block.getSample(c, j) * gains[j]);
            continue;
        }
#endif
        for (int j = 0; j < count; ++j)
            block.setSample(c, j, before(block.getSample(c, j), c));
    }
}
float DriveCharacter::after(float shaped, float input, int c)
{
    using namespace character;
    if (!active)
        return shaped;
    return blend(shaped, input, std::tanh(input * excitation), c);
}
void DriveCharacter::afterBlock(juce::dsp::AudioBlock<float> &block, const juce::AudioBuffer<float> &input)
{
    if (!active)
        return;
    const int count = (int)block.getNumSamples();
    for (int c = 0; c < 2; ++c)
    {
#if JUCE_MAC
        std::array<float, chunkSize * 8> excited;
        for (int j = 0; j < count; ++j)
            excited[j] = input.getSample(c, j) * excitation;
        vvtanhf(excited.data(), excited.data(), &count);
        for (int j = 0; j < count; ++j)
            block.setSample(c, j, blend(block.getSample(c, j), input.getSample(c, j), excited[j], c));
#else
        for (int j = 0; j < count; ++j)
            block.setSample(c, j, after(block.getSample(c, j), input.getSample(c, j), c));
#endif
    }
}
float DriveCharacter::blend(float shaped, float input, float z, int c)
{
    using namespace character;
    float z2 = z * z, z3 = z2 * z;
    // Even/odd polynomial families; higher-order content is continuous, not quantisation/noise.
    // Real guitar/chords also generate intermodulation: these are not isolated harmonic faders.
    float evenBody = z2 + values[grain] * (4 * z2 * z2 - z2);
    float oddBite = -(z3 + values[grain] * (4 * z3 * z2 - z3));
    float added = .5f * (values[even] * evenBody + values[odd] * oddBite);
    added = harmonicLP.tick(harmonicHP.tick(added, c), c);
    float result = input + values[clipBlend] * (shaped - input) + values[amount] * added;
    float limited = edgeMemory[c] + std::clamp(result - edgeMemory[c], -maximumStep, maximumStep);
    edgeMemory[c] = values[edge] > 0 ? limited : result;
    result += values[edge] * (limited - result);
    return correction.tick(result, c);
}
} // namespace ugc
