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
    const auto sum = std::accumulate(times.begin(), times.end(), 0.);
    std::sort(times.begin(), times.end());
    std::cout << name << ": mean " << sum / times.size() << "%, p99 " << times[times.size() * 99 / 100]
              << "%, max " << times.back() << "% deadline\n";
}
void fill(juce::AudioBuffer<float> &b, int64_t offset)
{
    for (int c = 0; c < 2; ++c)
        for (int j = 0; j < b.getNumSamples(); ++j)
            b.setSample(c, j,
                        .08f * std::sin((offset + j) * (.014f + c * .003f)) +
                            .02f * std::cos((offset + j) * .213f));
}
} // namespace
void performanceChecks(const juce::File &root, bool capture)
{
#if defined(__aarch64__)
    const char *arch = "arm64";
#else
    const char *arch = "x86_64";
#endif
    auto fixture = root.getChildFile("build/optimization-reference-" + juce::String(arch) + ".bin");
    std::unique_ptr<juce::FileOutputStream> output;
    std::unique_ptr<juce::FileInputStream> input;
    if (capture)
    {
        fixture.deleteFile();
        output = fixture.createOutputStream();
        require(output != nullptr, "open reference output");
    }
    else
    {
        input = fixture.createInputStream();
        require(input != nullptr, "open reference input");
    }
    float maxError = 0;
    double squaredError = 0;
    size_t samples = 0;
    for (double rate : {48000., 96000.})
        for (int quality : {1, 3})
            for (int ki = 1; ki < (int)Kind::count; ++ki)
            {
                Kind kind = (Kind)ki;
                if (kind == Kind::ir)
                    continue;
                SlotDSP dsp;
                dsp.prepare(rate, quality);
                std::vector<float> values;
                for (const auto &s : specs(kind))
                    values.push_back(s.def);
                juce::AudioBuffer<float> b(2, 256), raw(2, 256);
                int64_t offset = 0;
                const int sizes[] = {64, 127, 256, 7, 31};
                for (int block = 0; block < 400; ++block)
                {
                    // Exercise neutral filters, continuous automation, structure changes and reset.
                    if (block == 80 || block == 160 || block == 240)
                        for (size_t z = 0; z < values.size(); ++z)
                        {
                            const auto &s = specs(kind)[z];
                            if (s.version >= 6)
                                continue; // Compare the legacy path; new pickup behavior has dedicated
                                          // checks.
                            if (block == 240)
                                values[z] = s.def;
                            else if (s.step == 0)
                                values[z] = s.def * .7f + (block == 80 ? s.lo : s.hi) * .3f;
                            else if ((z % 3) == 0)
                                values[z] = block == 80 ? s.lo : s.hi;
                        }
                    if (block == 320)
                        dsp.reset();
                    int n = sizes[block % 5];
                    b.setSize(2, n, false, false, true);
                    raw.setSize(2, n, false, false, true);
                    fill(b, offset);
                    offset += n;
                    raw.makeCopyOf(b, true);
                    juce::ScopedNoDenormals noDenormals;
                    dsp.process(b, raw, kind, values.data(), 0, -3, .7f, block < 350 || block >= 370, false,
                                123, nullptr);
                    for (int c = 0; c < 2; ++c)
                        for (int j = 0; j < n; ++j)
                        {
                            float v = b.getSample(c, j);
                            require(std::isfinite(v), "finite differential output");
                            if (capture)
                                output->writeFloat(v);
                            else
                            {
                                require(!input->isExhausted(), "reference length");
                                float error = std::abs(v - input->readFloat());
                                maxError = std::max(maxError, error);
                                squaredError += error * error;
                                ++samples;
                            }
                        }
                }
            }
    if (!capture)
    {
        require(input->isExhausted(), "no extra reference samples");
        std::cout << "DSP differential max " << maxError << ", RMS " << std::sqrt(squaredError / samples)
                  << " across " << samples << " samples\n";
        require(maxError < 1.e-6f, "optimized effects preserve reference output");
    }
    else
        std::cout << "Reference captured " << arch << '\n';
    {
        UGCProcessor p;
        p.factoryRig(3);
        p.setValue("quality", 3);
        p.prepareToPlay(48000, 64);
        juce::AudioBuffer<float> b(2, 64);
        juce::MidiBuffer midi;
        std::vector<double> times;
        for (int block = 0; block < 3000; ++block)
        {
            fill(b, block * 64);
            p.processBlock(b, midi);
            if (block >= 500)
                times.push_back(p.cpuPercent.load());
        }
        report("Wide Space rig 8x / 48k / 64", times);
    }
    const auto a = root.getChildFile("build/perf-ir-a.wav"), bfile = root.getChildFile("build/perf-ir-b.wav");
    for (int variant = 0; variant < 2; ++variant)
    {
        auto file = variant ? bfile : a;
        file.deleteFile();
        juce::AudioBuffer<float> impulse(2, 480000);
        impulse.clear();
        juce::Random rng(1234 + variant);
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < impulse.getNumSamples(); ++j)
                impulse.setSample(c, j,
                                  j == 0 ? .8f : (rng.nextFloat() - .5f) * .002f * std::exp(-j / 120000.f));
        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        auto writer = format.createWriterFor(
            stream,
            juce::AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(2).withBitsPerSample(24));
        require(writer && writer->writeFromAudioSampleBuffer(impulse, 0, impulse.getNumSamples()),
                "write IR benchmark");
    }
    {
        UGCProcessor p;
        for (int s = 0; s < slots; ++s)
            p.remove(s);
        const int ir = p.add(Kind::ir);
        p.setValue(id(ir, Kind::ir, "length"), 10000);
        p.setValue(id(ir, Kind::ir, "engine"), 1);
        p.setValue(id(ir, Kind::ir, "balance"), .5f);
        require(p.loadIR(ir, 0, a).isEmpty() && p.loadIR(ir, 1, a).isEmpty(), "load benchmark IRs");
        p.prepareToPlay(48000, 64);
        juce::AudioBuffer<float> b(2, 64);
        juce::MidiBuffer midi;
        std::vector<double> times[3];
        uint64_t beforeEdit = 0;
        for (int block = 0; block < 4500; ++block)
        {
            if (block == 2000)
            {
                beforeEdit = p.irKernelUpdates[ir].load();
                require(beforeEdit > 0, "initial IR adopted");
                p.setValue(id(ir, Kind::ir, "a_gain"), -6);
            }
            if (block == 3000)
            {
                require(p.irKernelUpdates[ir].load() == beforeEdit, "IR gain edit does not rebuild kernels");
                require(p.loadIR(ir, 0, bfile).isEmpty() && p.loadIR(ir, 1, bfile).isEmpty(),
                        "replace both long IR files");
            }
            fill(b, block * 64);
            p.processBlock(b, midi);
            if (block >= 1000)
                times[block < 2000 ? 0 : block < 3000 ? 1 : 2].push_back(p.cpuPercent.load());
            // Give the preparation worker time to run; comparisons use the same pacing.
            juce::Thread::sleep(1);
        }
        require(p.status().contains("IR ready"), "IR replacement prepared");
        require(p.irKernelUpdates[ir].load() > beforeEdit, "replacement kernel adopted by audio path");
        report("2 x stereo 10s IR steady", times[0]);
        report("IR gain edit", times[1]);
        report("IR file replacement", times[2]);
    }
    a.deleteFile();
    bfile.deleteFile();
}
