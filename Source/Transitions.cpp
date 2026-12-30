#include "Processor.h"
#include "PedalDrive.h"
using namespace ugc;

float UGCProcessor::Runtime::readParameters(Kind kind, float *destination) const
{
    const auto revision = hasSplitLevels(kind) ? levelEditRevision.load() : 0u;
    const auto &source = params[(int)kind];
    for (size_t i = 0; i < source.size(); ++i)
        destination[i] = source[i]->load();
    const float mix = common[2]->load();
    if (hasSplitLevels(kind) && ((revision & 1u) || revision != levelEditRevision.load()))
    {
        // Render the previously audible pair until all three host-facing edits are published.
        static_assert(std::atomic<delay::Levels>::is_always_lock_free);
        const auto held = heldLevels.load();
        destination[levelIndex(kind)] = 1;
        destination[levelIndex(kind) + 1] = held.dry;
        return held.wet;
    }
    return mix;
}

bool UGCProcessor::retireIR(IRBank *bank)
{
    if (!bank)
        return true;
    int a, b, c, d;
    garbageFifo.prepareToWrite(1, a, b, c, d);
    if (!b)
        return false;
    garbage[a] = bank;
    garbageFifo.finishedWrite(1);
    return true;
}

void UGCProcessor::serviceIRs()
{
    for (int s = 0; s < slots; ++s)
        for (int lane = 0; lane < 2; ++lane)
        {
            auto &rt = runtimes[s];
            auto *bank = rt.active[lane];
            const bool oldUsed =
                lane == rt.lane && (appliedGraph.mask & (1u << s)) && usesAsset(appliedGraph.kinds[s]);
            const bool newUsed = graphFade.active && lane != rt.lane && (graphFade.forkMask & (1u << s)) &&
                                 (graphFade.target.mask & (1u << s)) && usesAsset(graphFade.target.kinds[s]);
            const bool audible = (oldUsed || newUsed) && rt.rendered[lane] &&
                                 rt.common[2]->load() > .00001f &&
                                 (rt.common[3]->load() > .5f || (bank && bank->kind == Kind::ir && rt.params[(int)Kind::ir][19]->load() > .5f));
            if (bank && !audible)
                bank->fadeRemaining = 0;
            if (bank && bank->fadeRemaining == 0 && bank->previous && retireIR(bank->previous))
                bank->previous = nullptr;
            if (bank && (bank->fadeRemaining > 0 || bank->previous))
                continue;
            if (garbageFifo.getFreeSpace() < 1)
                continue;
            if (bank && bank->kind == Kind::nam && !oldUsed && !newUsed && kind(s) != Kind::nam)
            {
                retireIR(bank);
                rt.active[lane] = bank = nullptr;
                if (lane == rt.lane)
                    rt.modelLatency = 0;
                continue;
            }
            if (auto *next = rt.pending[lane].exchange(nullptr))
            {
                if (audible && (!bank || bank->kind == next->kind))
                {
                    next->previous = bank;
                    next->fadeLength = next->fadeRemaining = std::max(1, (int)(sampleRate.load() * .02));
                }
                else
                    retireIR(bank);
                rt.active[lane] = next;
                if (lane == rt.lane && rt.modelLatency.exchange(next->latency()) != next->latency())
                    renderedLatency = graphLatency(appliedGraph, appliedQuality.load());
                if (oldUsed && next->kind == Kind::ir)
                    ++irKernelUpdates[s];
            }
        }
}

void UGCProcessor::beginGraphFade(const Graph &target, uint16_t structuralMask)
{
    auto &f = graphFade;
    f.target = target;
    f.beforeCount = f.afterCount = f.prefix = f.suffix = 0;
    f.forkMask = 0;
    for (int s : appliedGraph.ordering)
        if (appliedGraph.mask & (1u << s))
            f.before[f.beforeCount++] = s;
    for (int s : target.ordering)
        if (target.mask & (1u << s))
            f.after[f.afterCount++] = s;
    auto same = [&](int a, int b)
    { return a == b && appliedGraph.kinds[a] == target.kinds[b] && !(structuralMask & (1u << a)); };
    while (f.prefix < std::min(f.beforeCount, f.afterCount) && same(f.before[f.prefix], f.after[f.prefix]))
        ++f.prefix;
    while (f.suffix < std::min(f.beforeCount, f.afterCount) - f.prefix &&
           same(f.before[f.beforeCount - 1 - f.suffix], f.after[f.afterCount - 1 - f.suffix]))
        ++f.suffix;
    for (int i = f.prefix; i < f.beforeCount - f.suffix; ++i)
        f.forkMask |= (uint16_t)(1u << f.before[i]);
    for (int i = f.prefix; i < f.afterCount - f.suffix; ++i)
        f.forkMask |= (uint16_t)(1u << f.after[i]);
    if (!f.forkMask)
    {
        applyGraph(target, appliedQuality.load());
        return;
    }
    for (int s = 0; s < slots; ++s)
        if (f.forkMask & (1u << s))
        {
            auto &rt = runtimes[s];
            int lane = 1 - rt.lane;
            rt.dsp[lane].reset();
            rt.rendered[lane] = false;
            auto &snapshot = rt.lastValues[lane];
            float mix = rt.readParameters(target.kinds[s], snapshot.data());
            rt.lastMix[lane] = mix;
            if (target.kinds[s] == Kind::drive)
                for (const auto &track : pedalDrive::profile(snapshot[pedalDrive::profileIndex]).tracks)
                    if (track.target == pedalDrive::mix)
                        mix = track.applied(mix, snapshot[pedalDrive::driveIndex]);
            const auto levels = mixLevels(target.kinds[s], snapshot.data(), mix);
            rt.dsp[lane].primeCommon(target.kinds[s], rt.common[0]->load(), rt.common[1]->load(),
                                     levels.wet, levels.dry, rt.common[3]->load() > .5f, rt.common[4]->load() > .5f);
            if (auto *bank = rt.active[lane])
            {
                bank->reset();
                bank->fadeRemaining = 0;
            }
        }
    f.mix.setCurrentAndTargetValue(0);
    f.mix.setTargetValue(1);
    f.active = true;
}

void UGCProcessor::renderSlot(int s, Kind kind, int lane, juce::AudioBuffer<float> &buffer, double bpm,
                              bool publish)
{
    if (kind == Kind::empty)
        return;
    auto &rt = runtimes[s];
    auto &dsp = rt.dsp[lane];
    float p[maxParams]{};
    const auto &pointers = rt.params[(int)kind];
    float mix = rt.readParameters(kind, p);
    // Freeze both overlapping engines. Rapid discrete edits are picked up by the next fade.
    if (graphFade.active && (graphFade.forkMask & (1u << s)))
    {
        std::copy_n(rt.lastValues[lane].begin(), pointers.size(), p);
        if (hasSplitLevels(kind))
            mix = rt.lastMix[lane];
    }
    else
    {
        if (graphFade.active && rt.rendered[lane])
            for (size_t z = 0; z < pointers.size(); ++z)
                if (structuralParameter(kind, z))
                    p[z] = rt.lastValues[lane][z];
        rt.lastMix[lane] = mix;
        std::copy_n(p, pointers.size(), rt.lastValues[lane].begin());
    }
    const int n = buffer.getNumSamples();
    int a = 0, b = 0, c = 0, d = 0;
    const bool analyse = publish && analysedSlot.load() == s;
    if (analyse)
    {
        spectrumFifo.prepareToWrite(n, a, b, c, d);
        for (int i = 0; i < b; ++i)
            inputSpectrumData[a + i] = .5f * (buffer.getSample(0, i) + buffer.getSample(1, i));
        for (int i = 0; i < d; ++i)
            inputSpectrumData[c + i] = .5f * (buffer.getSample(0, b + i) + buffer.getSample(1, b + i));
    }
    const bool dynamics = kind == Kind::compressor || kind == Kind::gate;
    const float input = dynamics && publish ? buffer.getMagnitude(0, n) : 0.f;
    const bool chainDetector = dynamics && p[10] > .5f;
    if (chainDetector)
    {
        alignedDetector.setSize(2, n, false, false, true);
        for (int ch = 0; ch < 2; ++ch)
            for (int j = 0; j < n; ++j)
                alignedDetector.setSample(
                    ch, j, detectorHistory[ch][(detectorWrite - n + j - pathLatency + detectorHistorySize) % detectorHistorySize]);
    }
    // Reset() on a neural net may allocate and prewarm. Swap in a prepared
    // reserve on resume instead, then let the asset worker refill it.
    auto *&active = rt.active[lane];
    if (kind == Kind::nam && active && active->stale && garbageFifo.getFreeSpace() > 0)
        if (auto *fresh = rt.spare.exchange(nullptr))
        {
            if (fresh->modelRevision == active->modelRevision)
                std::swap(active, fresh);
            retireIR(fresh);
        }
    dsp.setSmoothing(smoothingParam->load());
    dsp.process(buffer, chainDetector ? alignedDetector : buffer, kind, p, rt.common[0]->load(),
                rt.common[1]->load(), mix, rt.common[3]->load() > .5f,
                rt.common[4]->load() > .5f, bpm, rt.active[lane]);
    if (SlotDSP::nonlinear(kind))
        pathLatency += dsp.latency();
    else if (kind == Kind::nam && active)
        pathLatency += active->latency();
    rt.rendered[lane] = true;
    if (publish && kind == Kind::ir && rt.active[lane])
    {
        for (int w = 0; w < 2; ++w)
            irEffective[s][w] = rt.active[lane]->effectiveMs[w];
        irEfficient[s] = rt.active[lane]->efficient;
    }
    if (!publish)
        return;
    float rms = .5f * (buffer.getRMSLevel(0, 0, n) + buffer.getRMSLevel(1, 0, n));
    float decay = (float)std::exp(-n / (sampleRate.load() * .3));
    if (kind == Kind::gate)
        gateMeters[s].publish(dsp.gateReading());
    moduleReduction[s] = dynamics ? dsp.gainReduction() : 0;
    if (dynamics)
    {
        reductionPeak[s] = dsp.reductionPeak();
        dynamicsInput[s] = std::max(input, dynamicsInput[s].load() * decay);
        dynamicsOutput[s] = std::max(buffer.getMagnitude(0, n), dynamicsOutput[s].load() * decay);
    }
    moduleRms[s] = moduleRms[s].load() * decay + rms * (1 - decay);
    modulePeak[s] = std::max(buffer.getMagnitude(0, n), modulePeak[s].load() * decay);
    if (analyse)
    {
        for (int i = 0; i < b; ++i)
            spectrumData[a + i] = .5f * (buffer.getSample(0, i) + buffer.getSample(1, i));
        for (int i = 0; i < d; ++i)
            spectrumData[c + i] = .5f * (buffer.getSample(0, b + i) + buffer.getSample(1, b + i));
        spectrumFifo.finishedWrite(b + d);
    }
}

void UGCProcessor::renderGraph(int n, double bpm)
{
    auto &f = graphFade;
    pathLatency = 0;
    if (!f.active)
    {
        for (int s : appliedGraph.ordering)
            if (appliedGraph.mask & (1u << s))
                renderSlot(s, appliedGraph.kinds[s], runtimes[s].lane, scratch, bpm);
        return;
    }
    for (int i = 0; i < f.prefix; ++i)
    {
        int s = f.before[i];
        renderSlot(s, appliedGraph.kinds[s], runtimes[s].lane, scratch, bpm);
    }
    const int prefixLatency = pathLatency;
    alternate.setSize(2, n, false, false, true);
    for (int c = 0; c < 2; ++c)
        alternate.copyFrom(c, 0, scratch, c, 0, n);
    for (int i = f.prefix; i < f.beforeCount - f.suffix; ++i)
    {
        int s = f.before[i];
        renderSlot(s, appliedGraph.kinds[s], runtimes[s].lane, scratch, bpm, false);
    }
    pathLatency = prefixLatency;
    for (int i = f.prefix; i < f.afterCount - f.suffix; ++i)
    {
        int s = f.after[i];
        renderSlot(s, f.target.kinds[s], 1 - runtimes[s].lane, alternate, bpm);
    }
    for (int j = 0; j < n; ++j)
    {
        float blend = f.mix.getNextValue();
        for (int c = 0; c < 2; ++c)
            scratch.setSample(c, j,
                              scratch.getSample(c, j) * (1 - blend) + alternate.getSample(c, j) * blend);
    }
    for (int i = f.beforeCount - f.suffix; i < f.beforeCount; ++i)
    {
        int s = f.before[i];
        renderSlot(s, appliedGraph.kinds[s], runtimes[s].lane, scratch, bpm);
    }
    if (!f.mix.isSmoothing())
    {
        for (int s = 0; s < slots; ++s)
            if (f.forkMask & (1u << s))
                runtimes[s].lane = 1 - runtimes[s].lane;
        applyGraph(f.target, appliedQuality.load());
        f.active = false;
    }
}
