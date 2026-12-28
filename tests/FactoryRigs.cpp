#include "../Source/Processor.h"
#include "../Source/FactoryRigs.h"
#include <iostream>
#include <fstream>

namespace
{
using namespace ugc;
constexpr int rate = 48000, block = 256;
void require(bool ok, const juce::String &message)
{
    if (!ok)
    {
        std::cerr << "Factory Rig: " << message << std::endl;
        std::exit(1);
    }
}
float param(UGCProcessor &p, const juce::String &key)
{
    auto *v = p.state.getRawParameterValue(key);
    require(v != nullptr, key);
    return v->load();
}
struct Energy
{
    double sum = 0, peak = 0;
    int n = 0;
    void add(double x)
    {
        sum += x * x;
        peak = std::max(peak, std::abs(x));
        ++n;
    }
    double rms() const { return 10 * std::log10(std::max(1.e-16, sum / std::max(n, 1))); }
    double db() const { return 20 * std::log10(std::max(1.e-8, peak)); }
};
// Fixed 48 kHz K-weighting. Report stereo mean energy, without LUFS gating.
struct KFilter
{
    double a = 0, b = 0, c = 0, d = 0;
    double process(double x)
    {
        const double y = 1.53512485958697 * x + a;
        a = -2.69169618940638 * x + 1.69065929318241 * y + b;
        b = 1.19839281085285 * x - .73248077421585 * y;
        const double z = y + c;
        c = -2 * y + 1.99004745483398 * z + d;
        d = y - .99007225036621 * z;
        return z;
    }
};
}

void factoryRigDI(const juce::File &root, int number, const juce::File &dir)
{
    require(rigs::position(number) >= 0 && dir.isDirectory(), "invalid rig or directory");
    auto files = root.getChildFile("Test Audio/DI").findChildFiles(juce::File::findFiles, false, "*.wav");
    files.sort();
    require(files.size() == 9, "expected nine original DI files");
    auto segments = juce::StringArray::fromLines(root.getChildFile("Test Audio/Analysis/Segments.csv").loadFileAsString());
    std::ofstream out(dir.getChildFile(juce::String(number) + ".csv").getFullPathName().toStdString());
    out << "id,name,file,output_dB,peak_dBFS,k_rms_dB,soft_dBFS,hard_dBFS,sustain_dBFS,riff_crest_dB,tail_dBFS\n";
    juce::WavAudioFormat wav;
    for (auto &file : files)
    {
        int start = 0, end = 0;
        for (const auto &line : segments)
        {
            auto fields = juce::StringArray::fromTokens(line, ",", "\"");
            if (fields[0] == file.getFileName() && fields[1] == juce::String::fromUTF8("저음 리프"))
            {
                start = juce::roundToInt(fields[2].getDoubleValue() * rate);
                end = juce::roundToInt(fields[3].getDoubleValue() * rate);
            }
        }
        require(end > start && start > 0, file.getFileName());
        std::unique_ptr<juce::AudioFormatReader> reader(wav.createReaderFor(file.createInputStream().release(), true));
        require(reader && reader->sampleRate == rate && reader->numChannels == 2 && reader->bitsPerSample == 24,
                file.getFileName());
        UGCProcessor p;
        p.factoryRig(number);
        require(p.factoryOrigin() == number, "recall failed");
        p.setPlayConfigDetails(2, 2, rate, block);
        p.prepareToPlay(rate, block);
        juce::AudioBuffer<float> buffer(2, block);
        juce::MidiBuffer midi;
        KFilter filters[2];
        Energy full, weighted, soft, hard, sustain, riff, tail;
        const int length = (int)reader->lengthInSamples;
        const bool preview = file.getFileName().startsWith("tele_neck");
        constexpr int clipStart = 40 * rate, clipLength = 10 * rate;
        juce::AudioBuffer<float> clip(2, preview ? clipLength : 0);
        for (int pos = 0; pos < length + 4 * rate; pos += block)
        {
            buffer.clear();
            if (pos < length)
                require(reader->read(&buffer, 0, std::min(block, length - pos), pos, true, true), "read");
            p.processBlock(buffer, midi);
            if (preview && pos < clipStart + clipLength && pos + block > clipStart)
            {
                const int first = std::max(pos, clipStart);
                const int last = std::min(pos + block, clipStart + clipLength);
                for (int ch = 0; ch < 2; ++ch)
                    clip.copyFrom(ch, first - clipStart, buffer, ch, first - pos, last - first);
            }
            for (int ch = 0; ch < 2; ++ch)
                for (int j = 0; j < block; ++j)
                {
                    int i = pos + j;
                    const auto x = buffer.getSample(ch, j);
                    if (!std::isfinite(x)) require(false, "nonfinite");
                    full.add(x);
                    auto y = filters[ch].process(x);
                    if (i >= 10 * rate && i < length) weighted.add(y);
                    if (i >= 12 * rate && i < 18 * rate) soft.add(x);
                    if (i >= 25 * rate && i < 28 * rate) hard.add(x);
                    if (i >= rate * 61 / 2 && i < rate * 73 / 2) sustain.add(x);
                    if (i >= start && i < end) riff.add(x);
                    if (i >= length && i < length + 4 * rate) tail.add(x);
                }
        }
        p.releaseResources();
        require(weighted.rms() > -90 && riff.db() > -90, "silent output");
        out << number << ',' << rigs::library[rigs::position(number)].name << ',' << file.getFileName()
            << ',' << param(p, "output") << ',' << full.db() << ',' << weighted.rms() << ',' << soft.rms()
            << ',' << hard.rms() << ',' << sustain.rms() << ',' << riff.db() - riff.rms() << ',' << tail.rms() << std::endl;
        require(out.good(), "write");
        if (preview)
        {
            // Fade only the exported excerpt edges. All measurements use the unmodified signal.
            clip.applyGainRamp(0, 480, 0, 1);
            clip.applyGainRamp(clipLength - 2400, 2400, 1, 0);
            auto target = dir.getChildFile(juce::String(number) + ".wav");
            juce::TemporaryFile tmp(target);
            std::unique_ptr<juce::OutputStream> stream = tmp.getFile().createOutputStream();
            auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                .withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));
            require(writer && writer->writeFromAudioSampleBuffer(clip, 0, clipLength), "preview write");
            writer.reset();
            require(tmp.overwriteTargetFileWithTemporary(), "preview replace");
        }
    }
}

void factoryRigChecks()
{
    static_assert(rigs::count == 31);
    std::array<int, 6> counts{};
    juce::StringArray names;
    double worstError = 0;
    int previous = -1;
    for (const auto &rig : rigs::library)
    {
        const int n = rig.number;
        require(n >= 0 && n < rigs::count && rigs::position(n) == names.size(), "duplicate ID");
        require(!names.contains(rig.name, true) && rig.group >= 0 && rig.group < 6, "invalid entry");
        require(rigs::step(previous, 1) == n, "next rig");
        require(rigs::step(n, -1) == (previous < 0 ? 30 : previous), "previous rig");
        previous = n;
        names.add(rig.name);
        ++counts[(size_t)rig.group];

        UGCProcessor p, restored;
        p.factoryRig(n);
        require(p.factoryOrigin() == n && param(p, "quality") == 1, rig.name);
        auto active = [&](int s) { return p.present(s) && param(p, commonId(s, "enabled")) > .5f; };
        require(active(3) && active(4), "amp/cab");
        if (n >= 4)
        {
            require(active(8) && p.kind(8) == Kind::preamp && param(p, id(4, Kind::cabinet, "mic_enabled")) == 1,
                    "cabinet and microphone preamp");
            auto order = p.order();
            auto pos = [&](int s) { return std::find(order.begin(), order.end(), s) - order.begin(); };
            require(pos(3) < pos(4) && pos(4) < pos(8) && pos(8) < pos(5), "recording chain order");
            if (n == 22)
                require(active(0) && active(9) && active(10) && p.kind(9) == Kind::eq && p.kind(10) == Kind::gate &&
                        pos(8) < pos(9) && pos(9) < pos(10) && param(p, id(10, Kind::gate, "source")) == 1,
                        "post EQ gate must follow DI");
            if (n == 29)
                require(active(6) && active(9) && active(10) && pos(6) < pos(9) && pos(9) < pos(10) &&
                        p.kind(9) == Kind::reverbPlus && p.kind(10) == Kind::reverbPlus &&
                        param(p, id(9, Kind::reverbPlus, "mode")) == plus::cloud &&
                        param(p, id(10, Kind::reverbPlus, "mode")) == plus::shimmer, "celestial layers");
            if (n == 30)
                require(active(1) && active(9) && active(2) && active(7) && pos(1) < pos(9) && pos(9) < pos(2) &&
                        param(p, id(9, Kind::reverbPlus, "mode")) == plus::reverse, "reverse into RAT");
        }
        juce::TemporaryFile file(".ugc");
        require(p.savePreset(file.getFile()).wasOk(), "save");
        restored.factoryRig(rigs::step(n, 1));
        require(restored.loadPreset(file.getFile()).wasOk() && restored.factoryOrigin() == -1 &&
                restored.order() == p.order(), "restore order and clear factory navigation");
        for (int s = 0; s < slots; ++s)
            require(p.kind(s) == restored.kind(s) && p.present(s) == restored.present(s), "slot identity");
        const auto &before = p.getParameters();
        const auto &after = restored.getParameters();
        require(before.size() == after.size(), "parameter count");
        for (int i = 0; i < before.size(); ++i)
            require(std::abs(before[i]->getValue() - after[i]->getValue()) < 1.e-5f, before[i]->getName(100));

        // Repeatable probe, including the delayed path and decay, from a fresh transport start.
        for (auto *proc : {&p, &restored})
            proc->prepareToPlay(rate, 64);
        juce::AudioBuffer<float> a(2, 64), b(2, 64);
        juce::MidiBuffer midi;
        Energy output;
        for (int frame = 0; frame < rate; frame += 64)
        {
            for (int j = 0; j < 64; ++j)
            {
                const int i = frame + j;
                const float sample = i < 12000 ? .09f * (float)(std::sin(.031 * i) + .25 * std::sin(.077 * i)) : 0;
                for (int ch : {0, 1})
                    a.setSample(ch, j, sample);
            }
            b.makeCopyOf(a, true);
            p.processBlock(a, midi);
            restored.processBlock(b, midi);
            for (int ch : {0, 1})
                for (int j = 0; j < 64; ++j)
                {
                    double x = a.getSample(ch, j), y = b.getSample(ch, j);
                    if (!std::isfinite(x) || !std::isfinite(y)) require(false, rig.name);
                    worstError = std::max(worstError, std::abs(x - y));
                    output.add(x);
                }
        }
        require(output.db() > -75 && worstError < 1.e-5, juce::String(rig.name) + " render " + juce::String(worstError, 9));
        p.releaseResources();
        restored.releaseResources();
    }
    require(counts == std::array<int, 6>{7, 5, 6, 5, 4, 4} && rigs::step(previous, 1) == 0, "library groups/wrap");
    std::cout << "Factory rigs: " << names.size() << " save/restore checks, maximum sample error " << worstError << std::endl;
}
