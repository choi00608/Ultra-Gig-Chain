#include "../Source/Processor.h"
#include <cstdlib>
#include <iostream>
#include <new>
namespace
{
thread_local bool insideCallback = false;
thread_local size_t callbackAllocations = 0, callbackDeletes = 0;
void require(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << message << "\n";
        std::exit(1);
    }
}
void process(UGCProcessor &p, juce::AudioBuffer<float> &b, juce::MidiBuffer &midi, bool bypass = false)
{
    insideCallback = true;
    if (bypass)
        p.processBlockBypassed(b, midi);
    else
        p.processBlock(b, midi);
    insideCallback = false;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            require(std::isfinite(b.getSample(c, i)), "stress output finite");
}
void fill(juce::AudioBuffer<float> &b, int64_t offset, double rate)
{
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample(
                c, i, .05f * (float)std::sin((offset + i) * juce::MathConstants<double>::twoPi * 110 / rate));
}
} // namespace
void *operator new(std::size_t bytes)
{
    if (insideCallback)
        ++callbackAllocations;
    if (auto *p = std::malloc(std::max((size_t)1, bytes)))
        return p;
    throw std::bad_alloc();
}
void *operator new[](std::size_t bytes)
{
    return ::operator new(bytes);
}
void operator delete(void *p) noexcept
{
    if (insideCallback && p)
        ++callbackDeletes;
    std::free(p);
}
void operator delete[](void *p) noexcept
{
    ::operator delete(p);
}
void realtimeChecks(const juce::File &root)
{
    using namespace ugc;
    callbackAllocations = callbackDeletes = 0;
    {
        UGCProcessor p;
        for (int i = 0; i < slots; ++i) p.remove(i);
        const int s = p.add(Kind::nam);
        auto models = root.getChildFile("vendor/NeuralAmpModelerCore-0.6.2/example_models");
        juce::MidiBuffer midi;
        for (auto file : {"wavenet_a1_standard.nam", "lstm.nam", "A2.nam"})
        {
            require(p.loadNAM(s, models.getChildFile(file)).isEmpty(), "load NAM model");
            p.setPlayConfigDetails(2, 2, 44100, 256);
            p.prepareToPlay(44100, 256);
            for (int n : {1, 7, 31, 64, 127, 256, 511})
            {
                juce::AudioBuffer<float> b(2, n);
                fill(b, 0, 44100);
                process(p, b, midi);
            }
            p.releaseResources();
        }
        require(!callbackAllocations && !callbackDeletes, "no callback new/delete during NAM inference");
    }
    {
        UGCProcessor p;
        p.factoryRig(3);
        p.factoryModule(4, 8);
        const int preamp = p.add(Kind::preamp);
        p.factoryModule(preamp, 5);
        const int sizes[] = {1, 7, 31, 64, 127, 256, 511, 1024};
        juce::AudioBuffer<float> b(2, 1024);
        juce::MidiBuffer midi;
        for (double rate : {44100., 48000., 96000., 192000.})
        {
            p.prepareToPlay(rate, 1024);
            int64_t offset = 0;
            for (int block = 0; block < 512; ++block)
            {
                int size = sizes[block % 8];
                b.setSize(2, size, false, false, true);
                fill(b, offset, rate);
                offset += size;
                if (block % 31 == 0)
                    p.placeBefore(4, block % 2 ? 2 : 6);
                if (block % 17 == 0)
                    p.setValue(id(3, Kind::amp, "s0_shape"), (float)(block % 4));
                if (block % 23 == 0)
                {
                    p.factoryModule(preamp, 3 + (block / 23) % 4);
                    p.setValue(id(preamp, Kind::preamp, "harm_amount"), .25f);
                    p.setValue(id(preamp, Kind::preamp, "harm_even"), (float)(block % 2));
                    p.setValue(id(preamp, Kind::preamp, "s0_drive"), (float)(block % 36));
                }
                if (block % 19 == 0)
                {
                    p.setValue(id(4, Kind::cabinet, "mic_count"), (float)(block % 2));
                    p.setValue(id(4, Kind::cabinet, "mic_response"), (float)((block / 19) % 2));
                    p.setValue(id(4, Kind::cabinet, "mic0_proximity"), (float)(block % 3));
                    p.setValue(id(4, Kind::cabinet, "mic1_offaxis"), (float)(block % 3));
                    p.setValue(id(4, Kind::cabinet, "mic1_angle"), (float)(block % 91));
                    p.setValue(id(4, Kind::cabinet, "speakers"), (float)(block % 2));
                    p.setValue(id(4, Kind::cabinet, "mic0_type"), (float)(block % 4));
                    p.setValue(id(4, Kind::cabinet, "mic0_distance"), (float)(1 + block % 200));
                    p.setValue(id(4, Kind::cabinet, "mic0_azimuth"), (float)(block % 360 - 180));
                    p.setValue(id(4, Kind::cabinet, "mic0_speaker"), (float)(block % 2));
                }
                if (block % 37 == 0)
                    b.setSample(0, 0, std::numeric_limits<float>::max());
                if (block % 41 == 0)
                    p.reset();
                process(p, b, midi, block >= 300 && block % 7 < 3);
            }
            std::cout << "Variable block sizes 1..1024 / " << rate << " Hz finite and allocation-free\n";
            p.releaseResources();
        }
    }
    {
        UGCProcessor p;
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
        p.prepareToPlay(48000, 64);
        juce::AudioBuffer<float> b(2, 64);
        juce::MidiBuffer midi;
        double steady = 0, transition = 0, maximum = 0;
        int steadyCount = 0, transitionCount = 0;
        for (int block = 0; block < 900; ++block)
        {
            if (block >= 300 && block % 32 == 0)
                p.placeBefore(block % 64 ? 0 : 15, block % 64 ? 15 : 0);
            fill(b, block * 64, 48000);
            process(p, b, midi);
            double cpu = p.cpuPercent.load();
            maximum = std::max(maximum, cpu);
            if (block >= 100 && block < 300)
            {
                steady += cpu;
                ++steadyCount;
            }
            if (block >= 300 && p.configurationPending.load())
            {
                transition += cpu;
                ++transitionCount;
            }
        }
        std::cout << "16 Drive x 4 stages x 8x / 48k / 64: steady " << steady / steadyCount
                  << "%, transition " << transition / std::max(1, transitionCount) << "%, peak " << maximum
                  << "% deadline\n";
    }
    {
        const auto file = root.getChildFile("build/stress-10s.wav");
        file.deleteFile();
        {
            juce::AudioBuffer<float> impulse(1, 480000);
            impulse.clear();
            impulse.setSample(0, 0, .8f);
            for (int i = 997; i < 480000; i += 997)
                impulse.setSample(0, i, .005f * (float)std::exp(-i / 120000.));
            juce::WavAudioFormat format;
            std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
            auto writer = format.createWriterFor(
                stream,
                juce::AudioFormatWriterOptions{}.withSampleRate(48000).withNumChannels(1).withBitsPerSample(
                    24));
            require(writer && writer->writeFromAudioSampleBuffer(impulse, 0, 480000),
                    "write maximum-length IR");
        }
        UGCProcessor p;
        for (int s = 0; s < slots; ++s)
            p.remove(s);
        int ir = p.add(Kind::ir);
        p.setValue(id(ir, Kind::ir, "length"), 10000);
        p.setValue(id(ir, Kind::ir, "engine"), 1);
        require(p.loadIR(ir, 0, file).isEmpty() && p.loadIR(ir, 1, file).isEmpty(), "load two 10-second IRs");
        p.prepareToPlay(48000, 64);
        juce::AudioBuffer<float> b(2, 64);
        juce::MidiBuffer midi;
        for (int block = 0; block < 200; ++block)
        {
            fill(b, block * 64, 48000);
            process(p, b, midi);
            juce::Thread::sleep(5);
        }
        require(p.status().contains("IR ready"), "maximum IR prepared");
        const auto initialKernels = p.irKernelUpdates[ir].load();
        double total = 0, peak = 0;
        for (int block = 0; block < 12000; ++block)
        {
            if (block == 3000 || block == 6000)
                p.setValue(id(ir, Kind::ir, "a_gain"), block == 3000 ? -3.f : 0.f);
            if (block == 9000)
                require(p.loadIR(ir, 0, file).isEmpty(), "reload long IR during allocation guard");
            fill(b, block * 64, 48000);
            process(p, b, midi);
            total += p.cpuPercent.load();
            peak = std::max(peak, (double)p.cpuPercent.load());
            if (block % 100 == 0)
                juce::Thread::sleep(1);
        }
        std::cout << "2 x 10s IR / efficient / 48k / 64 / 16 simulated seconds: mean " << total / 12000
                  << "% peak " << peak << "% deadline\n";
        for (int wait = 0; wait < 200 && p.irKernelUpdates[ir].load() == initialKernels; ++wait)
        {
            fill(b, (12000 + wait) * 64, 48000);
            process(p, b, midi);
            juce::Thread::sleep(5);
        }
        require(p.irKernelUpdates[ir].load() > initialKernels,
                "long IR reload adopted under allocation guard");
        p.releaseResources();
        file.deleteFile();
    }
    std::cout << "Audio callback C++ new/delete counts: " << callbackAllocations << " / " << callbackDeletes
              << "\n";
    require(callbackAllocations == 0 && callbackDeletes == 0,
            "no C++ allocation or destruction in tested audio callbacks");
}
