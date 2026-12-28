#include "../Source/Processor.h"
#include <iostream>
#include <numeric>
namespace
{
using namespace ugc;
void require(bool ok, const char *text)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << text << '\n';
        std::exit(1);
    }
}
std::vector<float> values(UGCProcessor &p, int slot)
{
    std::vector<float> result;
    for (const auto &s : specs(Kind::preamp))
    {
        const float v = p.state.getRawParameterValue(id(slot, Kind::preamp, s.key))->load();
        require(std::isfinite(v) && v >= s.lo && v <= s.hi, "preamp preset in parameter range");
        result.push_back(v);
    }
    return result;
}
void set(std::vector<float> &p, const char *key, float value)
{
    for (size_t i = 0; i < specs(Kind::preamp).size(); ++i)
        if (specs(Kind::preamp)[i].key == key)
        {
            p[i] = value;
            return;
        }
    require(false, "known preamp key");
}
struct Measurement
{
    double fundamental = 0, h2 = 0, h3 = 0, thd = 0, rms = 0;
};
Measurement measure(std::vector<float> p, float amplitude, float frequency = 750, int quality = 1)
{
    SlotDSP dsp;
    dsp.prepare(48000, quality);
    juce::AudioBuffer<float> b(2, 256), dry(2, 256);
    std::vector<float> data(16384, 0);
    double energy = 0;
    for (int block = 0; block < 128; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 256; ++j)
                b.setSample(c, j,
                            amplitude * std::sin((block * 256 + j) * juce::MathConstants<double>::twoPi *
                                                 frequency / 48000));
        dry.makeCopyOf(b, true);
        dsp.process(b, dry, Kind::preamp, p.data(), 0, 0, 1, true, false, 120, nullptr);
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 256; ++j)
                require(std::isfinite(b.getSample(c, j)) && std::abs(b.getSample(c, j)) < 10,
                        "preamp output finite and bounded");
        if (block >= 96)
            for (int j = 0; j < 256; ++j)
            {
                float v = b.getSample(0, j);
                data[(block - 96) * 256 + j] = v;
                energy += v * v;
            }
    }
    juce::dsp::FFT fft(13);
    fft.performFrequencyOnlyForwardTransform(data.data());
    const int bin = (int)std::round(frequency * 8192 / 48000);
    Measurement m;
    m.fundamental = data[bin] / 4096.;
    m.h2 = data[bin * 2] / data[bin];
    m.h3 = data[bin * 3] / data[bin];
    double harmonics = 0;
    for (int h = 2; h <= 8 && bin * h < 4096; ++h)
        harmonics += data[bin * h] * data[bin * h];
    m.thd = std::sqrt(harmonics) / data[bin];
    m.rms = std::sqrt(energy / 8192);
    return m;
}
double calibration(const std::vector<float> &p, float output)
{
    SlotDSP dsp;
    dsp.prepare(48000, 2);
    juce::AudioBuffer<float> b(2, 127), dry(2, 127);
    double energy = 0;
    int count = 0;
    for (int block = 0; block < 300; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 127; ++j)
            {
                double t = (block * 127 + j) * juce::MathConstants<double>::twoPi / 48000;
                b.setSample(c, j,
                            .07f *
                                (float)(std::sin(110 * t) + .5 * std::sin(165 * t) + .3 * std::sin(247 * t)));
            }
        dry.makeCopyOf(b, true);
        dsp.process(b, dry, Kind::preamp, p.data(), 0, output, 1, true, false, 120, nullptr);
        if (block > 100)
            for (int j = 0; j < 127; ++j)
            {
                float v = b.getSample(0, j);
                energy += v * v;
                ++count;
            }
    }
    return std::sqrt(energy / count);
}
void benchmark()
{
    UGCProcessor processor;
    int slot = processor.add(Kind::preamp);
    for (int q : {1, 3})
        for (int preset = -1; preset < preampPresets().size(); ++preset)
            for (bool moving : {false, true})
            {
                if (preset < 0)
                    processor.resetModule(slot);
                else
                    processor.factoryModule(slot, preset + 3);
                auto p = values(processor, slot);
                const float drive = p[10];
                const auto initial = p;
                SlotDSP dsp;
                dsp.prepare(48000, q);
                juce::AudioBuffer<float> b(2, 64), dry(2, 64);
                std::vector<double> times;
                for (int block = 0; block < 2400; ++block)
                {
                    for (int c = 0; c < 2; ++c)
                        for (int j = 0; j < 64; ++j)
                            b.setSample(c, j, .08f * std::sin((block * 64 + j) * .041f));
                    dry.makeCopyOf(b, true);
                    if (moving)
                    {
                        const float motion = std::sin(block * .04f);
                        p[10] = drive + 4 * motion;
                        if (preset >= 0)
                        {
                            const int base = characterBase(Kind::preamp);
                            p[base + character::amount] =
                                initial[base + character::amount] * (.75f + .25f * motion);
                            p[base + character::drive] =
                                std::clamp(initial[base + character::drive] + 2 * motion, 0.f, 30.f);
                            p[base + character::even] =
                                initial[base + character::even] * (.75f + .25f * motion);
                            p[base + character::focusFreq] =
                                initial[base + character::focusFreq] * (1 + .4f * motion);
                            p[base + character::headroom] =
                                std::clamp(initial[base + character::headroom] + motion, -12.f, 12.f);
                        }
                    }
                    double start = juce::Time::getMillisecondCounterHiRes();
                    dsp.process(b, dry, Kind::preamp, p.data(), 0, 0, 1, true, false, 120, nullptr);
                    if (block >= 300)
                        times.push_back((juce::Time::getMillisecondCounterHiRes() - start) * 75);
                }
                auto sum = std::accumulate(times.begin(), times.end(), 0.);
                std::sort(times.begin(), times.end());
                std::cout << (1 << q) << "x / "
                          << (preset < 0 ? juce::String("Legacy neutral") : preampPresets()[preset]) << " / "
                          << (moving ? "automated" : "steady") << ": mean " << sum / times.size() << "%, p99 "
                          << times[times.size() * 99 / 100] << "%, max " << times.back() << "% deadline\n";
            }
}
} // namespace
void preampChecks(const juce::File &root, const juce::String &mode)
{
    using namespace ugc;
    if (mode == "--preamp-benchmark")
    {
        benchmark();
        return;
    }
    UGCProcessor p;
    int slot = p.add(Kind::preamp);
    require(specs(Kind::preamp).size() == 102, "preamp 82 original + 20 append-only character parameters");
    require(preampPresets().size() == 4, "four equipment preamp presets");
    std::array<std::vector<float>, 4> presets;
    std::array<Measurement, 4> nominal{};
    juce::String csv = "preset,input_peak_dbfs,drive_offset_db,fundamental,h2_ratio,h3_ratio,thd_2_8_ratio\n";
    for (int voice = 0; voice < 4; ++voice)
    {
        p.factoryModule(slot, voice + 3);
        auto params = values(p, slot);
        presets[voice] = params;
        float output = p.state.getRawParameterValue(commonId(slot, "output"))->load();
        double rms = calibration(params, output);
        std::cout << preampPresets()[voice] << " RMS " << rms << " trim " << output << " correction "
                  << 20 * std::log10(.06 / rms) << " dB\n";
        require(mode == "--preamp-calibrate" || std::abs(rms - .06) < .0002,
                "preamp fixed reference level calibrated");
        if (mode == "--preamp-calibrate")
            continue;
        for (float offset : {0.f, 12.f})
            for (float db : {-30.f, -18.f, -6.f})
            {
                auto excited = params;
                excited[10] += offset;
                auto m = measure(excited, juce::Decibels::decibelsToGain(db));
                if (offset == 0 && db == -18)
                    nominal[voice] = m;
                csv += juce::String(voice) + "," + juce::String(db) + "," + juce::String(offset) + "," +
                       juce::String(m.fundamental, 9) + "," + juce::String(m.h2, 9) + "," +
                       juce::String(m.h3, 9) + "," + juce::String(m.thd, 9) + "\n";
            }
        auto quiet = measure(params, .0316228f), loud = measure(params, .501187f);
        double slope = 20 * std::log10(loud.fundamental / quiet.fundamental);
        std::cout << "  H2 " << nominal[voice].h2 << ", H3 " << nominal[voice].h3 << ", THD "
                  << nominal[voice].thd << ", 24 dB input rise -> " << slope << " dB output rise\n";
        require(voice == 3 ? slope > 23.8 : slope < 23,
                "coloured preamps saturate earlier than clean headroom voice");
        auto driven = params;
        driven[10] += 12;
        require(measure(driven, .125893f).thd > nominal[voice].thd * 1.3,
                "preamp gain changes saturation, not just level");
    }
    if (mode == "--preamp-calibrate")
        return;
    require(nominal[3].thd < .001, "clean preamp has low nominal distortion");
    require(nominal[2].h2 > nominal[1].h2 * 2 && nominal[0].h2 > nominal[1].h2,
            "tube and transformer-body voices have more even content than forward voice");
    require(nominal[1].h3 > nominal[3].h3 * 10, "forward voice develops odd harmonics");
    // Remove all tonal EQ, leaving different nonlinearity and excitation. Differences must survive.
    std::array<Measurement, 4> uncoloured{};
    for (int v = 0; v < 4; ++v)
    {
        auto params = presets[v];
        for (auto key : {"bass", "mid", "treble", "pre_bass", "pre_mid", "pre_treble", "post_bass",
                         "post_mid", "post_treble", "focus_gain", "touch", "sag"})
            set(params, key, 0);
        uncoloured[v] = measure(params, .125893f);
    }
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < i; ++j)
            require(std::abs(uncoloured[i].h2 - uncoloured[j].h2) +
                            std::abs(uncoloured[i].h3 - uncoloured[j].h3) >
                        .0001,
                    "preset distinction survives removal of static EQ");
    require(root.getChildFile("build/preamp-harmonics.csv").replaceWithText(csv),
            "write preamp spectral evidence");
    // The extension must be neutral when absent from pre-0.9 state or module files.
    p.factoryModule(slot, 5);
    p.setValue(id(slot, Kind::preamp, "harm_even"), .73f);
    juce::MemoryBlock state;
    p.getStateInformation(state);
    auto tree = juce::ValueTree::readFromData(state.getData(), state.getSize());
    for (int s = 0; s < slots; ++s)
        for (const auto &spec : specs(Kind::preamp))
            if (spec.version == 9)
                tree.removeChild(tree.getChildWithProperty("id", id(s, Kind::preamp, spec.key)), nullptr);
    juce::MemoryBlock old;
    {
        juce::MemoryOutputStream out(old, false);
        tree.writeToStream(out);
    }
    p.setStateInformation(old.getData(), (int)old.getSize());
    require(p.state.getRawParameterValue(id(slot, Kind::preamp, "harm_amount"))->load() == 0 &&
                p.state.getRawParameterValue(id(slot, Kind::preamp, "clip_blend"))->load() == 1 &&
                p.state.getRawParameterValue(id(slot, Kind::preamp, "headroom"))->load() == 0 &&
                std::abs(p.state.getRawParameterValue(id(slot, Kind::preamp, "s0_drive"))->load() - 10.f) <
                    .0001f,
            "legacy rig keeps old preamp settings with neutral new path");
    p.setStateInformation(state.getData(), (int)state.getSize());
    require(std::abs(p.state.getRawParameterValue(id(slot, Kind::preamp, "harm_even"))->load() - .73f) <
                .001f,
            "new preamp rig restores colour");
    auto file = root.getChildFile("build/preamp-roundtrip.ugcp");
    require(p.saveModule(slot, file), "save preamp module");
    p.resetModule(slot);
    require(p.loadModule(slot, file) &&
                std::abs(p.state.getRawParameterValue(id(slot, Kind::preamp, "harm_even"))->load() - .73f) <
                    .001f,
            "new preamp module restores colour");
    juce::MemoryBlock data;
    file.loadFileAsData(data);
    tree = juce::ValueTree::readFromData(data.getData(), data.getSize());
    for (const auto &spec : specs(Kind::preamp))
        if (spec.version == 9)
            tree.removeProperty(spec.key, nullptr);
    data.reset();
    {
        juce::MemoryOutputStream out(data, false);
        tree.writeToStream(out);
    }
    file.replaceWithData(data.getData(), data.getSize());
    require(p.loadModule(slot, file) &&
                p.state.getRawParameterValue(id(slot, Kind::preamp, "harm_amount"))->load() == 0,
            "legacy preamp module restores neutral extension");
    file.deleteFile();
    std::cout << "Preamp equipment voices, harmonics, saturation, level calibration and legacy storage "
                 "checks passed\n";
}
