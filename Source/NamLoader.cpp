#include "Processor.h"

using namespace ugc;

juce::String UGCProcessor::loadNAM(int s, const juce::File &file)
{
    if (!juce::isPositiveAndBelow(s, slots) || kind(s) != Kind::nam)
        return "Select a NAM slot first.";
    if (prepared.load() && (sampleRate.load() < 24000 || sampleRate.load() > 192000))
        return "NAM requires a project rate between 24 and 192 kHz.";
    if (!file.hasFileExtension("nam") || file.getSize() <= 0 || file.getSize() > 8 * 1024 * 1024)
        return "Choose a non-empty .nam file up to 8 MiB.";
    auto generation = rigGeneration();
    juce::MemoryBlock data;
    if (!file.loadFileAsData(data))
        return "Could not read this .nam file.";
    std::string error;
    auto model = NamFile::parse(data.getData(), data.getSize(), error);
    if (!model)
        return juce::String(error);
    {
        juce::ScopedLock lock(metadata);
        if (kind(s) != Kind::nam || generation != rigGeneration())
            return "The rig changed. Select the NAM pedal again.";
        size_t total = data.getSize();
        for (int i = 0; i < slots; ++i)
            if (i != s)
                for (const auto &asset : assets[i])
                    total += asset.bytes.getSize();
        if (total > 64 * 1024 * 1024)
            return "The combined IR and NAM limit is 64 MiB per rig.";
        assets[s][0] = {std::move(data), file.getFileName(), std::move(model)};
        ++revision[s];
        modelStatus[s].clear();
    }
    notify();
    updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
    return {};
}

void UGCProcessor::clearNAM(int s)
{
    {
        juce::ScopedLock lock(metadata);
        if (!juce::isPositiveAndBelow(s, slots) || kind(s) != Kind::nam)
            return;
        assets[s][0] = {};
        ++revision[s];
        modelStatus[s].clear();
    }
    notify();
    updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
}

juce::String UGCProcessor::namDetails(int s) const
{
    juce::ScopedLock lock(metadata);
    if (!assets[s][0].model)
        return "No model  /  Pass-through";
    return modelStatus[s].isEmpty() ? juce::String("Preparing model ...") : modelStatus[s];
}

// Called only by prepareToPlay (before starting the worker) and the asset worker.
void UGCProcessor::buildNAM(int s)
{
    auto &rt = runtimes[s];
    int rev;
    std::shared_ptr<const NamFile> data;
    {
        juce::ScopedLock lock(metadata);
        if (kind(s) != Kind::nam)
            return;
        rev = revision[s];
        data = assets[s][0].model;
    }
    const auto signature = "nam/" + juce::String(rev);
    const bool replacement = signatures[s] != signature;
    if (signatures[s] == signature + "/failed" || (!replacement && (!data || rt.spare.load())))
        return;
    const double rate = sampleRate.load();
    auto create = [&] {
        auto bank = std::make_unique<IRBank>();
        bank->kind = Kind::nam;
        bank->sampleRate = rate;
        bank->modelRevision = rev;
        if (data)
            bank->model = std::make_unique<NamModel>(*data, rate);
        return bank;
    };

    try
    {
        std::array<std::unique_ptr<IRBank>, 2> ready;
        if (replacement)
            for (auto &bank : ready)
                bank = create();
        auto spare = data ? create() : nullptr;
        // Hold replaced objects until after releasing the metadata lock.
        juce::ScopedLock lock(metadata);
        if (kind(s) != Kind::nam || revision[s] != rev)
            return;
        spare.reset(rt.spare.exchange(spare.release()));
        if (!replacement)
            return;
        for (int lane = 0; lane < 2; ++lane)
            ready[lane].reset(rt.pending[lane].exchange(ready[lane].release()));
        signatures[s] = signature;
        if (data)
            modelStatus[s] = juce::String(data->architecture) + "  /  " +
                             juce::String(data->rate / 1000., data->rate % 1000 ? 1 : 0) + " kHz" +
                             (data->assumedRate ? " (assumed)" : "") +
                             (data->rate != (int)rate ? "  /  SRC" : "");
    }
    catch (const std::exception &)
    {
        juce::ScopedLock lock(metadata);
        if (revision[s] == rev)
        {
            modelStatus[s] = "Model failed to initialise";
            signatures[s] = signature + "/failed";
        }
    }
}
