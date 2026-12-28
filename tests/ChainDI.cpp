#include "../Source/Processor.h"
#include <iostream>

namespace
{
using namespace ugc;
constexpr int rate = 48000, block = 64;
void require(bool ok, const juce::String &reason)
{
    if (!ok)
    {
        std::cerr << "Chain DI: " << reason << std::endl;
        std::exit(1);
    }
}

// Render each stage only once and tap its output before the next nonlinearity.
// No matching, gain riding, resampling or normalisation between stages.
struct Stage
{
    Kind kind;
    std::vector<float> params;
    float input, output, mix;
    Stage(UGCProcessor &p, int slot, int preset, const juce::String &key)
        : kind(p.kind(slot))
    {
        p.factoryModule(slot, preset);
        for (const auto &spec : specs(kind))
            params.push_back(p.state.getRawParameterValue(id(slot, kind, spec.key))->load());
        auto common = [&](const char *name)
        {
            return p.state.getRawParameterValue(commonId(slot, name))->load();
        };
        input = common("input");
        output = common("output");
        mix = common("mix");
        require(common("enabled") == 1 && common("polarity") == 0, "disabled or inverted " + key);
        std::cout << key << " " << preset << " input " << input << " mix " << mix << " output " << output << '\n';
    }

    std::vector<float> run(const std::vector<float> &source, const juce::File &file) const
    {
        auto dsp = std::make_unique<SlotDSP>();
        dsp->prepare(rate, 1);
        dsp->primeCommon(kind, input, output, mix, 1 - mix, true, false);
        juce::AudioBuffer<float> audio(2, block);
        std::vector<float> result(source.size());
        for (int pos = 0; pos < (int)source.size(); pos += block)
        {
            const int n = std::min(block, (int)source.size() - pos);
            if (n < block)
                audio.setSize(2, n);
            for (int c : {0, 1})
                audio.copyFrom(c, 0, source.data() + pos, n);
            dsp->process(audio, audio, kind, params.data(), input, output, mix, true, false, 96, nullptr);
            require(std::equal(audio.getReadPointer(0), audio.getReadPointer(0) + n, audio.getReadPointer(1)),
                    "expected centred mono chain");
            std::copy_n(audio.getReadPointer(0), n, result.data() + pos);
        }
        require(std::all_of(result.begin(), result.end(), [](float v) { return std::isfinite(v); }), "nonfinite render");
        require(file.replaceWithData(result.data(), result.size() * sizeof(float)), file.getFullPathName());
        return result;
    }
};
// Cross-check the stage taps against a saved and reopened production graph.
// Exclude the initial smoothers and compare after the normal -6 dB master.
void checkGraph(int drive, int rig, const juce::AudioBuffer<float> &input,
                const std::vector<float> &expected, const juce::File &rigFile)
{
    auto p = std::make_unique<UGCProcessor>();
    for (int slot : {0, 1, 5, 6, 7})
        p->remove(slot);
    p->factoryModule(2, drive);
    p->factoryModule(3, rig ? 12 : 10);
    p->factoryModule(4, rig ? 7 : 3);
    p->factoryModule(p->add(Kind::preamp), rig ? 4 : 3);
    require(p->savePreset(rigFile), "write test rig");
    p = std::make_unique<UGCProcessor>();
    require(p->loadPreset(rigFile), "restore test rig");
    p->setPlayConfigDetails(2, 2, rate, block);
    p->prepareToPlay(rate, block);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio(2, block);
    float maxError = 0;
    const auto gain = juce::Decibels::decibelsToGain(-6.f);
    const int end = std::min(54 * rate, input.getNumSamples());
    require(end >= 53 * rate, "need a full low riff");
    for (int pos = 0; pos + block <= end; pos += block)
    {
        for (int c : {0, 1})
            audio.copyFrom(c, 0, input, c, pos, block);
        p->processBlock(audio, midi);
        if (pos >= 2 * rate)
            for (int j = 0; j < block; ++j)
                for (int c : {0, 1})
                {
                    float error = std::abs(audio.getSample(c, j) - gain * expected[pos + j]);
                    require(std::isfinite(error), "nonfinite graph output");
                    maxError = std::max(maxError, error);
                }
    }
    std::cout << "Restored graph " << drive << "/" << rig << " error " << maxError
              << " latency " << p->getLatencySamples() << std::endl;
    require(maxError < .0001f, "graph differs from stage taps");
    p->releaseResources();
}
} // namespace

void chainDI(const juce::File &root, int argc, char **argv)
{
    using namespace ugc;
    require(argc == 5 || argc == 6, "--chain-di <output-folder> <3|9|10|11> [seconds, 0=all]");
    const auto output = root.getChildFile(argv[3]);
    const int drive = juce::String(argv[4]).getIntValue();
    const int seconds = argc > 5 ? juce::String(argv[5]).getIntValue() : 0;
    require(drive == 3 || drive == 9 || drive == 10 || drive == 11, "invalid drive");
    require((seconds == 0 || seconds >= 53) && seconds < INT_MAX / rate, "invalid duration");
    require(output.createDirectory().wasOk() || output.isDirectory(), "output folder");
    juce::ScopedNoDenormals guard;
    auto p = std::make_unique<UGCProcessor>();
    const int pre = p->add(Kind::preamp);
    const Stage pedal(*p, 2, drive, "drive");
    const Stage amps[]{{*p, 3, 10, "clean"}, {*p, 3, 12, "crunch"}};
    const Stage cabs[]{{*p, 4, 3, "jensen"}, {*p, 4, 7, "marshall"}};
    const Stage pres[]{{*p, pre, 3, "neve"}, {*p, pre, 4, "api"}};
    auto files = root.getChildFile("Test Audio/DI").findChildFiles(juce::File::findFiles, false, "*.wav");
    require(!files.isEmpty(), "missing DI");
    files.sort();
    juce::WavAudioFormat wav;
    for (const auto &file : files)
    {
        auto stream = file.createInputStream();
        require(stream != nullptr, "open DI");
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(stream.release(), true));
        require(reader && reader->sampleRate == rate && reader->numChannels == 2 &&
                reader->lengthInSamples > 0 && reader->lengthInSamples < INT_MAX, "48 kHz dual-mono DI");
        const int n = seconds ? std::min(seconds * rate, (int)reader->lengthInSamples) : (int)reader->lengthInSamples;
        juce::AudioBuffer<float> input(2, n);
        require(reader->read(&input, 0, n, 0, true, true) &&
                std::equal(input.getReadPointer(0), input.getReadPointer(0) + n, input.getReadPointer(1)), "dual mono");
        auto path = [&](juce::String key)
        {
            const auto prefix = file.getFileNameWithoutExtension() + "-" + juce::String(drive);
            return output.getChildFile(prefix + "-" + key + ".f32");
        };
        const auto signal = pedal.run({input.getReadPointer(0), input.getReadPointer(0) + n}, path("drive"));
        for (int i : {0, 1})
        {
            juce::String key(i ? "crunch" : "clean");
            auto amplified = amps[i].run(signal, path(key + "-amp"));
            auto pickedUp = cabs[i].run(amplified, path(key + "-cab"));
            auto full = pres[i].run(pickedUp, path(key + "-full"));
            if (file == files[0])
                checkGraph(drive, i, input, full,
                           output.getChildFile(juce::String(drive) + "-" + key + ".ugc"));
        }
        std::cout << file.getFileName() << " " << n << std::endl;
    }
}
