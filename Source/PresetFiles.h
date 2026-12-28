#pragma once
#include "Processor.h"

// Capture/apply run on the caller's thread. File IO, encoding and decoding only touch
// this detached snapshot, so the editor can run them without accessing live controls.
struct UGCProcessor::PresetData
{
    explicit PresetData(ugc::Kind expectedKind = ugc::Kind::empty) : expected(expectedKind) {}
    juce::Result capture(UGCProcessor &, int slot);
    juce::Result read(const juce::File &);
    juce::Result write(const juce::File &);
    juce::Result apply(UGCProcessor &, int slot);
    juce::Result decode(const void *, size_t);
    void encode(juce::OutputStream &);

  private:
    bool rig() const { return expected == ugc::Kind::empty; }
    const ugc::Kind expected;
    juce::ValueTree tree;
    std::array<std::array<Asset, 2>, ugc::slots> files;
    std::array<int, ugc::slots> kinds{};
    std::array<bool, ugc::slots> shown{};
    uint64_t packed = 0;
    size_t total = 0;
    bool ready = false;
};

namespace ugc
{
// No processor or component references cross this thread boundary.
struct PresetTask final : juce::Thread
{
    PresetTask(juce::File path, Kind type, int target, unsigned generation, bool save)
        : Thread("UGC preset file"), data(type), file(std::move(path)), kind(type), slot(target),
          rigGeneration(generation), saving(save) {}
    ~PresetTask() override { stopThread(-1); }
    void run() override
    {
        result = saving ? data.write(file) : data.read(file);
        done.store(true);
    }
    UGCProcessor::PresetData data;
    const juce::File file;
    const Kind kind;
    const int slot;
    const unsigned rigGeneration;
    const bool saving;
    juce::Result result = juce::Result::ok();
    std::atomic<bool> done{false};
};
}
