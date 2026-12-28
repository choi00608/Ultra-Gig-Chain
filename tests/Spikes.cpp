#include "../Source/Processor.h"
#include <ctime>
#include <iostream>
#include <mach/mach.h>
#include <numeric>
namespace
{
using namespace ugc;
struct Measurement
{
    double wall = 0, cpu = 0;
    int block = 0, phase = 0;
};
void require(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
struct ThreadClock
{
    mach_port_t thread = mach_thread_self();
    ~ThreadClock()
    {
        mach_port_deallocate(mach_task_self(), thread);
    }
    double seconds() const
    {
        thread_extended_info_data_t info{};
        mach_msg_type_number_t count = THREAD_EXTENDED_INFO_COUNT;
        require(thread_info(thread, THREAD_EXTENDED_INFO, (thread_info_t)&info, &count) == KERN_SUCCESS,
                "Mach thread CPU timer available");
        return (info.pth_user_time + info.pth_system_time) * 1.e-9;
    }
};
void report(const char *name, const std::vector<Measurement> &data)
{
    std::vector<double> walls, cpus;
    int missed = 0;
    for (auto &m : data)
    {
        walls.push_back(m.wall);
        cpus.push_back(m.cpu);
        missed += m.wall > 100;
    }
    std::sort(walls.begin(), walls.end());
    std::sort(cpus.begin(), cpus.end());
    auto summary = [](const std::vector<double> &v)
    {
        std::cout << std::accumulate(v.begin(), v.end(), 0.) / v.size() << " / " << v[v.size() * 99 / 100]
                  << " / " << v[v.size() * 999 / 1000] << " / " << v.back();
    };
    std::cout << name << " count=" << data.size() << " wall mean/p99/p99.9/max=";
    summary(walls);
    std::cout << " cpu=";
    summary(cpus);
    std::cout << " missed=" << missed << '\n';
    auto sorted = data;
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a.wall > b.wall; });
    for (size_t i = 0; i < std::min(size_t(5), sorted.size()); ++i)
    {
        auto &m = sorted[i];
        std::cout << "  block " << m.block << " phase " << m.phase << " wall " << m.wall << " cpu " << m.cpu
                  << '\n';
    }
}
void fill(juce::AudioBuffer<float> &b, int64_t offset)
{
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample(c, i,
                        .08f * std::sin((offset + i) * (.014f + c * .003f)) +
                            .02f * std::cos((offset + i) * .213f));
}
void maximal(UGCProcessor &p)
{
    juce::MemoryBlock state;
    p.getStateInformation(state);
    auto tree = juce::ValueTree::readFromData(state.getData(), state.getSize());
    for (auto node : tree.getChildWithName("GRAPH"))
    {
        node.setProperty("kind", (int)Kind::drive, nullptr);
        node.setProperty("visible", true, nullptr);
    }
    state.reset();
    {
        juce::MemoryOutputStream stream(state, false);
        tree.writeToStream(stream);
    }
    p.setStateInformation(state.getData(), (int)state.getSize());
    p.setValue("quality", 3);
    for (int s = 0; s < slots; ++s)
    {
        p.setValue(commonId(s, "enabled"), 1);
        p.setValue(commonId(s, "mix"), 1);
        p.setValue(id(s, Kind::drive, "stages"), 4);
        p.setValue(id(s, Kind::drive, "harm_amount"), .25f);
    }
}
} // namespace
void spikeChecks(const juce::File &root, const juce::String &selection)
{
    ThreadClock clock;
    std::cout
        << "48k/64, wall=callback timer; cpu=Mach thread timer including instrumentation; phase 0=first 32, "
           "1=steady, 2=transition, 3=IR edit.\n";
    for (int scenario = 0; scenario < 3; ++scenario)
    {
        if (selection.isNotEmpty() && selection.getIntValue() != scenario)
            continue;
        for (bool worker : {true, false})
        {
            UGCProcessor p;
            int ir = -1;
            juce::File file;
            if (scenario == 0)
            {
                p.factoryRig(3);
                p.setValue("quality", 3);
                p.analysedSlot = 0;
            }
            if (scenario == 1)
                maximal(p);
            if (scenario == 2)
            {
                file = root.getChildFile("build/spike-ir.wav");
                file.deleteFile();
                juce::AudioBuffer<float> impulse(2, 480000);
                juce::Random rng(1234);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 480000; ++i)
                        impulse.setSample(
                            c, i, i == 0 ? .8f : (rng.nextFloat() - .5f) * .002f * std::exp(-i / 120000.f));
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
                auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                                                              .withSampleRate(48000)
                                                              .withNumChannels(2)
                                                              .withBitsPerSample(24));
                require(writer && writer->writeFromAudioSampleBuffer(impulse, 0, 480000), "write IR");
                writer.reset();
                for (int s = 0; s < slots; ++s)
                    p.remove(s);
                ir = p.add(Kind::ir);
                p.setValue(id(ir, Kind::ir, "engine"), 1);
                p.setValue(id(ir, Kind::ir, "length"), 10000);
                require(p.loadIR(ir, 0, file).isEmpty() && p.loadIR(ir, 1, file).isEmpty(), "load IR pair");
            }
            p.prepareToPlay(48000, 64);
            juce::AudioBuffer<float> b(2, 64);
            juce::MidiBuffer midi;
            if (scenario == 2)
                for (int i = 0; i < 1000; ++i)
                {
                    fill(b, i * 64);
                    p.processBlock(b, midi);
                    juce::Thread::sleep(1);
                }
            if (scenario == 2)
                require(p.irKernelUpdates[ir].load() > 0, "profile starts with adopted IR");
            if (!worker)
                p.releaseResources(); // Diagnostic only: same DSP, no concurrent asset/tuner worker.
            std::vector<Measurement> measurements;
            measurements.reserve(4500);
            for (int block = 0; block < 4500; ++block)
            {
                bool transition = scenario == 1 && block >= 500 && block % 128 == 0;
                if (transition)
                    p.placeBefore(block % 256 ? 0 : 15, block % 256 ? 15 : 0);
                if (scenario == 2 && worker && block == 2000)
                    require(p.loadIR(ir, 0, file).isEmpty(), "replace IR");
                if (scenario == 2 && block == 3000)
                    p.setValue(id(ir, Kind::ir, "a_gain"), -6);
                fill(b, block * 64);
                const double before = clock.seconds();
                p.processBlock(b, midi);
                const double after = clock.seconds();
                Measurement m{p.cpuPercent.load(), (after - before) * 48000 / 64 * 100, block,
                              block < 32                                ? 0
                              : transition || p.transitionActive.load() ? 2
                              : scenario == 2 && block >= 2000          ? 3
                                                                        : 1};
                measurements.push_back(m);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 64; ++i)
                        require(std::isfinite(b.getSample(c, i)), "finite profiled output");
                juce::Thread::sleep(1);
            }
            if (scenario == 2 && worker)
                require(p.irKernelUpdates[ir].load() > 1, "profile includes adopted replacement IR");
            auto name = juce::String(scenario == 0   ? "Wide Space + analyser"
                                     : scenario == 1 ? "16 Drive 8x"
                                                     : "2 stereo 10s IR") +
                        (worker ? " worker ON" : " worker OFF");
            report(name.toRawUTF8(), measurements);
            for (int phase = 0; phase < 4; ++phase)
            {
                std::vector<Measurement> subset;
                for (auto &m : measurements)
                    if (m.phase == phase)
                        subset.push_back(m);
                if (!subset.empty())
                    report((name + " phase " + juce::String(phase)).toRawUTF8(), subset);
            }
            std::cout << std::flush;
            p.releaseResources();
            if (file.existsAsFile())
                file.deleteFile();
        }
    }
}
