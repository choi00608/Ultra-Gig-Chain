#include "../Source/Processor.h"
#include <iostream>
namespace
{
using namespace ugc;
void check(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << message << "\n";
        std::exit(1);
    }
}
std::vector<float> defaults(Kind k)
{
    std::vector<float> result;
    for (const auto &s : specs(k))
        result.push_back(s.def);
    return result;
}
void set(std::vector<float> &p, Kind k, const char *key, float value)
{
    for (size_t i = 0; i < specs(k).size(); ++i)
        if (specs(k)[i].key == key)
        {
            p[i] = value;
            return;
        }
    check(false, "advanced parameter exists");
}
void silence(UGCProcessor &p, int blocks = 16)
{
    juce::AudioBuffer<float> b(2, 256);
    juce::MidiBuffer midi;
    for (int i = 0; i < blocks; ++i)
    {
        b.clear();
        p.processBlock(b, midi);
    }
}
void waitForIR(UGCProcessor &p, int slot, uint64_t previous)
{
    for (int attempt = 0; attempt < 400 && p.irKernelUpdates[slot].load() <= previous; ++attempt)
    {
        silence(p, 1);
        juce::Thread::sleep(5);
    }
    check(p.irKernelUpdates[slot].load() > previous, "requested IR kernel reaches audio processing");
    silence(p, 24); // Finish the old/new crossfade before measuring channel mapping.
}
std::array<int, 3> flatChain(UGCProcessor &p)
{
    for (int s = 0; s < slots; ++s)
        p.remove(s);
    p.setValue("quality", 0);
    p.setValue("output", 0);
    int a = p.add(Kind::eq), b = p.add(Kind::eq), d = p.add(Kind::delay);
    p.setValue(id(d, Kind::delay, "time"), 10);
    p.setValue(id(d, Kind::delay, "feedback"), .8f);
    p.setValue(commonId(d, "mix"), .8f);
    p.prepareToPlay(48000, 256);
    return {a, b, d};
}

void recallDuringTail(Kind effect, const char *name)
{
    // Compare the complete stereo decay, including the first sample following recall.
    juce::TemporaryFile preset(".ugcp");
    juce::AudioBuffer<float> reference(2, 110 * 256);
    float peak = 0, error = 0;
    for (bool recall : {false, true})
    {
        auto processor = std::make_unique<UGCProcessor>();
        auto &p = *processor;
        for (int s = 0; s < slots; ++s)
            p.remove(s);
        p.setValue("quality", 0);
        p.setValue("output", 0);
        const int eq = p.add(Kind::eq), fx = p.add(effect);
        check(eq >= 0 && fx >= 0, "add recall test slots");
        if (effect == Kind::delay)
        {
            p.setValue(id(fx, effect, "sync"), 0);
            p.setValue(id(fx, effect, "time"), 100);
            p.setValue(id(fx, effect, "feedback"), .65f);
        }
        p.setValue(commonId(fx, "mix"), .8f);
        // Exercise both identical settings and an actual edit after the input has stopped.
        const auto bass = id(eq, Kind::eq, "bass");
        const float savedBass = effect == Kind::delay ? 0.f : 6.f;
        p.setValue(bass, savedBass);
        check(p.saveModule(eq, preset.getFile()), "save EQ before decay");
        p.setValue(bass, 0);
        p.prepareToPlay(48000, 256);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        for (int block = 0; block < 110; ++block)
        {
            b.clear();
            if (block >= 20 && block < 24)
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 256; ++i)
                        b.setSample(ch, i, .2f * std::sin((block * 256 + i) * .043));
            if (recall && (block == 48 || block == 73))
                check(p.loadModule(eq, preset.getFile()) &&
                          std::abs(p.state.getRawParameterValue(bass)->load() - savedBass) < .001f,
                      "recall EQ during decay");
            p.processBlock(b, midi);
            if (block < 48)
                continue;
            for (int ch = 0; ch < 2; ++ch)
                if (!recall)
                {
                    reference.copyFrom(ch, block * 256, b, ch, 0, 256);
                    peak = std::max(peak, b.getMagnitude(ch, 0, 256));
                }
                else
                    for (int i = 0; i < 256; ++i)
                    {
                        const float difference = b.getSample(ch, i) - reference.getSample(ch, block * 256 + i);
                        check(std::isfinite(difference), "finite decay after recall");
                        error = std::max(error, std::abs(difference));
                    }
        }
        p.releaseResources();
    }
    std::cout << name << " tail during EQ recall: reference peak " << peak << ", max error " << error << "\n";
    check(peak > 1.e-5f && error < 1.e-6f, "pedal recall preserves other FX tails");
}
} // namespace
void advancedChecks(const juce::File &root)
{
    using namespace ugc;
    recallDuringTail(Kind::delay, "Delay");
    recallDuringTail(Kind::reverb, "Reverb");
    recallDuringTail(Kind::reverbPlus, "Reverb+");
    {
        UGCProcessor changed, reference;
        auto order = flatChain(changed);
        flatChain(reference);
        juce::AudioBuffer<float> a(2, 256), b(2, 256);
        juce::MidiBuffer midi;
        float maximumError = 0;
        for (int block = 0; block < 120; ++block)
        {
            if (block == 40)
                changed.placeBefore(order[1], order[0]);
            if (block >= 50 && block < 65)
                changed.placeBefore(order[block % 2], order[1 - block % 2]);
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 256; ++j)
                    a.setSample(c, j, block < 38 ? .1f * std::sin((block * 256 + j) * .043) : 0);
            b.makeCopyOf(a);
            changed.processBlock(a, midi);
            reference.processBlock(b, midi);
            for (int j = 0; j < 256; ++j)
                maximumError = std::max(maximumError, std::abs(a.getSample(0, j) - b.getSample(0, j)));
        }
        std::cout << "Reorder unchanged suffix tail maximum error " << maximumError << "\n";
        check(maximumError < 1.e-5f, "reorder keeps common delay tail and transparent gain");
        check(!changed.configurationPending.load(), "rapid reorders eventually commit");
    }
    {
        auto load = [](IRBank &bank, float amplitude)
        {
            juce::AudioBuffer<float> impulse(1, 1);
            impulse.setSample(0, 0, amplitude);
            bank.a.loadImpulseResponse(std::move(impulse), 48000, juce::dsp::Convolution::Stereo::yes,
                                       juce::dsp::Convolution::Trim::no,
                                       juce::dsp::Convolution::Normalise::no);
            bank.a.prepare({48000, 256, 2});
            bank.hasA = true;
        };
        IRBank next;
        next.previous = new IRBank;
        load(*next.previous, 1);
        load(next, .5f);
        next.fadeLength = next.fadeRemaining = 960;
        auto p = defaults(Kind::ir);
        juce::AudioBuffer<float> b(2, 256);
        float min = 1, max = 0, previous = .1f, jump = 0;
        for (int block = 0; block < 8; ++block)
        {
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 256; ++j)
                    b.setSample(c, j, .1f);
            next.render(b, p.data());
            for (int j = 0; j < 256; ++j)
            {
                float value = b.getSample(0, j);
                min = std::min(min, value);
                max = std::max(max, value);
                jump = std::max(jump, std::abs(value - previous));
                previous = value;
            }
        }
        check(min > .0499f && max < .1001f && jump < .0001f,
              "IR kernels overlap continuously at unity-to-half gain");
    }
    {
        IRBank uniform, efficient(true);
        for (auto *bank : {&uniform, &efficient})
        {
            juce::AudioBuffer<float> impulse(1, 10240);
            impulse.clear();
            impulse.setSample(0, 0, .8f);
            impulse.setSample(0, 3000, .3f);
            impulse.setSample(0, 8000, .2f);
            bank->a.loadImpulseResponse(std::move(impulse), 48000, juce::dsp::Convolution::Stereo::yes,
                                        juce::dsp::Convolution::Trim::no,
                                        juce::dsp::Convolution::Normalise::no);
            bank->a.prepare({48000, chunkSize, 2});
            bank->hasA = true;
            check(bank->a.getLatency() == 0, "both IR engines have zero algorithmic latency");
        }
        auto values = defaults(Kind::ir);
        juce::AudioBuffer<float> a(2, 256), b(2, 256);
        float error = 0;
        for (int block = 0; block < 40; ++block)
        {
            a.clear();
            if (!block)
            {
                a.setSample(0, 0, 1);
                a.setSample(1, 0, 1);
            }
            b.makeCopyOf(a);
            uniform.render(a, values.data());
            efficient.render(b, values.data());
            for (int j = 0; j < 256; ++j)
                error = std::max(error, std::abs(a.getSample(0, j) - b.getSample(0, j)));
        }
        check(error < 1.e-5f, "uniform and efficient long-IR responses match");
    }
    {
        // Shelf shape is independent of Q when selected; default coefficients remain unchanged.
        Biquad legacy, standard, alternateQ, gentle;
        legacy.set(1, 400, .707, 12, 48000);
        standard.set(1, 400, .707, 12, 48000, 2);
        alternateQ.set(1, 400, 4, 12, 48000, 2);
        gentle.set(1, 400, .707, 12, 48000, 1);
        check(standard.b0 == alternateQ.b0 && standard.a1 == alternateQ.a1,
              "shelf shape independent from bell Q");
        check(std::abs(gentle.b0 - standard.b0) > .001, "shelf shape changes transition response");
        check(std::isfinite(legacy.a2), "legacy shelf finite");
    }
    for (auto kind : {Kind::compressor, Kind::gate})
    {
        std::array<float, 3> result{};
        for (int curve = 0; curve < 3; ++curve)
        {
            SlotDSP dsp;
            dsp.prepare(48000);
            dsp.setSmoothing(0);
            auto p = defaults(kind);
            set(p, kind, "rms", 0);
            set(p, kind, "hold", 0);
            set(p, kind, "attack_curve", (float)curve);
            set(p, kind, "release_curve", (float)curve);
            set(p, kind, "threshold", -30);
            set(p, kind, "attack", 50);
            set(p, kind, "release", 100);
            if (kind == Kind::gate)
                set(p, kind, "mode", 1);
            juce::AudioBuffer<float> b(2, 256), raw(2, 256);
            for (int block = 0; block < 80; ++block)
            {
                for (int c = 0; c < 2; ++c)
                    for (int j = 0; j < 256; ++j)
                        b.setSample(c, j, (block < 40 ? .4f : .0001f) * std::sin((block * 256 + j) * .13));
                raw.makeCopyOf(b);
                dsp.process(b, raw, kind, p.data(), 0, 0, 1, true, false, 120, nullptr);
                if (block == 54)
                    result[curve] = dsp.gainReduction();
            }
        }
        std::cout << name(kind) << " release curves GR " << result[0] << ", " << result[1] << ", "
                  << result[2] << "\n";
        check(std::abs(result[0] - result[1]) > .1f && std::abs(result[0] - result[2]) > .1f,
              "dynamics curve changes measured envelope");
    }
    {
        // Chain-input detector must arrive with a bypassed oversampled predecessor.
        UGCProcessor p;
        for (int s = 0; s < slots; ++s)
            p.remove(s);
        p.restore(2);
        p.restore(1);
        p.placeBefore(2, 1);
        p.setValue("output", 0);
        p.setValue(id(1, Kind::compressor, "source"), 1);
        p.setValue(id(1, Kind::compressor, "listen"), 1);
        p.prepareToPlay(48000, 256);
        silence(p);
        juce::AudioBuffer<float> b(2, 256);
        b.clear();
        b.setSample(0, 0, 1);
        b.setSample(1, 0, 1);
        juce::MidiBuffer midi;
        p.processBlock(b, midi);
        check(std::abs(b.getSample(0, 0)) < 1.e-7f && std::abs(b.getSample(0, 4)) > .01f,
              "raw detector compensates four-sample predecessor latency");
    }
    {
        auto file = root.getChildFile("build/advanced-stereo.wav");
        {
            juce::WavAudioFormat format;
            file.deleteFile();
            std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
            auto writer = format.createWriterFor(
                stream,
                juce::AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(2).withBitsPerSample(
                    24));
            juce::AudioBuffer<float> impulse(2, 1024);
            impulse.clear();
            impulse.setSample(0, 0, .8f);
            impulse.setSample(1, 0, .2f);
            impulse.setSample(0, 96, .4f);
            impulse.setSample(1, 96, .1f);
            check(writer && writer->writeFromAudioSampleBuffer(impulse, 0, 1024), "write stereo IR fixture");
        }
        UGCProcessor p;
        for (int s = 0; s < slots; ++s)
            p.remove(s);
        int ir = p.add(Kind::ir);
        const int other = p.add(Kind::ir);
        check(other > ir && p.loadIR(other, 0, root.getChildFile("tests/fixtures/two_tap.wav")).isEmpty(),
              "prepare independent IR slot");
        p.setValue(commonId(other, "mix"), 0);
        p.setValue("output", 0);
        check(p.loadIR(ir, 0, file).isEmpty(), "load advanced IR fixture");
        p.prepareToPlay(48000, 256);
        std::array<float, 5> ratios{};
        for (int mapping = 0; mapping < 5; ++mapping)
        {
            const auto previous = mapping == 0 ? uint64_t(0) : p.irKernelUpdates[ir].load();
            p.setValue(id(ir, Kind::ir, "mapping"), (float)mapping);
            waitForIR(p, ir, previous);
            juce::AudioBuffer<float> b(2, 256);
            b.clear();
            b.setSample(0, 0, 1);
            b.setSample(1, 0, 1);
            juce::MidiBuffer midi;
            p.processBlock(b, midi);
            ratios[mapping] = b.getMagnitude(0, 0, 256) / b.getMagnitude(1, 0, 256);
        }
        check(std::abs(ratios[0] - 4) < .01 && std::abs(ratios[4] - .25f) < .01,
              "stereo IR mapping swaps channels");
        for (int i = 1; i < 4; ++i)
            check(std::abs(ratios[i] - 1) < .01, "mono/left/right IR mapping duplicates channel");
        const auto previous = p.irKernelUpdates[ir].load();
        p.setValue(id(ir, Kind::ir, "engine"), 1);
        p.setValue(id(ir, Kind::ir, "fade_in"), 10);
        waitForIR(p, ir, previous);
        juce::AudioBuffer<float> b(2, 256);
        b.clear();
        b.setSample(0, 0, 1);
        b.setSample(1, 0, 1);
        juce::MidiBuffer midi;
        p.processBlock(b, midi);
        check(std::abs(b.getSample(0, 0)) < 1.e-6 && b.getMagnitude(0, 80, 60) > .001,
              "start fade removes first tap and preserves later IR response");
        check(p.irDetails(ir, 0).contains("effective 21.3 ms") && p.irDetails(ir, 0).contains("Non-uniform"),
              "effective IR length and engine displayed");
        // The second slot's kernel adoption fences a worker pass over the first slot.
        const auto kept = p.irKernelUpdates[ir].load();
        waitForIR(p, other, 0);
        juce::TemporaryFile preset(".ugcp");
        check(p.saveModule(ir, preset.getFile()) && p.loadModule(ir, preset.getFile()),
              "recall identical IR");
        const auto replaced = p.irKernelUpdates[other].load();
        check(p.loadModule(other, preset.getFile()), "recall different IR in second slot");
        waitForIR(p, other, replaced);
        check(p.irName(other, 0) == file.getFileName() && p.irKernelUpdates[ir].load() == kept,
              "only changed IR slot replaces kernels");

        juce::ValueTree invalid("UGC_MODULE");
        invalid.setProperty("kind", (int)Kind::ir, nullptr);
        invalid.setProperty("common_mix", 0.f, nullptr);
        invalid.setProperty("wav1", juce::MemoryBlock("bad", 3).toBase64Encoding(), nullptr);
        juce::MemoryOutputStream bytes;
        invalid.writeToStream(bytes);
        check(preset.getFile().replaceWithData(bytes.getData(), bytes.getDataSize()) &&
                  !p.loadModule(ir, preset.getFile()) && p.irName(ir, 0) == file.getFileName() &&
                  p.state.getRawParameterValue(commonId(ir, "mix"))->load() == 1.f,
              "bad embedded B leaves IR A and controls untouched");
        std::cout << "Independent IR recall and rejection checks passed\n";
        p.releaseResources();
        file.deleteFile();
    }
    std::cout << "v0.5 transitions, EQ, dynamics and IR checks passed\n";
}
