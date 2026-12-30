#include "../Source/Processor.h"
#include <iostream>

using namespace ugc;
namespace
{
void expect(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "NAM check failed: " << message << std::endl;
        std::exit(1);
    }
}

float render(UGCProcessor &p, int count = 24)
{
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> audio(2, 127);
    float difference = 0, peak = 0;
    for (int b = 0; b < count; ++b)
    {
        for (int i = 0; i < 127; ++i)
        {
            audio.setSample(0, i, .17f * std::sin(.055f * (b * 127 + i)));
            audio.setSample(1, i, 0.f);
        }
        p.processBlock(audio, midi);
        for (int i = 0; i < 127; ++i)
        {
            float sample = audio.getSample(0, i);
            expect(std::isfinite(sample) && std::isfinite(audio.getSample(1, i)), "finite output");
            if (b >= count - 4)
            {
                peak = std::max(peak, std::abs(sample));
                difference = std::max(difference, std::abs(sample - .17f * std::sin(.055f * (b * 127 + i))));
            }
        }
    }
    expect(peak > .000001f, "non-silent output");
    return difference;
}
}

void namChecks(const juce::File &root)
{
    auto models = root.getChildFile("vendor/NeuralAmpModelerCore-0.6.2/example_models");
    auto lstm = models.getChildFile("lstm.nam");
    auto wave = models.getChildFile("wavenet_a1_standard.nam");
    for (auto file : {lstm, wave, models.getChildFile("wavenet.nam"), models.getChildFile("A2.nam"),
                      models.getChildFile("slimmable_container.nam"), models.getChildFile("slimmable_wavenet.nam")})
    {
        juce::MemoryBlock data;
        expect(file.loadFileAsData(data), "core example");
        std::string error;
        const auto model = NamFile::parse(data.getData(), data.getSize(), error);
        expect(model != nullptr, error.c_str());
        NamModel net(*model, 48000);
        expect(net.latency() == 0, "native capture rate");
        float l[256]{}, r[256]{};
        l[0] = .4f;
        expect(net.process(l, r, 256), "inference");
        float signal = 0;
        for (int i = 0; i < 256; ++i)
            signal = std::max(signal, std::abs(l[i] - r[i]));
        expect(signal > 1.e-7f, "channels have independent state");
        std::cout << file.getFileName() << " channel difference " << signal << std::endl;
    }
    const char *unity = R"({"version":"0.5.4","architecture":"Linear","sample_rate":48000,"config":{"receptive_field":1,"bias":false},"weights":[1]})";
    std::string error;
    auto model = NamFile::parse(unity, std::strlen(unity), error);
    expect(model != nullptr, error.c_str());
    for (int hz : {44100, 48000, 88200, 96000, 192000})
    {
        NamModel net(*model, hz);
        float l[1024]{}, r[1024]{};
        l[0] = 1;
        int offset = 0;
        for (int n : {1, 7, 127, 121, 256, 256, 256})
        {
            expect(net.process(l + offset, r + offset, n), "streaming SRC");
            offset += n;
        }
        auto peak = std::max_element(l, l + 1024);
        expect(peak - l == net.latency() && *peak > .1f, "impulse latency");
        for (auto x : r) expect(x == 0, "no crosstalk");
    }

    UGCProcessor p;
    for (int i = 0; i < slots; ++i)
        p.remove(i);
    const int s = p.add(Kind::nam);
    expect(s >= 0 && p.kind(3) == Kind::amp, "independent slot");
    p.setValue("output", 0);
    p.setPlayConfigDetails(2, 2, 48000, 127);
    p.prepareToPlay(48000, 127);
    expect(render(p) < 1.e-5f, "empty passthrough");
    juce::TemporaryFile tmp(".nam"), pedal(".ugcp"), rig(".ugc");
    auto file = tmp.getFile();
    expect(wave.copyFileTo(file) && p.loadNAM(s, file).isEmpty(), "open standard WaveNet");
    auto waitFor = [&](const juce::String &type) {
        for (int i = 0; i < 500 && !p.namDetails(s).contains(type); ++i)
            juce::Thread::sleep(10);
        expect(p.namDetails(s).contains(type), p.namDetails(s).toRawUTF8());
    };
    waitFor("WaveNet");
    expect(render(p) > .001f, "live WaveNet output");
    expect(file.replaceWithText("{bad") && p.loadNAM(s, file).isNotEmpty(), "bad JSON rejected");
    expect(file.replaceWithText(lstm.loadFileAsString().upToFirstOccurrenceOf("\"weights\"", false, false) +
                                "\"weights\":[0]}") && p.loadNAM(s, file).isNotEmpty(), "short weights rejected");
    expect(p.loadNAM(s, models.getChildFile("wavenet_condition_dsp.nam")).isNotEmpty(), "unsupported architecture");
    expect(p.namDetails(s).contains("WaveNet") && render(p) > .001f, "keep working model");
    expect(p.loadNAM(s, lstm).isEmpty(), "replace live");
    waitFor("LSTM");
    expect(render(p) > .001f, "live LSTM");
    expect(p.saveModule(s, pedal.getFile()).wasOk(), "save pedal");
    // The asset thread publishes the empty bank and replenishes the reset
    // reserve asynchronously. Keep rendering while waiting for audible changes.
    auto waitForAudio = [&](bool wet, const char *message) {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        auto matches = [&] {
            const auto difference = render(p);
            return wet ? difference > .001f : difference < 1.e-5f;
        };
        do
        {
            if (matches() && matches())
            {
                std::cout << message << " after " << juce::Time::getMillisecondCounterHiRes() - start
                          << " ms" << std::endl;
                return;
            }
            juce::Thread::sleep(10);
        } while (juce::Time::getMillisecondCounterHiRes() - start < 2000.);
        expect(false, message);
    };
    p.clearNAM(s);
    waitForAudio(false, "clear to dry");
    expect(p.loadModule(s, pedal.getFile()).wasOk(), "load pedal");
    waitFor("LSTM");
    expect(render(p) > .001f, "restored pedal");
    p.setValue(commonId(s, "enabled"), 0);
    expect(render(p) < 1.e-5f, "bypass");
    p.setValue(commonId(s, "enabled"), 1);
    expect(render(p) > .001f, "resume");
    for (int i = 0; i < 12; ++i)
    {
        juce::AudioBuffer<float> bypass(2, 127);
        bypass.clear();
        juce::MidiBuffer midi;
        p.processBlockBypassed(bypass, midi);
        render(p, 8);
    }
    waitForAudio(true, "host bypass repeatedly resumes the model");
    expect(wave.copyFileTo(file) && p.loadNAM(s, file).isEmpty(), "temporary model");
    expect(file.deleteFile(), "remove test source");
    expect(p.savePreset(rig.getFile()).wasOk(), "save embedded rig");
    juce::MemoryBlock state;
    p.getStateInformation(state);
    p.releaseResources();
    UGCProcessor restored;
    restored.setStateInformation(state.getData(), (int)state.getSize());
    expect(restored.kind(s) == Kind::nam && restored.irName(s, 0) == file.getFileName(), "state recall");
    for (int hz : {44100, 48000, 96000})
    {
        restored.setPlayConfigDetails(2, 2, hz, 127);
        restored.prepareToPlay(hz, 127);
        expect(render(restored) > .001f, "embedded audio");
        expect(restored.getLatencySamples() == (hz == 48000 ? 0 : hz == 44100 ? 16 : 24), "reported latency");
        restored.releaseResources();
    }
    restored.clearNAM(s);
    expect(restored.loadPreset(rig.getFile()).wasOk() && restored.irName(s, 0) == file.getFileName(), "rig recall");
    int copy = restored.duplicate(s);
    expect(copy >= 0 && restored.irName(copy, 0) == file.getFileName(), "duplicate");
    int ir = restored.add(Kind::ir);
    expect(ir >= 0 && restored.loadIR(ir, 0, root.getChildFile("tests/fixtures/two_tap.wav")).isEmpty(),
           "independent IR slot");
    restored.placeBefore(copy, ir);
    expect(restored.savePreset(rig.getFile()).wasOk() && restored.loadPreset(rig.getFile()).wasOk() &&
           restored.irName(ir, 0) == "two_tap.wav" && restored.irName(copy, 0) == file.getFileName(),
           "mixed IR and NAM rig");
    restored.clearNAM(s);
    expect(restored.irName(copy, 0) == file.getFileName(), "independent copies");
    std::cout << "NAM model, SRC, bypass, replacement and embedded state checks passed" << std::endl;
}
