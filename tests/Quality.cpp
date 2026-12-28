#include "../Source/Processor.h"
#include <CoreFoundation/CoreFoundation.h>
#include <iostream>
namespace
{
using namespace ugc;
void expect(bool ok, const char *label)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << label << "\n";
        std::exit(1);
    }
}
std::vector<float> defaults(Kind kind)
{
    std::vector<float> p;
    for (auto &s : specs(kind))
        p.push_back(s.def);
    return p;
}
void set(std::vector<float> &p, Kind kind, const char *key, float value)
{
    for (size_t i = 0; i < specs(kind).size(); ++i)
        if (specs(kind)[i].key == key)
        {
            p[i] = value;
            return;
        }
    expect(false, "known quality parameter");
}
void input(juce::AudioBuffer<float> &b, int frame, float freq = 440, float amplitude = .1f)
{
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample(
                c, i, amplitude * std::sin((frame + i) * juce::MathConstants<double>::twoPi * freq / 48000));
}
double energy(Kind kind, std::vector<float> p, float freq = 440)
{
    SlotDSP dsp;
    dsp.prepare(48000);
    juce::AudioBuffer<float> b(2, 256), raw(2, 256);
    double result = 0;
    for (int block = 0; block < 160; ++block)
    {
        input(b, block * 256, freq, .05f);
        raw.makeCopyOf(b);
        dsp.process(b, raw, kind, p.data(), 0, 0, 1, true, false, 120, nullptr);
        if (block > 100)
            for (int i = 0; i < 256; ++i)
                result += b.getSample(0, i) * b.getSample(0, i);
    }
    return result;
}
double aliasRatio(int quality)
{
    SlotDSP dsp;
    dsp.prepare(48000, quality);
    auto p = defaults(Kind::drive);
    set(p, Kind::drive, "s0_shape", 3);
    set(p, Kind::drive, "s0_drive", 30);
    set(p, Kind::drive, "s0_level", 0);
    set(p, Kind::drive, "postlp", 20000);
    juce::AudioBuffer<float> b(2, 256), raw(2, 256);
    std::array<float, 16384> fftData{};
    int frame = 0;
    for (int block = 0; block < 132; ++block)
    {
        input(b, frame, 9398.4375f, .5f);
        frame += 256;
        raw.makeCopyOf(b);
        dsp.process(b, raw, Kind::drive, p.data(), 0, 0, 1, true, false, 120, nullptr);
        if (block >= 100)
            std::copy_n(b.getReadPointer(0), 256, fftData.begin() + (block - 100) * 256);
    }
    juce::dsp::WindowingFunction<float> window(8192, juce::dsp::WindowingFunction<float>::hann);
    window.multiplyWithWindowingTable(fftData.data(), 8192);
    juce::dsp::FFT fft(13);
    fft.performFrequencyOnlyForwardTransform(fftData.data());
    double fundamental = 0, other = 0;
    for (int i = 3; i < 4096; ++i)
    {
        double e = fftData[i] * fftData[i];
        if (std::abs(i - 1604) <= 2)
            fundamental += e;
        else
            other += e;
    }
    return other / fundamental;
}
struct Transport : juce::AudioPlayHead
{
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying(playing);
        p.setBpm(120);
        return p;
    }
};
} // namespace
void qualityChecks()
{
    using namespace ugc;
    for (int q = 0; q < 4; ++q)
    {
        SlotDSP dsp;
        dsp.prepare(48000, q);
        auto p = defaults(Kind::drive);
        juce::AudioBuffer<float> b(2, 256), raw(2, 256);
        raw.clear();
        for (int n = 0; n < 30; ++n)
        {
            b.clear();
            dsp.process(b, raw, Kind::drive, p.data(), 0, 0, 0, false, false, 120, nullptr);
        }
        b.clear();
        b.setSample(0, 0, 1);
        dsp.process(b, raw, Kind::drive, p.data(), 0, 0, 0, false, false, 120, nullptr);
        int latency = dsp.latency();
        expect(latency < 64 && b.getSample(0, latency) == 1, "oversampling dry path aligns reported delay");
        std::cout << (1 << q) << "x oversampling latency " << latency << " samples\n";
    }
    double alias1 = aliasRatio(0), alias8 = aliasRatio(3);
    std::cout << "Hard clip alias/fundamental 1x " << 10 * std::log10(alias1) << " dB; 8x "
              << 10 * std::log10(alias8) << " dB\n";
    expect(alias8 < alias1 * .35, "8x reduces hard-clip alias energy");
    for (int quality = 0; quality < 4; ++quality)
    {
        UGCProcessor processor;
        processor.setValue("quality", (float)quality);
        processor.prepareToPlay(48000, 64);
        juce::AudioBuffer<float> buffer(2, 64);
        juce::MidiBuffer midi;
        double mean = 0, peak = 0;
        for (int block = 0; block < 700; ++block)
        {
            input(buffer, block * 64);
            processor.processBlock(buffer, midi);
            if (block >= 100)
            {
                double percent = processor.cpuPercent.load();
                mean += percent;
                peak = std::max(peak, percent);
            }
        }
        std::cout << "Default chain " << (1 << quality) << "x / 48 kHz / 64: mean " << mean / 600 << "% peak "
                  << peak << "% deadline\n";
        processor.releaseResources();
    }
    {
        UGCProcessor p;
        Transport transport;
        p.setPlayHead(&transport);
        p.prepareToPlay(48000, 256);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        for (int n = 0; n < 20; ++n)
        {
            input(b, n * 256);
            p.processBlock(b, midi);
        }
        p.setValue("quality", 3);
        for (int n = 0; n < 20; ++n)
        {
            input(b, n * 256);
            p.processBlock(b, midi);
        }
        expect(p.appliedQuality.load() == 1 && p.configurationPending.load(),
               "quality change deferred during host playback");
        p.reset();
        input(b, 0);
        p.processBlock(b, midi);
        expect(p.appliedQuality.load() == 1, "host reset does not force pending quality during playback");
        transport.playing = false;
        for (int n = 0; n < 20; ++n)
        {
            b.clear();
            p.processBlock(b, midi);
        }
        expect(p.appliedQuality.load() == 3 && !p.configurationPending.load(),
               "quality applies after transport stop");
        SlotDSP reference;
        reference.prepare(48000, 3);
        expect(p.renderedLatency.load() == 2 * reference.latency(), "quality updates chain latency");
        for (int n = 0; n < 10 && p.getLatencySamples() != p.renderedLatency.load(); ++n)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, .1, false);
        expect(p.getLatencySamples() == p.renderedLatency.load(), "worker publishes host latency update");
        expect(!p.state.getParameter("quality")->isAutomatable(), "quality is not an automation lane");
        juce::MemoryBlock state;
        p.getStateInformation(state);
        UGCProcessor restored;
        restored.setStateInformation(state.getData(), (int)state.getSize());
        restored.prepareToPlay(48000, 256);
        expect(restored.appliedQuality.load() == 3, "quality saved with rig");
        p.releaseResources();
        restored.releaseResources();
    }
    {
        UGCProcessor p;
        p.prepareToPlay(48000, 256);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        for (int n = 0; n < 20; ++n)
        {
            input(b, n * 256);
            p.processBlock(b, midi);
        }
        p.setValue("quality", 0);
        for (int n = 0; n < 20; ++n)
        {
            input(b, n * 256);
            p.processBlock(b, midi);
        }
        expect(p.appliedQuality.load() == 1, "standalone keeps quality while input active");
        for (int n = 0; n < 30; ++n)
        {
            b.clear();
            p.processBlock(b, midi);
        }
        expect(p.appliedQuality.load() == 0 && p.renderedLatency.load() == 0,
               "standalone quality applies after silence");
        p.releaseResources();
    }
    {
        // A coefficient/gain step at a known phase should be spread across the selected control glide.
        auto maximumJump = [](float glide)
        {
            auto p = defaults(Kind::drive);
            set(p, Kind::drive, "s0_drive", 0);
            SlotDSP dsp;
            dsp.setSmoothing(glide);
            dsp.prepare(48000, 0);
            juce::AudioBuffer<float> b(2, 256), raw(2, 256);
            float previous = 0, maximum = 0;
            for (int block = 0; block < 60; ++block)
            {
                if (block == 40)
                    set(p, Kind::drive, "s0_bias", .8f);
                input(b, block * 256, 80, .03f);
                raw.makeCopyOf(b);
                dsp.process(b, raw, Kind::drive, p.data(), 0, 0, 1, true, false, 120, nullptr);
                for (int n = 0; n < 256; ++n)
                {
                    if (block >= 40 && block < 45)
                        maximum = std::max(maximum, std::abs(b.getSample(0, n) - previous));
                    previous = b.getSample(0, n);
                }
            }
            return maximum;
        };
        float instant = maximumJump(0), smooth = maximumJump(20);
        std::cout << "Bias step maximum sample delta: off " << instant << ", 20ms " << smooth << "\n";
        expect(smooth < instant * .25f, "parameter smoothing reduces discontinuity");
    }
    {
        UGCProcessor p;
        Transport transport;
        p.setPlayHead(&transport);
        p.prepareToPlay(48000, 256);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        for (int block = 0; block < 100; ++block)
        {
            input(b, block * 256);
            p.processBlock(b, midi);
        }
        p.placeBefore(4, 1);
        int silentRun = 0, longestSilence = 0;
        for (int block = 0; block < 20; ++block)
        {
            input(b, (100 + block) * 256);
            p.processBlock(b, midi);
            expect(std::isfinite(b.getMagnitude(0, 256)), "reorder finite");
            for (int n = 0; n < 256; ++n)
            {
                silentRun = std::abs(b.getSample(0, n)) < 1.e-7f ? silentRun + 1 : 0;
                longestSilence = std::max(longestSilence, silentRun);
            }
        }
        expect(!p.configurationPending.load(), "same-latency reorder applies during transport");
        expect(longestSilence < 8 && b.getMagnitude(0, 256) > .005f,
               "reorder overlaps both engines without a silent gap");
        int oldLatency = p.renderedLatency.load();
        p.remove(3);
        for (int n = 0; n < 20; ++n)
        {
            input(b, n * 256);
            p.processBlock(b, midi);
        }
        expect(p.renderedLatency.load() == oldLatency && p.configurationPending.load(),
               "latency-changing removal waits for stop");
        p.reset();
        input(b, 0);
        p.processBlock(b, midi);
        expect(p.renderedLatency.load() == oldLatency && p.configurationPending.load(),
               "host reset preserves deferred graph latency");
        transport.playing = false;
        for (int n = 0; n < 20; ++n)
        {
            b.clear();
            p.processBlock(b, midi);
        }
        expect(p.renderedLatency.load() < oldLatency && !p.configurationPending.load(),
               "deferred removal commits");
        p.releaseResources();
    }
    {
        auto p = defaults(Kind::amp);
        double baseline = energy(Kind::amp, p, 80);
        set(p, Kind::amp, "tight", -18);
        expect(energy(Kind::amp, p, 80) < baseline * .6, "amp tight attenuates low input");
        p = defaults(Kind::amp);
        set(p, Kind::amp, "bass", 12);
        set(p, Kind::amp, "bassfreq", 40);
        double low = energy(Kind::amp, p, 200);
        set(p, Kind::amp, "bassfreq", 500);
        expect(energy(Kind::amp, p, 200) > low * 1.3, "amp tone frequency changes response");
        p = defaults(Kind::amp);
        set(p, Kind::amp, "mid", 12);
        double after = energy(Kind::amp, p, 800);
        set(p, Kind::amp, "tone_stage", 1);
        expect(std::abs(energy(Kind::amp, p, 800) - after) > after * .03,
               "tone stack between stages changes nonlinear result");
        p = defaults(Kind::amp);
        set(p, Kind::amp, "master", 24);
        double tanh = energy(Kind::amp, p);
        set(p, Kind::amp, "master_shape", 3);
        expect(std::abs(energy(Kind::amp, p) - tanh) > tanh * .05, "master shape is active");
        p = defaults(Kind::drive);
        set(p, Kind::drive, "s0_drive", 30);
        double enabled = energy(Kind::drive, p);
        set(p, Kind::drive, "s0_enabled", 0);
        expect(std::abs(energy(Kind::drive, p) - enabled) > enabled * .1,
               "stage enable bypasses its processing");
        p = defaults(Kind::drive);
        double flat = energy(Kind::drive, p, 800);
        set(p, Kind::drive, "post_mid", 12);
        expect(energy(Kind::drive, p, 800) > flat * 3, "independent output EQ gain");
        float points[] = {-1, 1, -1, 1, -1, 1, -1, 1, -1};
        for (int n = 0; n < 1000; ++n)
        {
            float v = SlotDSP::shape(-1 + n / 500.f, 5, 1, 1, 1, 0, 0, points, 1);
            expect(std::isfinite(v) && v >= -1 && v <= 1,
                   "custom smooth interpolation stays inside endpoints");
        }
    }
    {
        auto p = defaults(Kind::cabinet);
        set(p, Kind::cabinet, "hp", 500);
        double shallow = energy(Kind::cabinet, p, 100);
        set(p, Kind::cabinet, "hp_slope", 3);
        expect(energy(Kind::cabinet, p, 100) < shallow * .01, "cabinet highpass slope");
        p = defaults(Kind::cabinet);
        double original = energy(Kind::cabinet, p, 3000);
        set(p, Kind::cabinet, "extra1_on", 1);
        set(p, Kind::cabinet, "extra1_gain", -18);
        expect(energy(Kind::cabinet, p, 3000) < original * .05, "cabinet additional notch");
    }
    {
        // Skipping irrelevant reverb resets must never resurrect a tail when changing module kind.
        SlotDSP reused;
        reused.prepare(48000);
        auto rev = defaults(Kind::reverb), drive = defaults(Kind::drive);
        juce::AudioBuffer<float> b(2, 256), raw(2, 256);
        raw.clear();
        for (int pass = 0; pass < 2; ++pass)
        {
            for (int block = 0; block < 50; ++block)
            {
                b.clear();
                if (!block)
                {
                    b.setSample(0, 0, 1);
                    b.setSample(1, 0, 1);
                }
                reused.process(b, raw, Kind::reverb, rev.data(), 0, 0, 1, true, false, 120, nullptr);
            }
            reused.reset();
            b.clear();
            reused.process(b, raw, Kind::drive, drive.data(), 0, 0, 1, true, false, 120, nullptr);
            for (int block = 0; block < 100; ++block)
            {
                b.clear();
                reused.process(b, raw, Kind::reverb, rev.data(), 0, 0, 1, true, false, 120, nullptr);
                // The two-argument overload is (start, count), not (channel, count).
                const float peak = b.getMagnitude(0, 0, b.getNumSamples()),
                            rightPeak = b.getMagnitude(1, 0, b.getNumSamples());
                if (!(peak < 1.e-8f && rightPeak < 1.e-8f))
                    std::cerr << "Reverb reuse pass/block/peaks " << pass << '/' << block << '/' << peak
                              << '/' << rightPeak << '\n';
                expect(peak < 1.e-8f && rightPeak < 1.e-8f,
                       "reverb tail is cleared across reset and module-kind reuse");
            }
        }
    }
    std::cout << "v0.3 quality, transition and tone checks passed\n";
}
