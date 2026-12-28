#include "../Source/Processor.h"
#include "../Source/PedalDrive.h"
#include <iostream>
#include <set>
namespace
{
void check(bool ok, const char *label)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << label << "\n";
        std::exit(1);
    }
}
std::vector<float> defaults(ugc::Kind kind)
{
    std::vector<float> v;
    for (auto &s : ugc::specs(kind))
        v.push_back(s.def);
    return v;
}
void param(std::vector<float> &v, ugc::Kind kind, const char *key, float val)
{
    auto &s = ugc::specs(kind);
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i].key == key)
        {
            v[i] = val;
            return;
        }
    check(false, "known DSP parameter");
}
double sine(ugc::Kind kind, std::vector<float> v, float hz = 440, float amplitude = .1f)
{
    ugc::SlotDSP dsp;
    dsp.prepare(48000);
    juce::AudioBuffer<float> b(2, 256), raw(2, 256);
    double energy = 0;
    for (int block = 0; block < 180; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int n = 0; n < 256; ++n)
                b.setSample(c, n,
                            amplitude * std::sin((block * 256 + n) * hz * juce::MathConstants<double>::twoPi /
                                                 48000));
        raw.makeCopyOf(b);
        dsp.process(b, raw, kind, v.data(), 0, 0, 1, true, false, 120, nullptr);
        if (block > 100)
            for (int n = 0; n < 256; ++n)
                energy += b.getSample(0, n) * b.getSample(0, n);
    }
    return energy;
}
double tail(ugc::Kind kind, bool trails, int voice = 0)
{
    auto v = defaults(kind);
    param(v, kind, "trails", trails ? 1 : 0);
    if (kind == ugc::Kind::reverbPlus)
    {
        v[ugc::plus::mode] = (float)voice;
        v[ugc::plus::time] = 120;
    }
    if (kind == ugc::Kind::reverb)
        v[ugc::space::type] = (float)voice;
    if (kind == ugc::Kind::delay)
    {
        param(v, kind, "time", 50);
        param(v, kind, "feedback", .6f);
    }
    ugc::SlotDSP dsp;
    dsp.prepare(48000);
    juce::AudioBuffer<float> b(2, 256), raw(2, 256);
    raw.clear();
    for (int j = 0; j < 20; ++j)
    {
        b.clear();
        dsp.process(b, raw, kind, v.data(), 0, 0, 1, true, false, 120, nullptr);
    }
    b.clear();
    b.setSample(0, 0, .5f);
    b.setSample(1, 0, .5f);
    dsp.process(b, raw, kind, v.data(), 0, 0, 1, true, false, 120, nullptr);
    double energy = 0;
    for (int j = 0; j < 80; ++j)
    {
        b.clear();
        dsp.process(b, raw, kind, v.data(), 0, 0, 1, false, false, 120, nullptr);
        if (j > 5)
            for (int n = 0; n < 256; ++n)
                energy += b.getSample(0, n) * b.getSample(0, n);
    }
    return energy;
}
void pedalLinkChecks(const juce::File &root)
{
    using namespace ugc;
    UGCProcessor processor;
    constexpr auto kind = Kind::drive;
    const auto &definitions = specs(kind);
    auto raw = [&](int slot, const char *key) { return processor.state.getRawParameterValue(id(slot, kind, key))->load(); };
    check(definitions[pedalDrive::profileIndex].key == "drive_link" &&
              definitions[pedalDrive::driveIndex].key == "pedal_drive", "pedal parameter layout");
    for (int number = 3; number <= 11; ++number)
    {
        processor.factoryModule(2, number);
        const int profile = number - 2;
        check(raw(2, "drive_link") == profile && raw(2, "pedal_drive") == 5, "factory pedal linkage");
        std::vector<float> values;
        for (const auto &spec : definitions)
            values.push_back(processor.state.getRawParameterValue(id(2, kind, spec.key))->load());
        const float mix = processor.state.getRawParameterValue(commonId(2, "mix"))->load();
        for (const auto &track : pedalDrive::profile(profile).tracks)
        {
            const float base = track.target == pedalDrive::mix ? mix : values[track.target];
            check(track.applied(base, 5) == base, "centre position preserves edited base");
            if (track.target == pedalDrive::mix)
            {
                check(track.applied(base, 0) < base && track.applied(base, 10) > base,
                      "Klon clean contribution falls as Drive rises");
                for (float position : {0.f, 2.5f, 7.5f, 10.f})
                    check(track.applied(0, position) == 0 && track.applied(1, position) == 1,
                          "manual fully dry and fully wet endpoints retained");
            }
        }
        SlotDSP linked, independent;
        linked.prepare(48000, 1);
        independent.prepare(48000, 1);
        juce::AudioBuffer<float> input(2, 128), a(2, 128), b(2, 128);
        for (int block = 0; block < 240; ++block)
        {
            // Change a base control during a sweep. The explicit control render
            // uses the same smoothing and must null against the linked render.
            if (block == 85)
                values[pedalDrive::preMid] -= 2;
            const float position = block < 120 ? block / 12.f : block == 239 ? 5.f : (239 - block) / 12.f;
            values[pedalDrive::driveIndex] = position;
            auto manual = values;
            manual[pedalDrive::profileIndex] = 0;
            float effectiveMix = mix;
            for (const auto &track : pedalDrive::profile(profile).tracks)
            {
                auto &base = track.target == pedalDrive::mix ? effectiveMix : manual[track.target];
                base = track.applied(base, position);
            }
            for (int j = 0; j < 128; ++j)
                for (int c = 0; c < 2; ++c)
                    input.setSample(c, j, .13f * std::sin((128 * block + j) * .04f));
            a.makeCopyOf(input);
            b.makeCopyOf(input);
            linked.process(a, input, kind, values.data(), 0, 0, mix, true, false, 120, nullptr);
            independent.process(b, input, kind, manual.data(), 0, 0, effectiveMix, true, false, 120, nullptr);
            a.addFrom(0, 0, b, 0, 0, 128, -1);
            check(a.getMagnitude(0, 0, 128) < 1e-5f, "linked automation matches independent controls");
        }
    }
    processor.factoryModule(2, 3);
    processor.setValue(id(2, kind, "pedal_drive"), 8);
    processor.setValue(id(2, kind, "pre_mid"), 4);
    auto saved = root.getChildFile("build/check-pedal-link.ugcp");
    check(processor.saveModule(2, saved), "save linked pedal");
    processor.resetModule(2);
    check(raw(2, "drive_link") == 0 && processor.loadModule(2, saved), "reset and reload pedal profile");
    saved.deleteFile();
    int copy = processor.duplicate(2);
    check(copy >= 0 && raw(copy, "drive_link") == 1 && raw(copy, "pedal_drive") == 8 &&
              std::abs(raw(copy, "pre_mid") - 4) < 1e-5f, "copied gear retains base and drive position");
    juce::MemoryBlock rig;
    processor.getStateInformation(rig);
    processor.factoryModule(copy, 11);
    processor.setStateInformation(rig.getData(), (int)rig.getSize());
    check(raw(copy, "drive_link") == 1 && raw(copy, "pedal_drive") == 8, "rig restores linked pedal");
}
} // namespace
void featureChecks(const juce::File &root)
{
    pedalLinkChecks(root);
    using namespace ugc;
    {
        UGCProcessor p;
        for (const auto mode : {"LP", "HP"})
        {
            const auto file = root.getChildFile("presets/OJD " + juce::String(mode) + " - Drive 5 Tone 5.ugcp");
            juce::MemoryBlock expected, actual;
            check(file.loadFileAsData(expected), "read OJD reference preset");
            p.factoryModule(2, juce::String(mode) == "LP" ? UGCProcessor::ojdLpPreset : UGCProcessor::ojdHpPreset);
            const auto saved = root.getChildFile("build/check-factory-ojd.ugcp");
            check(p.saveModule(2, saved) && saved.loadFileAsData(actual), "save selected OJD voice");
            const auto source = juce::ValueTree::readFromData(expected.getData(), expected.getSize());
            const auto result = juce::ValueTree::readFromData(actual.getData(), actual.getSize());
            check(result.hasType("UGC_MODULE") && result.getNumProperties() == source.getNumProperties() + 2 &&
                      (int)result["drive_link"] == (juce::String(mode) == "LP" ? 8 : 9) &&
                      (float)result["pedal_drive"] == 5.f,
                  "factory OJD gear format");
            for (int i = 0; i < source.getNumProperties(); ++i)
            {
                const auto key = source.getPropertyName(i);
                const auto value = source[key];
                // Normalised host parameters can round by a few float ULPs on recall.
                check(result.hasProperty(key) && (value.isDouble() ? std::abs((double)result[key] - (double)value)
                                                                     <= 2e-7 * std::max(1., std::abs((double)value))
                                                                   : result[key] == value),
                      "factory OJD parameter matches calibrated gear preset");
            }
            check(p.loadModule(2, file) &&
                      p.state.getRawParameterValue(id(2, Kind::drive, "drive_link"))->load() == 0,
                  "previous gear files retain independent Stage Drive");
            saved.deleteFile();
        }
        auto before = p.order();
        p.setValue(id(3, Kind::amp, "s0_drive"), 17);
        p.placeBefore(3, 0);
        check(p.order()[0] == 3 && p.order()[1] == 0, "drag insertion to front");
        p.placeBefore(3, -1);
        check(p.order()[15] == 3, "drag insertion to end");
        p.placeBefore(3, 4);
        check(p.order() == before, "drag insertion restores ordering");
        check(p.state.getRawParameterValue(id(3, Kind::amp, "s0_drive"))->load() == 17,
              "drag preserves automation slot");
        auto f = root.getChildFile("build/check-module.ugcp");
        check(p.saveModule(3, f), "save module preset");
        p.setValue(id(3, Kind::amp, "s0_drive"), 2);
        check(p.loadModule(3, f), "load module preset");
        check(p.state.getRawParameterValue(id(3, Kind::amp, "s0_drive"))->load() == 17,
              "module parameter restore");
        check(!p.loadModule(2, f), "reject wrong module type");
        f.deleteFile();
        const auto eq = p.add(Kind::eq);
        p.setValue(id(eq, Kind::eq, "b5_gain"), -7);
        juce::MemoryBlock data;
        p.getStateInformation(data);
        auto tree = juce::ValueTree::readFromData(data.getData(), data.getSize());
        std::set<juce::String> oldIds;
        for (int slot = 0; slot < slots; ++slot)
            for (int k = 1; k < (int)Kind::count; ++k)
                for (auto &sp : specs((Kind)k))
                {
                    auto pid = id(slot, (Kind)k, sp.key);
                    auto *parameter = p.state.getParameter(pid);
                    check(parameter->getVersionHint() == sp.version, "AU version hint");
                    if (sp.version > 1)
                    {
                        auto child = tree.getChildWithProperty("id", pid);
                        tree.removeChild(child, nullptr);
                    }
                    else
                        oldIds.insert(pid);
                }
        p.setValue(id(3, Kind::amp, "s0_blend"), .2f);
        for (auto key : {"quality", "smoothing"})
            tree.removeChild(tree.getChildWithProperty("id", key), nullptr);
        p.setValue("quality", 3);
        p.setValue("smoothing", 80);
        for (const auto &spec : globalExtras())
            tree.removeChild(tree.getChildWithProperty("id", spec.key), nullptr);
        p.setValue("channel_mode", 4);
        p.setValue("tuner_mode", 1);
        juce::MemoryBlock legacy;
        {
            juce::MemoryOutputStream out(legacy, false);
            tree.writeToStream(out);
        }
        p.setStateInformation(legacy.getData(), (int)legacy.getSize());
        check(p.state.getRawParameterValue("channel_mode")->load() == 0 &&
                  p.state.getRawParameterValue("tuner_mode")->load() == 0,
              "legacy state restores neutral I/O and chromatic tuner");
        check(p.state.getRawParameterValue(id(3, Kind::amp, "s0_blend"))->load() == 1,
              "v1 state defaults new parameters");
        check(p.state.getRawParameterValue(id(3, Kind::amp, "s0_drive"))->load() == 17,
              "v1 parameter preserved");
        check(p.state.getRawParameterValue("quality")->load() == 1 &&
                  p.state.getRawParameterValue("smoothing")->load() == 20,
              "legacy state restores default quality and smoothing");
        check(p.state.getRawParameterValue(id(7, Kind::reverb, "reverb_type"))->load() == space::classic,
              "pre-v17 rig restores classic reverb");
        check(p.state.getRawParameterValue(id(eq, Kind::eq, "layout"))->load() == 0 &&
              std::abs(p.state.getRawParameterValue(id(eq, Kind::eq, "b5_gain"))->load() + 7) < .001,
              "legacy rig restores the sixth band and original DSP");
        const int fresh = p.add(Kind::eq);
        const auto value = [&](int s, const char *key) { return p.state.getRawParameterValue(id(s, Kind::eq, key))->load(); };
        check(value(fresh,"layout") == 1, "new EQ in an old project uses five bands");
        p.setValue(commonId(fresh,"output"), -6);
        p.factoryModule(fresh, 1);
        check(std::abs(value(fresh,"low_mid")+2) < .001 &&
              std::abs(p.state.getRawParameterValue(commonId(fresh,"output"))->load()+6) < .001,
              "tone preset preserves level");
        const int copy = p.duplicate(fresh);
        check(copy >= 0 && value(copy,"layout") == 1 && std::abs(value(copy,"high_mid")-1.5f) < .001,
              "duplicate five-band EQ");
        juce::TemporaryFile temp(".ugcp");
        check(p.saveModule(fresh, temp.getFile()), "save graphic EQ");
        p.factoryModule(fresh, 0);
        check(value(fresh,"high_mid") == 0 && p.loadModule(fresh, temp.getFile()) &&
              std::abs(value(fresh,"high_mid")-1.5f) < .001, "restore graphic EQ preset");
        juce::MemoryBlock mixed;
        p.getStateInformation(mixed);
        p.setValue(id(fresh, Kind::eq, "layout"), 0);
        p.setStateInformation(mixed.getData(), (int)mixed.getSize());
        check(value(eq,"layout") == 0 && value(fresh,"layout") == 1 &&
              std::abs(value(fresh,"low_mid")+2) < .001, "mixed EQ rig restore");
        juce::ValueTree old("UGC_MODULE");
        old.setProperty("kind", (int)Kind::eq, nullptr);
        old.setProperty("b5_gain", 8, nullptr);
        old.setProperty("b5_on", 1, nullptr);
        juce::MemoryOutputStream stream;
        old.writeToStream(stream);
        check(temp.getFile().replaceWithData(stream.getData(), stream.getDataSize()) &&
              p.loadModule(fresh, temp.getFile()) && value(fresh,"layout")==0 &&
              std::abs(value(fresh,"b5_gain")-8)<.001 && value(fresh,"b5_on")==1, "old module retains six bands");
        check(oldIds.size() == (32 + 13 + 59 + 63 + 13 + 59 + 13 + 12 + 11 + 8 + 14) * 16,
              "legacy parameter inventory");
    }
    {
        auto v = defaults(Kind::eq);
        check(v[graphic::mode] == 1, "five-band default");
        param(v, Kind::eq, "b5_gain", 20);
        param(v, Kind::eq, "b5_solo", 1);
        param(v, Kind::eq, "target", 2);
        double maxError = 0;
        for (int i = 0; i < graphic::count; ++i)
        {
            const auto &band = graphic::bands[i];
            const double base = sine(Kind::eq, v, (float)band.hz);
            check(std::abs(base - sine(Kind::eq, defaults(Kind::eq), (float)band.hz)) < 1.e-6,
                  "legacy controls cannot change the new EQ");
            for (float db : {-12.f, -3.f, 3.f, 12.f})
            {
                auto adjusted = v;
                param(adjusted, Kind::eq, band.key, db);
                const double response = 10 * std::log10(sine(Kind::eq, adjusted, (float)band.hz) / base);
                // The shelf corner is halfway to the shelf gain in dB.
                maxError = std::max(maxError, std::abs(response - (band.shape == 0 ? db : .5 * db)));
            }
        }
        std::cout << "Five-band response max error (dB) " << maxError << std::endl;
        check(maxError < .03, "graphic EQ response at each marked frequency");
        v = defaults(Kind::eq);
        param(v, Kind::eq, "layout", 0);
        for (int b = 0; b < 6; ++b)
            param(v, Kind::eq, ("b" + juce::String(b) + "_on").toRawUTF8(), 0);
        param(v, Kind::eq, "b0_on", 1);
        param(v, Kind::eq, "b0_shape", 3);
        param(v, Kind::eq, "b0_freq", 1000);
        double shallow = sine(Kind::eq, v, 200);
        param(v, Kind::eq, "b0_slope", 3);
        double steep = sine(Kind::eq, v, 200);
        check(steep < shallow * .01, "EQ steeper slope rejects low frequencies");
        param(v, Kind::eq, "b0_solo", 1);
        param(v, Kind::eq, "b0_q", 4);
        check(sine(Kind::eq, v, 1000) > sine(Kind::eq, v, 200) * 20, "EQ solo isolates band");
    }
    {
        auto v = defaults(Kind::drive);
        param(v, Kind::drive, "s0_drive", 30);
        double distorted = sine(Kind::drive, v);
        param(v, Kind::drive, "s0_blend", 0);
        double clean = sine(Kind::drive, v);
        check(std::abs(distorted - clean) > clean * .1, "stage blend changes signal");
        auto c = defaults(Kind::compressor);
        double manual = sine(Kind::compressor, c);
        param(c, Kind::compressor, "auto_makeup", 1);
        check(sine(Kind::compressor, c) > manual, "tracked makeup raises compressed level");
        param(c, Kind::compressor, "compensation", 0);
        check(sine(Kind::compressor, c) > manual * 2, "legacy auto makeup raises compressed level");
        param(c, Kind::compressor, "listen", 1);
        param(c, Kind::compressor, "makeup", -24);
        double listen = sine(Kind::compressor, c);
        param(c, Kind::compressor, "makeup", 24);
        check(std::abs(sine(Kind::compressor, c) - listen) < 1e-5,
              "detector listen bypasses gain reduction and makeup");
        auto gate = defaults(Kind::gate);
        param(gate, Kind::gate, "threshold", -20);
        param(gate, Kind::gate, "ratio", 1);
        param(gate, Kind::gate, "release", 5);
        double expand = sine(Kind::gate, gate);
        param(gate, Kind::gate, "mode", 1);
        check(sine(Kind::gate, gate) < expand * .001, "hard gate closes independently of ratio");
    }
    for (int mode = 0; mode < 3; ++mode)
        check(tail(Kind::reverbPlus, true, mode) > 1.e-6 && tail(Kind::reverbPlus, false, mode) < 1.e-9,
              "Reverb+ bypass trails");
    check(tail(Kind::delay, true) > 1e-4 && tail(Kind::delay, false) < 1e-9, "delay bypass trails");
    for (int mode = space::classic; mode <= space::spring; ++mode)
        check(tail(Kind::reverb, true, mode) > 1e-5 && tail(Kind::reverb, false, mode) < 1e-9,
              "reverb bypass trails");
    {
        auto v = defaults(Kind::delay);
        param(v, Kind::delay, "time", 100);
        param(v, Kind::delay, "feedback", .8f);
        SlotDSP dsp;
        dsp.prepare(48000);
        juce::AudioBuffer<float> b(2, 256), raw(2, 256);
        raw.clear();
        for (int block = 0; block < 20; ++block)
        {
            b.clear();
            dsp.process(b, raw, Kind::delay, v.data(), 0, 0, 1, true, false, 120, nullptr);
        }
        b.clear();
        b.setSample(0, 0, 1);
        dsp.process(b, raw, Kind::delay, v.data(), 0, 0, 1, true, false, 120, nullptr);
        for (int block = 0; block < 30; ++block)
        {
            b.clear();
            dsp.process(b, raw, Kind::delay, v.data(), 0, 0, 1, false, false, 120, nullptr);
        }
        for (int block = 0; block < 60; ++block)
        {
            b.clear();
            dsp.process(b, raw, Kind::delay, v.data(), 0, 0, 1, true, false, 120, nullptr);
            check(b.getMagnitude(0, 256) < 1e-8, "bypass clears stale delay tail");
        }
    }
    {
        UGCProcessor p;
        for (int s = 0; s < slots; ++s)
            p.remove(s);
        int ir = p.add(Kind::ir);
        check(p.loadIR(ir, 0, root.getChildFile("tests/fixtures/two_tap.wav")).isEmpty(), "IR for pan test");
        auto preset = root.getChildFile("build/check-ir.ugcp");
        check(p.saveModule(ir, preset), "save IR module");
        p.clearIR(ir, 0);
        check(p.loadModule(ir, preset) && p.irName(ir, 0) == "two_tap.wav", "IR embedded in module preset");
        preset.deleteFile();
        p.setValue("output", 0);
        p.setValue(id(ir, Kind::ir, "a_pan"), -1);
        p.setPlayConfigDetails(2, 2, 48000, 256);
        p.prepareToPlay(48000, 256);
        juce::Thread::sleep(250);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        for (int n = 0; n < 30; ++n)
        {
            b.clear();
            p.processBlock(b, midi);
        }
        b.clear();
        b.setSample(0, 0, 1);
        b.setSample(1, 0, 1);
        p.processBlock(b, midi);
        check(b.getMagnitude(0, 0, 256) > .1f && b.getMagnitude(1, 0, 256) < 1e-6f, "IR hard left balance");
        p.setValue(id(ir, Kind::ir, "a_mute"), 1);
        for (int n = 0; n < 30; ++n)
        {
            b.clear();
            p.processBlock(b, midi);
        }
        b.clear();
        b.setSample(0, 0, 1);
        p.processBlock(b, midi);
        check(b.getMagnitude(0, 0, 256) < 1e-5, "IR channel mute");
        p.releaseResources();
    }
    {
        UGCProcessor p;
        for (int s = 0; s < slots; ++s)
            p.remove(s);
        int eq = p.add(Kind::eq);
        p.setValue(id(eq, Kind::eq, "layout"), 0);
        p.analysedSlot = eq;
        p.setPlayConfigDetails(2, 2, 48000, 256);
        p.prepareToPlay(48000, 256);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        for (int block = 0; block < 120; ++block)
        {
            for (int c = 0; c < 2; ++c)
                for (int n = 0; n < 256; ++n)
                    b.setSample(c, n, .1f * std::sin((block * 256 + n) * .057595865));
            p.processBlock(b, midi);
            if (block % 8 == 0)
                juce::Thread::sleep(5);
        }
        juce::Thread::sleep(300);
        check(p.moduleRms[eq].load() > .05f && p.outputRms.load() > .02f, "live RMS meters");
        int peak = 0;
        for (int i = 1; i < 96; ++i)
            if (p.spectrum[i].load() > p.spectrum[peak].load())
                peak = i;
        double hz = 20 * std::pow(1000., peak / 95.);
        check(hz > 350 && hz < 520, "EQ FFT detects 440 Hz");
        p.releaseResources();
    }
    std::cout << "v0.2 feature and compatibility checks passed\n";
}
