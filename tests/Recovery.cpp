#include "../Source/Processor.h"
#include <iostream>
namespace
{
void check(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
void fill(juce::AudioBuffer<float> &b, int block)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int j = 0; j < b.getNumSamples(); ++j)
            b.setSample(c, j, .1f * std::sin((block * b.getNumSamples() + j) * .057f));
}
} // namespace
void recoveryChecks()
{
    using namespace ugc;
    juce::MidiBuffer midi;
    // Exercise the repair path independently of the processor's input guard.
    for (int ki = 1; ki < (int)Kind::count; ++ki)
    {
        const auto kind = (Kind)ki;
        SlotDSP dsp;
        dsp.prepare(48000, 1);
        std::vector<float> values;
        for (const auto &spec : specs(kind))
            values.push_back(spec.def);
        std::unique_ptr<IRBank> bank;
        if (kind == Kind::ir)
        {
            bank = std::make_unique<IRBank>(true);
            juce::AudioBuffer<float> impulse(2, 48000);
            impulse.clear();
            for (int c = 0; c < 2; ++c)
            {
                impulse.setSample(c, 0, .8f);
                impulse.setSample(c, 4096, .15f);
                impulse.setSample(c, 47999, .05f);
            }
            bank->a.loadImpulseResponse(std::move(impulse), 48000, juce::dsp::Convolution::Stereo::yes,
                                        juce::dsp::Convolution::Trim::no,
                                        juce::dsp::Convolution::Normalise::no);
            bank->a.prepare({48000, chunkSize, 2});
            bank->hasA = true;
        }
        juce::AudioBuffer<float> b(2, 64), detector(2, 64);
        double before = 0, after = 0;
        for (int block = 0; block < 800; ++block)
        {
            fill(b, block);
            if (block == 300)
                b.setSample(0, 7, std::numeric_limits<float>::quiet_NaN());
            detector.makeCopyOf(b, true);
            dsp.process(b, detector, kind, values.data(), 0, 0, 1, true, false, 120, bank.get());
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 64; ++j)
                    check(std::isfinite(b.getSample(c, j)), "slot fault output finite");
            if (block >= 200 && block < 300)
                before += b.getRMSLevel(0, 0, 64);
            if (block >= 700)
                after += b.getRMSLevel(0, 0, 64);
        }
        std::cout << name(kind) << " internal fault recovery: " << before << " -> " << after << std::endl;
        check(before > .001 && after > .001 && after < 50, "slot state must recover after numerical fault");
    }
    // A finite host sample can overflow after the input gain; NaN-only sanitising is insufficient.
    {
        UGCProcessor p;
        p.setValue("input", 24);
        p.prepareToPlay(48000, 64);
        juce::AudioBuffer<float> b(2, 64);
        double before = 0, after = 0;
        for (int block = 0; block < 800; ++block)
        {
            fill(b, block);
            if (block == 300)
                b.setSample(0, 7, std::numeric_limits<float>::max());
            p.processBlock(b, midi);
            if (block >= 200 && block < 300)
                before += b.getRMSLevel(0, 0, 64);
            if (block >= 700)
                after += b.getRMSLevel(0, 0, 64);
        }
        std::cout << "Finite input transient recovery: before=" << before << " after=" << after << std::endl;
        check(after > before * .8 && after < before * 1.2,
              "input transient must not latch permanent silence");
        p.releaseResources();
    }
    // Host bypass must retain the latency declared to the host, including mono-to-stereo.
    for (auto channels : {std::pair<int, int>{1, 1}, {1, 2}, {2, 2}})
        for (int quality = 0; quality < 4; ++quality)
        {
            UGCProcessor p;
            p.setPlayConfigDetails(channels.first, channels.second, 48000, 64);
            p.setValue("quality", (float)quality);
            p.prepareToPlay(48000, 64);
            juce::AudioBuffer<float> b(channels.second, 64);
            b.clear();
            b.setSample(0, 0, .25f);
            if (channels.first == 2)
                b.setSample(1, 0, .25f);
            p.processBlockBypassed(b, midi);
            const int latency = p.getLatencySamples();
            for (int c = 0; c < channels.second; ++c)
                for (int j = 0; j < 64; ++j)
                    check(b.getSample(c, j) == (j == latency ? .25f : 0.f),
                          "host bypass latency/channel mapping");
            for (int block = 0; block < 500; ++block)
            {
                fill(b, block);
                if (block < 300 && block % 7 < 3)
                {
                    if (block % 7 == 0)
                        p.reset(); // AU wrapper requests Reset on bypass entry.
                    p.processBlockBypassed(b, midi);
                }
                else
                    p.processBlock(b, midi);
                check(std::isfinite(b.getMagnitude(0, 64)), "bypass toggling finite output");
                if (block > 450)
                    check(b.getRMSLevel(0, 0, 64) > .0001f, "bypass resume audible");
            }
            p.releaseResources();
        }
    std::cout << "Host bypass, latency and recovery checks passed\n";
}
