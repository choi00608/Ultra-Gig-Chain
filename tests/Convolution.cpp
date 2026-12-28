#include "../Source/Processor.h"
#include <iostream>
#include <numeric>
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
void report(const char *name, std::vector<double> times)
{
    double sum = std::accumulate(times.begin(), times.end(), 0.);
    std::sort(times.begin(), times.end());
    std::cout << name << ": mean " << sum / times.size() << "%, p99 " << times[times.size() * 99 / 100]
              << "%, max " << times.back() << "% deadline\n";
}
} // namespace
void convolutionChecks()
{
    using namespace ugc;
    float maximum = 0;
    // Nonzero/staggered epochs, stereo, boundaries, resampling, odd sizes, history wrap and reset.
    for (bool mode : {false, true})
        for (double rate : {44100., 48000., 96000., 192000.})
            for (int length : {511, 512, 513, 2047, 2048, 2049, 3072, 16391})
            {
                IRConvolver efficient(mode, (length % 4) * 320 + 64);
                juce::dsp::Convolution reference(juce::dsp::Convolution::NonUniform{mode ? 1024 : 0});
                juce::Random random(42 + length);
                juce::AudioBuffer<float> ir(2, length);
                for (int c = 0; c < 2; ++c)
                    for (int j = 0; j < length; ++j)
                        ir.setSample(c, j, .005f * (random.nextFloat() - .5f));
                ir.setSample(0, 0, .5f);
                ir.setSample(1, 0, -.25f);
                ir.setSample(0, length - 1, .1f);
                ir.setSample(1, length - 1, -.1f);
                juce::AudioBuffer<float> copy;
                copy.makeCopyOf(ir);
                efficient.loadImpulseResponse(std::move(copy), 48000, juce::dsp::Convolution::Stereo::yes,
                                              juce::dsp::Convolution::Trim::no,
                                              juce::dsp::Convolution::Normalise::no);
                reference.loadImpulseResponse(std::move(ir), 48000, juce::dsp::Convolution::Stereo::yes,
                                              juce::dsp::Convolution::Trim::no,
                                              juce::dsp::Convolution::Normalise::no);
                efficient.prepare({rate, 256, 2});
                reference.prepare({rate, 256, 2});
                require(efficient.getLatency() == 0, "efficient convolution adds no latency");
                juce::AudioBuffer<float> a(2, 256), b(2, 256);
                const int sizes[] = {1, 7, 31, 64, 127, 256};
                const int total = (int)(length * rate / 48000 * 3 + 8192);
                for (int pass = 0; pass < 2; ++pass)
                {
                    if (pass)
                    {
                        efficient.reset();
                        reference.reset();
                    }
                    for (int block = 0, rendered = 0; rendered < total; ++block)
                    {
                        int n = sizes[block % 6];
                        a.setSize(2, n, false, false, true);
                        b.setSize(2, n, false, false, true);
                        for (int c = 0; c < 2; ++c)
                            for (int j = 0; j < n; ++j)
                                a.setSample(c, j,
                                            pass ? (block == 0 && j == 0 ? 1.f : 0.f)
                                                 : (random.nextFloat() - .5f) * .2f);
                        b.makeCopyOf(a, true);
                        juce::dsp::AudioBlock<float> ab(a), bb(b);
                        juce::dsp::ProcessContextReplacing<float> ac(ab), bc(bb);
                        efficient.process(ac);
                        reference.process(bc);
                        for (int c = 0; c < 2; ++c)
                            for (int j = 0; j < n; ++j)
                            {
                                require(std::isfinite(a.getSample(c, j)), "convolution output finite");
                                maximum = std::max(maximum, std::abs(a.getSample(c, j) - b.getSample(c, j)));
                            }
                        rendered += n;
                    }
                }
            }
    std::cout << "Partitioned IR reference maximum error " << maximum << '\n';
    require(maximum < 1.e-5f, "efficient IR matches JUCE reference across rates/boundaries/reset");
    // Test a full 10-second dense stereo kernel after the history is completely populated.
    for (bool mode : {false, true})
    {
        IRConvolver efficient(mode);
        juce::dsp::Convolution reference(juce::dsp::Convolution::NonUniform{mode ? 1024 : 0});
        juce::AudioBuffer<float> impulse(2, 480000);
        juce::Random random(2026);
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 480000; ++j)
                impulse.setSample(c, j, .002f * (random.nextFloat() - .5f) * std::exp(-j / 120000.f));
        impulse.setSample(0, 0, .7f);
        impulse.setSample(1, 0, .6f);
        juce::AudioBuffer<float> copy;
        copy.makeCopyOf(impulse);
        efficient.loadImpulseResponse(std::move(copy), 48000, juce::dsp::Convolution::Stereo::yes,
                                      juce::dsp::Convolution::Trim::no,
                                      juce::dsp::Convolution::Normalise::no);
        reference.loadImpulseResponse(std::move(impulse), 48000, juce::dsp::Convolution::Stereo::yes,
                                      juce::dsp::Convolution::Trim::no,
                                      juce::dsp::Convolution::Normalise::no);
        efficient.prepare({48000, 256, 2});
        reference.prepare({48000, 256, 2});
        juce::AudioBuffer<float> a(2, 64), b(2, 64);
        std::vector<double> before, after;
        float denseError = 0;
        for (int block = 0; block < 11000; ++block)
        {
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 64; ++j)
                    a.setSample(c, j, .1f * (random.nextFloat() - .5f));
            b.makeCopyOf(a, true);
            juce::dsp::AudioBlock<float> ab(a), bb(b);
            juce::dsp::ProcessContextReplacing<float> ac(ab), bc(bb);
            const auto start = juce::Time::getHighResolutionTicks();
            efficient.process(ac);
            const auto middle = juce::Time::getHighResolutionTicks();
            reference.process(bc);
            const auto end = juce::Time::getHighResolutionTicks();
            if (block >= 8000)
            {
                after.push_back(juce::Time::highResolutionTicksToSeconds(middle - start) * 48000 / 64 * 100);
                before.push_back(juce::Time::highResolutionTicksToSeconds(end - middle) * 48000 / 64 * 100);
            }
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 64; ++j)
                    denseError = std::max(denseError, std::abs(a.getSample(c, j) - b.getSample(c, j)));
        }
        std::cout << "Dense 10s stereo IR max error " << denseError << '\n';
        require(denseError < 1.e-5f, "dense full-history IR response preserved");
        report(mode ? "Full-history old JUCE efficient" : "Full-history old JUCE uniform", before);
        report(mode ? "Full-history distributed efficient" : "Full-history distributed uniform", after);
    }
    // Gain/polarity automation must retain already-excited tail, with a smooth 20 ms level ramp.
    IRBank bank(true);
    juce::AudioBuffer<float> echo(1, 6000);
    echo.clear();
    echo.setSample(0, 4800, 1);
    bank.a.loadImpulseResponse(std::move(echo), 48000, juce::dsp::Convolution::Stereo::yes,
                               juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    bank.a.prepare({48000, 256, 2});
    bank.hasA = true;
    std::vector<float> values;
    for (const auto &s : specs(Kind::ir))
        values.push_back(s.def);
    juce::AudioBuffer<float> out(2, 64);
    float peak = 0;
    for (int block = 0; block < 100; ++block)
    {
        out.clear();
        if (!block)
        {
            out.setSample(0, 0, 1);
            out.setSample(1, 0, 1);
        }
        if (block == 20)
        {
            values[1] = -6;
            values[3] = 1;
        }
        bank.render(out, values.data());
        if (block == 75)
            peak = out.getSample(0, 0);
    }
    require(std::abs(peak + juce::Decibels::decibelsToGain(-6.f)) < 1.e-5f,
            "IR gain/polarity preserves delayed tail");
    std::cout << "Distributed convolution and live IR level checks passed\n";
}
