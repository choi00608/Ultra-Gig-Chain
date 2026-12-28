#include "../Source/PresetFiles.h"
#include <iostream>

namespace
{
using namespace ugc;
using juce::File;
using juce::Result;
using juce::String;
using juce::ValueTree;

void expect(bool condition, const String &label)
{
    if (!condition)
    {
        std::cerr << "FAIL preset: " << label << std::endl;
        std::exit(1);
    }
}
void success(Result r)
{
    expect(r.wasOk(), r.getErrorMessage());
}
void rejected(Result r, const String &reason)
{
    expect(r.failed() && r.getErrorMessage().containsIgnoreCase(reason),
           "Expected " + reason + ", received " + r.getErrorMessage());
}
void writeFixture(ValueTree tree, const File &file, int truncate = 0)
{
    juce::MemoryOutputStream bytes;
    tree.writeToStream(bytes);
    expect(file.replaceWithData(bytes.getData(), bytes.getDataSize() - truncate), "fixture file");
}
void longWavs()
{
    juce::TemporaryFile wav(".wav"), module(".ugcp"), rig(".ugc");
    {
        juce::WavAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream = wav.getFile().createOutputStream();
        auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                                                      .withSampleRate(192000).withNumChannels(2).withBitsPerSample(32));
        juce::AudioBuffer<float> block(2, 19200);
        block.clear();
        block.setSample(0, 0, .7f);
        block.setSample(1, 200, .5f);
        for (int i = 0; i < 100; ++i)
            expect(writer && writer->writeFromAudioSampleBuffer(block, 0, block.getNumSamples()), "long WAV");
    }
    UGCProcessor p;
    const auto slot = p.add(Kind::ir);
    for (int w = 0; w < 2; ++w)
        expect(p.loadIR(slot, w, wav.getFile()).isEmpty(), "load WAV");
    for (bool whole : {false, true})
    {
        const auto &file = whole ? rig.getFile() : module.getFile();
        auto type = whole ? Kind::empty : Kind::ir;
        int s = whole ? -1 : slot;
        auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
        auto run = [](PresetTask &task)
        {
            expect(task.startThread(juce::Thread::Priority::low) && task.waitForThreadToExit(30000) &&
                   task.done.load(), "worker completion");
            success(task.result);
        };
        PresetTask save(file, type, s, p.rigGeneration(), true);
        const auto t0 = now();
        success(save.data.capture(p, s));
        const auto t1 = now();
        p.clearIR(slot, 0);
        const auto t2 = now();
        run(save);
        const auto t3 = now();
        PresetTask open(file, type, s, p.rigGeneration(), false);
        run(open);
        const auto t4 = now();
        expect(p.irName(slot, 0) != wav.getFile().getFileName(), "no early apply");
        success(open.data.apply(p, s));
        const auto t5 = now();
        for (int w = 0; w < 2; ++w)
            expect(p.irName(slot, w) == wav.getFile().getFileName(), "IR restored");
        std::cout << "Preset " << file.getFileExtension() << " " << file.getSize()
                  << " bytes, ms capture=" << t1-t0 << " write=" << t3-t2
                  << " read=" << t4-t3 << " apply=" << t5-t4 << std::endl;
    }
    expect(p.duplicate(slot) >= 0, "double IR");
    int third = p.add(Kind::ir);
    expect(third >= 0, "third IR");
    rejected(p.loadModule(third, module.getFile()), "64 MiB");
    expect(p.irName(third, 0) != wav.getFile().getFileName(), "no partial over-budget recall");
}
}

void presetFileChecks(const juce::File &root, bool measure)
{
    UGCProcessor p;
    const int ir = p.add(Kind::ir);
    juce::TemporaryFile module(".ugcp"), rig(".ugc"), bad(".ugcp");
    const auto &m = module.getFile(), &r = rig.getFile(), &b = bad.getFile();
    success(p.saveModule(0, m));
    success(p.saveModule(0, m));
    success(p.savePreset(r));
    rejected(p.loadModule(2, m), "Gate");
    rejected(p.loadModule(0, r), "whole rig");
    rejected(p.loadPreset(m), "pedal preset");
    rejected(p.loadPreset(b), "not found");
    rejected(p.savePreset(b.getChildFile("missing.ugc")), "existing folder");
    rejected(p.saveModule(0, r.getParentDirectory()), "existing folder");
    expect(b.create().wasOk(), "empty");
    rejected(p.loadPreset(b), "empty");
    expect(b.replaceWithText("keep") && b.setReadOnly(true), "read-only fixture");
    if (!b.hasWriteAccess())
    {
        rejected(p.saveModule(0, b), "permission");
        expect(b.loadFileAsString() == "keep", "failed save preserves previous file");
        std::cout << "Read-only overwrite rejected" << std::endl;
    }
    expect(b.setReadOnly(false), "restore fixture access");
    juce::FileInputStream moduleIn(m), rigIn(r);
    auto gear = ValueTree::readFromStream(moduleIn), chain = ValueTree::readFromStream(rigIn);
    const auto threshold = id(0, Kind::gate, "threshold");
    p.setValue(threshold, -36);
    p.placeBefore(3, 1);
    auto order = p.order();
    const auto generation = p.rigGeneration();
    writeFixture(gear, b, 1);
    rejected(p.loadModule(0, b), "damaged");
    for (auto invalid : {juce::var(66), juce::var("-39"), juce::var(std::numeric_limits<double>::infinity()),
                         juce::var(std::numeric_limits<double>::quiet_NaN())})
    {
        auto t = gear.createCopy();
        t.setProperty("threshold", invalid, nullptr);
        writeFixture(t, b);
        rejected(p.loadModule(0, b), "invalid value");
    }
    for (auto key : {"common_input", "threshold"})
    {
        auto t = gear.createCopy();
        t.removeProperty(key, nullptr);
        writeFixture(t, b);
        rejected(p.loadModule(0, b), "incomplete");
    }
    auto choice = gear.createCopy();
    choice.setProperty("common_enabled", .5, nullptr);
    writeFixture(choice, b);
    rejected(p.loadModule(0, b), "invalid value");
    ValueTree asset("UGC_MODULE");
    asset.setProperty("kind", (int)Kind::ir, nullptr);
    asset.setProperty("file1", "마이크.wav", nullptr);
    writeFixture(asset, b);
    rejected(p.loadModule(ir, b), "missing");
    asset.setProperty("wav1", "33554433.", nullptr);
    writeFixture(asset, b);
    rejected(p.loadModule(ir, b), "32 MiB");
    asset.setProperty("wav1", "3.!!!!", nullptr);
    writeFixture(asset, b);
    rejected(p.loadModule(ir, b), "damaged WAV");
    writeFixture(chain, b, 1);
    rejected(p.loadPreset(b), "damaged");
    auto graph = chain.getChildWithName("GRAPH");
    auto orderText = graph["order"].toString();
    graph.setProperty("order", "x" + orderText.substring(1), nullptr);
    writeFixture(chain, b);
    rejected(p.loadPreset(b), "signal order");
    auto clean = [&]
    {
        juce::FileInputStream in(r);
        return ValueTree::readFromStream(in);
    };
    chain = clean();
    chain.getChildWithName("GRAPH").getChild(0).removeProperty("index", nullptr);
    writeFixture(chain, b);
    rejected(p.loadPreset(b), "slots");
    chain = clean();
    chain.setProperty("schema", 2, nullptr);
    writeFixture(chain, b);
    rejected(p.loadPreset(b), "version");
    chain = clean();
    chain.appendChild(chain.getChildWithProperty("id", "output").createCopy(), nullptr);
    writeFixture(chain, b);
    rejected(p.loadPreset(b), "duplicate");
    chain = clean();
    chain.removeChild(chain.getChildWithProperty("id", "input"), nullptr);
    writeFixture(chain, b);
    rejected(p.loadPreset(b), "missing");
    chain = clean();
    chain.getChildWithProperty("id", "output").setProperty("value", -123, nullptr);
    writeFixture(chain, b);
    rejected(p.loadPreset(b), "invalid value");
    expect(p.order() == order && p.rigGeneration() == generation &&
           std::abs(p.state.getRawParameterValue(threshold)->load() + 36) < .001f, "failures leave chain untouched");
    success(p.loadModule(0, m));
    success(p.loadPreset(r));
    expect(p.rigGeneration() == generation + 1, "successful recall");
    auto fixtures = root.getChildFile("Test Audio/Analysis/Chain/Rigs").findChildFiles(File::findFiles, false, "*.ugc");
    for (const auto &fixture : fixtures)
        success(p.loadPreset(fixture));
    std::cout << "Preset file validation passed, legacy rigs=" << fixtures.size() << std::endl;
    if (measure)
        longWavs();
}
