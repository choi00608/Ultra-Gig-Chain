#include "../Source/Processor.h"
#include <iostream>
#include <numeric>
namespace ugc
{
class LegacyCabinetPickup
{
  public:
    void prepare(double);
    void reset();
    void process(juce::AudioBuffer<float> &, const float *);

  private:
    double sr = 48000;
    juce::AudioBuffer<float> history;
    std::array<std::array<Biquad, 4>, 2> micFilters;
    Biquad speakerBody, speakerNotch;
    int write = 0, valid = 0;
};
} // namespace ugc
#include "fixtures/LegacyCabinetPickup.inc"
namespace
{
using namespace ugc;
void require(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
std::vector<float> defaults()
{
    std::vector<float> p;
    for (const auto &spec : specs(Kind::cabinet))
        p.push_back(spec.def);
    p[cabinet::micEnabled] = 1;
    p[cabinet::micBase + cabinet::position] = 0;
    return p;
}
std::vector<float> spectrum(std::vector<float> p, double rate = 48000)
{
    constexpr int n = 16384;
    CabinetPickup mic;
    mic.prepare(rate);
    juce::AudioBuffer<float> b(2, n);
    b.clear();
    b.setSample(0, 0, 1);
    b.setSample(1, 0, 1);
    mic.process(b, p.data());
    std::vector<float> fft(n * 2, 0);
    std::copy_n(b.getReadPointer(0), n, fft.data());
    juce::dsp::FFT transform(14);
    transform.performFrequencyOnlyForwardTransform(fft.data());
    fft.resize(n / 2 + 1);
    for (auto &v : fft)
    {
        require(std::isfinite(v), "mic spectrum finite");
        v = juce::Decibels::gainToDecibels(v, -160.f);
    }
    return fft;
}
float at(const std::vector<float> &s, float hz, double rate = 48000)
{
    return s[(size_t)std::round(hz * 16384 / rate)];
}
void benchmark()
{
    for (int count : {0, 1})
        for (bool moving : {false, true})
            for (int mode : {0, 1})
            {
                auto p = defaults();
                p[cabinet::micCount] = (float)count;
                p[cabinet::response] = (float)mode;
                SlotDSP dsp;
                dsp.prepare(48000, 1);
                juce::AudioBuffer<float> b(2, 64), dry(2, 64);
                std::vector<double> times;
                for (int block = 0; block < 3200; ++block)
                {
                    for (int c = 0; c < 2; ++c)
                        for (int j = 0; j < 64; ++j)
                            b.setSample(c, j, .07f * std::sin((block * 64 + j) * .041f));
                    dry.makeCopyOf(b, true);
                    if (moving)
                        for (int m = 0; m <= count; ++m)
                        {
                            p[cabinet::micBase + m * cabinet::micStride + cabinet::angle] =
                                (float)((block * 3 + m * 7) % 91);
                            p[cabinet::micBase + m * cabinet::micStride + cabinet::distance] =
                                (float)(1 + (block + m * 13) % 200);
                        }
                    double start = juce::Time::getMillisecondCounterHiRes();
                    dsp.process(b, dry, Kind::cabinet, p.data(), 0, 0, 1, true, false, 120, nullptr);
                    double elapsed = juce::Time::getMillisecondCounterHiRes() - start;
                    if (block > 300)
                        times.push_back(elapsed * 75); // 100 / (64 / 48000 * 1000)
                }
                double sum = std::accumulate(times.begin(), times.end(), 0.);
                std::sort(times.begin(), times.end());
                std::cout << "Cabinet " << count + 1 << " mic / " << (mode ? "Reference" : "Legacy") << " / "
                          << (moving ? "automated" : "steady") << ": mean " << sum / times.size() << "%, p99 "
                          << times[times.size() * 99 / 100] << "%, max " << times.back() << "% deadline\n";
            }
}
} // namespace
void microphoneChecks(const juce::File &root, bool benchmarkOnly)
{
    using namespace ugc;
    using namespace cabinet;
    if (benchmarkOnly)
    {
        benchmark();
        return;
    }
    auto p = defaults();
    require(p.size() == parameterCount && p[response] == 1, "new cabinets default to Reference");
    std::array<std::vector<float>, 4> flat;
    juce::String csv = "model,distance_cm,angle_deg,frequency_hz,gain_db\n";
    for (int model = 0; model < 4; ++model)
    {
        p[micBase + type] = (float)model;
        p[micBase + distance] = 200;
        p[micBase + angle] = 0;
        flat[model] = spectrum(p);
        for (float cm : {5.f, 20.f, 200.f})
            for (float angle : {0.f, 30.f, 60.f, 90.f})
            {
                p[micBase + distance] = cm;
                p[micBase + cabinet::angle] = angle;
                auto s = spectrum(p);
                for (float hz : {40.f, 80.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 3500.f, 5000.f, 8000.f,
                                 10000.f, 15000.f})
                    csv += juce::String(model) + "," + juce::String(cm) + "," + juce::String(angle) + "," +
                           juce::String(hz) + "," + juce::String(at(s, hz), 5) + "\n";
            }
        p[micBase + distance] = 5;
        p[micBase + angle] = 0;
        auto near = spectrum(p);
        const float proximity =
            (at(near, 100) - at(near, 1000)) - (at(flat[model], 100) - at(flat[model], 1000));
        std::cout << cabinetMicNames()[model] << " close/far bass change " << proximity << " dB\n";
        require(proximity > (model == 2 ? 5.f : 1.f), "each reference mic has distance-dependent bass");
        p[micBase + angle] = 60;
        auto angled = spectrum(p);
        const float colour = (at(angled, 8000) - at(angled, 1000)) - (at(near, 8000) - at(near, 1000));
        std::cout << "  60-degree relative 8k colour " << colour << " dB\n";
        require(model == 2 ? std::abs(colour) < .5f : colour < -.5f,
                "ribbon stays spectrally even while other mics colour off axis");
        p[micBase + angle] = 90;
        auto side = spectrum(p);
        require(model == 2 ? at(side, 1000) < -90 : at(side, 1000) - at(near, 1000) < -5,
                "figure-eight side null / cardioid side attenuation");
        p[voicingBase] = 0;
        p[voicingBase + 1] = 0;
        p[micBase + angle] = 0;
        auto noProximity = spectrum(p);
        p[micBase + distance] = 200;
        auto far = spectrum(p);
        require(std::abs((at(noProximity, 100) - at(noProximity, 1000)) - (at(far, 100) - at(far, 1000))) <
                    .02f,
                "proximity amount zero removes bass distance colour");
        p[micBase + angle] = 60;
        auto noColour = spectrum(p);
        require(std::abs((at(noColour, 8000) - at(noColour, 1000)) - (at(far, 8000) - at(far, 1000))) < .01f,
                "off-axis colour zero preserves spectrum but retains polar level");
        p[voicingBase] = p[voicingBase + 1] = 1;
    }
    require(at(flat[0], 5000) - at(flat[0], 1000) > 3, "SM57 presence region");
    require((at(flat[1], 100) - at(flat[1], 1000)) - (at(flat[0], 100) - at(flat[0], 1000)) > 1,
            "MD421 fuller bass than SM57");
    require(std::abs(at(flat[2], 5000) - at(flat[2], 1000)) < 2, "R121 avoids a forced presence peak");
    require(at(flat[3], 10000) - at(flat[3], 1000) > 1, "C414 XLII open upper response");
    require(root.getChildFile("build/microphone-response.csv").replaceWithText(csv),
            "write measured response evidence");
    // A frozen 0.7.1 processor exercises all old types, extremes, two mics and history resets.
    size_t samples = 0;
    for (double rate : {44100., 48000., 96000., 192000.})
    {
        CabinetPickup current;
        LegacyCabinetPickup old;
        current.prepare(rate);
        old.prepare(rate);
        p = defaults();
        p[response] = 0;
        juce::AudioBuffer<float> a(2, 257), b(2, 257);
        for (int block = 0; block < 96; ++block)
        {
            if (block % 12 == 0)
            {
                current.reset();
                old.reset();
            }
            p[speakers] = (float)(block % 2);
            p[micCount] = (float)((block / 2) % 2);
            for (int m = 0; m < 2; ++m)
            {
                int k = micBase + m * micStride;
                p[k + type] = (float)((block + m) % 4);
                p[k + angle] = (float)(block % 91);
                p[k + distance] = block % 3 == 0 ? 1.f : block % 3 == 1 ? 5.f : 200.f;
                p[k + position] = (float)(block % 11) / 10;
                p[k + pan] = m ? .3f : -.4f;
                p[k + polarity] = (float)(block % 2);
            }
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 257; ++i)
                    a.setSample(ch, i, .1f * std::sin((block * 257 + i) * (.07f + ch * .01f)));
            b.makeCopyOf(a, true);
            current.process(a, p.data());
            old.process(b, p.data());
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 257; ++i)
                {
                    require(a.getSample(ch, i) == b.getSample(ch, i),
                            "Legacy mic output matches frozen 0.7.1 exactly");
                    ++samples;
                }
        }
        p[response] = 1;
        p[micCount] = 1;
        p[voicingBase] = p[voicingBase + 2] = 2;
        p[voicingBase + 1] = p[voicingBase + 3] = 2;
        for (int model = 0; model < 4; ++model)
            for (float angle : {0.f, 90.f})
                for (float cm : {1.f, 200.f})
                {
                    p[micBase + type] = p[micBase + micStride + type] = (float)model;
                    p[micBase + cabinet::angle] = p[micBase + micStride + cabinet::angle] = angle;
                    p[micBase + distance] = p[micBase + micStride + distance] = cm;
                    current.reset();
                    a.clear();
                    a.setSample(0, 0, .1f);
                    a.setSample(1, 0, .1f);
                    current.process(a, p.data());
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < 257; ++i)
                            require(std::isfinite(a.getSample(ch, i)) && std::abs(a.getSample(ch, i)) < 10,
                                    "Reference extremes bounded at all rates");
                }
    }
    std::cout << "Legacy microphone differential max 0 across " << samples << " samples\n";
    UGCProcessor processor;
    auto key = id(4, Kind::cabinet, "mic_response");
    require(processor.state.getRawParameterValue(key)->load() == 1, "fresh processor uses Reference");
    processor.setValue(id(4, Kind::cabinet, "mic0_proximity"), 1.6f);
    processor.setValue(id(4, Kind::cabinet, "mic1_offaxis"), .4f);
    juce::MemoryBlock data;
    processor.getStateInformation(data);
    auto tree = juce::ValueTree::readFromData(data.getData(), data.getSize());
    for (int slot = 0; slot < slots; ++slot)
        for (const auto &spec : specs(Kind::cabinet))
            if (spec.version == 8)
                tree.removeChild(tree.getChildWithProperty("id", id(slot, Kind::cabinet, spec.key)), nullptr);
    juce::MemoryBlock legacy;
    {
        juce::MemoryOutputStream out(legacy, false);
        tree.writeToStream(out);
    }
    processor.setStateInformation(legacy.getData(), (int)legacy.getSize());
    require(processor.state.getRawParameterValue(key)->load() == 0,
            "pre-0.8 rig automatically selects Legacy");
    const int added = processor.add(Kind::cabinet);
    require(added >= 0 &&
                processor.state.getRawParameterValue(id(added, Kind::cabinet, "mic_response"))->load() == 1 &&
                processor.state.getRawParameterValue(key)->load() == 0,
            "new cabinet in a migrated rig uses Reference without altering existing Legacy cabinet");
    processor.setStateInformation(data.getData(), (int)data.getSize());
    require(
        processor.state.getRawParameterValue(key)->load() == 1 &&
            std::abs(processor.state.getRawParameterValue(id(4, Kind::cabinet, "mic0_proximity"))->load() -
                     1.6f) < .001f,
        "new rig restores Reference and independent amounts");
    auto file = root.getChildFile("build/mic-legacy.ugcp");
    require(processor.saveModule(4, file), "save mic module");
    processor.setValue(key, 0);
    processor.setValue(id(4, Kind::cabinet, "mic1_offaxis"), 1);
    require(processor.loadModule(4, file) && processor.state.getRawParameterValue(key)->load() == 1 &&
                std::abs(processor.state.getRawParameterValue(id(4, Kind::cabinet, "mic1_offaxis"))->load() -
                         .4f) < .001f,
            "new module preserves Reference and mic B amount");
    juce::MemoryBlock module;
    file.loadFileAsData(module);
    auto oldModule = juce::ValueTree::readFromData(module.getData(), module.getSize());
    for (const auto &spec : specs(Kind::cabinet))
        if (spec.version == 8)
            oldModule.removeProperty(spec.key, nullptr);
    module.reset();
    {
        juce::MemoryOutputStream out(module, false);
        oldModule.writeToStream(out);
    }
    file.replaceWithData(module.getData(), module.getSize());
    require(processor.loadModule(4, file) && processor.state.getRawParameterValue(key)->load() == 0,
            "pre-0.8 module automatically selects Legacy");
    file.deleteFile();
    processor.resetModule(4);
    require(processor.state.getRawParameterValue(key)->load() == 1, "explicit module reset adopts Reference");
    std::cout
        << "Reference microphones, proximity, polar colour, legacy samples and state compatibility passed\n";
}
