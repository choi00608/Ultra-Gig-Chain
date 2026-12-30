#include "Dsp.h"
namespace ugc
{
void IRBank::renderKernel(juce::AudioBuffer<float> &buffer, const float *p)
{
    if (kind == Kind::nam)
    {
        if (model && !stale)
        {
            played = true;
            // Keep a dry copy so a numerical failure never reaches later slots.
            const int frames = buffer.getNumSamples();
            for (int c = 0; c < 2; ++c)
                work.copyFrom(c, 0, buffer, c, 0, frames);
            if (!model->process(buffer.getWritePointer(0), buffer.getWritePointer(1), frames))
            {
                stale = true;
                for (int c = 0; c < 2; ++c)
                    buffer.copyFrom(c, 0, work, c, 0, frames);
            }
        }
        return;
    }
    if (!hasA && !hasB)
        return;
    const int n = buffer.getNumSamples();
    for (int c = 0; c < 2; ++c)
        work.copyFrom(c, 0, buffer, c, 0, n);
    auto ab = juce::dsp::AudioBlock<float>(buffer);
    auto wb = juce::dsp::AudioBlock<float>(work).getSubBlock(0, (size_t)n);
    juce::dsp::ProcessContextReplacing<float> ca(ab), cb(wb);
    if (hasA)
        a.process(ca);
    else
        buffer.clear();
    if (hasB)
        b.process(cb);
    else
        work.clear();
    const bool solo = p[17] > .5f || p[18] > .5f;
    const float ga = p[15] > .5f || (solo && p[17] < .5f) ? 0 : hasB ? 1 - p[0] : 1;
    const float gb = p[16] > .5f || (solo && p[18] < .5f) ? 0 : hasA ? p[0] : 1;
    for (int w = 0; w < 2; ++w)
    {
        const float target = juce::Decibels::decibelsToGain(p[1 + w]) * (p[3 + w] > .5f ? -1.f : 1.f);
        if (!levelsReady)
        {
            levels[w].reset(sampleRate, .02);
            levels[w].setCurrentAndTargetValue(target);
        }
        else
            levels[w].setTargetValue(target);
    }
    levelsReady = true;
    const float panA[] = {1 - std::max(0.f, p[13]), 1 + std::min(0.f, p[13])};
    const float panB[] = {1 - std::max(0.f, p[14]), 1 + std::min(0.f, p[14])};
    for (int j = 0; j < n; ++j)
    {
        const float aLevel = ga * levels[0].getNextValue(), bLevel = gb * levels[1].getNextValue();
        for (int c = 0; c < 2; ++c)
            buffer.setSample(c, j,
                             buffer.getSample(c, j) * (aLevel * panA[c]) +
                                 work.getSample(c, j) * (bLevel * panB[c]));
    }
}
void IRBank::render(juce::AudioBuffer<float> &buffer, const float *p)
{
    const int n = buffer.getNumSamples();
    if (fadeRemaining <= 0)
    {
        renderKernel(buffer, p);
        return;
    }
    previousOutput.setSize(2, n, false, false, true);
    for (int c = 0; c < 2; ++c)
        previousOutput.copyFrom(c, 0, buffer, c, 0, n);
    if (previous)
        previous->renderKernel(previousOutput, p);
    renderKernel(buffer, p);
    for (int j = 0; j < n; ++j)
    {
        const float blend = 1.f - (float)fadeRemaining / fadeLength;
        for (int c = 0; c < 2; ++c)
            buffer.setSample(c, j,
                             previousOutput.getSample(c, j) * (1 - blend) + buffer.getSample(c, j) * blend);
        fadeRemaining = std::max(0, fadeRemaining - 1);
    }
}
} // namespace ugc
