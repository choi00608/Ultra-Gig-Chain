#pragma once
#include "Dsp.h"
#include <juce_audio_formats/juce_audio_formats.h>
class UGCProcessor final : public juce::AudioProcessor, private juce::Thread, private juce::AsyncUpdater
{
  public:
    UGCProcessor();
    ~UGCProcessor() override;
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    void processBlockBypassed(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    bool isBusesLayoutSupported(const BusesLayout &) const override;
    const juce::String getName() const override
    {
        return "Ultra Gig Chain";
    }
    bool acceptsMidi() const override
    {
        return false;
    }
    bool producesMidi() const override
    {
        return false;
    }
    double getTailLengthSeconds() const override;
    void reset() override
    {
        ++resetCounter;
    }
    bool hasEditor() const override
    {
        return true;
    }
    juce::AudioProcessorEditor *createEditor() override;
    int getNumPrograms() override
    {
        return 1;
    }
    int getCurrentProgram() override
    {
        return 0;
    }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override
    {
        return "User";
    }
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;
    juce::AudioProcessorValueTreeState state;
    std::array<int, ugc::slots> order() const;
    ugc::Kind kind(int s) const
    {
        return (ugc::Kind)types[(size_t)s].load();
    }
    bool present(int s) const
    {
        return visible[(size_t)s].load();
    }
    int add(ugc::Kind);
    void remove(int);
    void restore(int);
    void move(int, int);
    void placeBefore(int slot, int destination);
    struct PresetData;
    unsigned rigGeneration() const noexcept { return restoredRigs.load(); }
    juce::Result saveModule(int, const juce::File &);
    juce::Result loadModule(int, const juce::File &);
    void resetModule(int);
    static constexpr int ojdLpPreset = 10, ojdHpPreset = 11;
    void factoryModule(int, int);
    int matchingDelayCharacter(int slot) const;
    void setLevelsSeparate(int slot, bool separate);
    void factoryRig(int);
    int factoryOrigin() const noexcept { return rigOrigin.load(); }
    int duplicate(int);
    void setValue(const juce::String &, float);
    juce::String loadNAM(int slot, const juce::File &);
    juce::String namDetails(int slot) const;
    void clearNAM(int slot);
    juce::String loadIR(int, int, const juce::File &);
    juce::String irName(int, int) const;
    juce::String irDetails(int, int) const;
    void clearIR(int, int);
    juce::String status() const;
    juce::Result savePreset(const juce::File &);
    juce::Result loadPreset(const juce::File &);
    std::atomic<float> displayBpm{120};
    std::atomic<float> inputPeak{0}, outputPeak{0}, cpuPercent{0}, tunerHz{0};
    std::atomic<bool> stateChanged{true};
    std::atomic<float> inputRms{0}, outputRms{0};
    std::atomic<bool> inputClip{false}, outputClip{false}, clearMeters{false};
    juce::String tunerText(double elapsedSeconds);
    std::array<std::atomic<float>, ugc::slots> moduleRms{}, modulePeak{}, moduleReduction{};
    std::array<std::atomic<float>, ugc::slots> reductionPeak{}, dynamicsInput{}, dynamicsOutput{};
    struct GateMeter
    {
        std::atomic<float> level{-120}, openDb{-55}, closeDb{-59};
        std::atomic<int> phase{ugc::gate::idle};
        std::atomic<unsigned> sequence{0};
        void publish(ugc::gate::Reading r)
        {
            level = r.level;
            openDb = r.openDb;
            closeDb = r.closeDb;
            phase = r.phase;
            ++sequence;
        }
    };
    std::array<GateMeter, ugc::slots> gateMeters;
    // Monotonic audible-kernel adoption counters for diagnostics and regression checks.
    std::array<std::atomic<uint64_t>, ugc::slots> irKernelUpdates{};
    std::atomic<int> analysedSlot{-1};
    std::array<std::atomic<float>, 96> spectrum{};
    std::array<std::atomic<float>, 96> inputSpectrum{};
    std::atomic<int> appliedQuality{1};
    std::atomic<bool> configurationPending{false};
    std::atomic<bool> transitionActive{false};
    std::atomic<int> renderedLatency{8};

  private:
    void applyModuleParameters(int slot, const juce::ValueTree &);
    struct Runtime
    {
        std::array<ugc::SlotDSP, 2> dsp;
        int lane = 0;
        std::array<bool, 2> rendered{};
        std::array<std::array<float, ugc::maxParams>, 2> lastValues{};
        std::array<std::vector<std::atomic<float> *>, (int)ugc::Kind::count> params;
        std::array<std::atomic<float> *, 5> common{};
        // Host notifications for a button press can span multiple audio blocks.
        std::atomic<unsigned> levelEditRevision{0};
        std::atomic<ugc::delay::Levels> heldLevels{ugc::delay::Levels{0, 0}};
        float readParameters(ugc::Kind, float *destination) const;
        std::array<float, 2> lastMix{};
        std::atomic<ugc::IRBank *> spare{nullptr};
        std::atomic<int> modelLatency{0};
        std::array<ugc::IRBank *, 2> active{};
        std::array<std::atomic<ugc::IRBank *>, 2> pending{};
    };
    std::array<Runtime, ugc::slots> runtimes;
    std::array<std::atomic<int>, ugc::slots> types{};
    std::array<std::atomic<bool>, ugc::slots> visible{};
    std::atomic<uint64_t> permutation{0};
    juce::AudioBuffer<float> scratch{2, ugc::chunkSize}, detector{2, ugc::chunkSize};
    juce::AudioBuffer<float> alternate{2, ugc::chunkSize};
    juce::AudioBuffer<float> alignedDetector{2, ugc::chunkSize};
    static constexpr int detectorHistorySize = 2048;
    float detectorHistory[2][detectorHistorySize]{};
    int detectorWrite = 0, pathLatency = 0;
    juce::SmoothedValue<float> inputGain, outputGain, graphGain;
    // Always retain raw input history so host bypass has the same declared latency.
    // The capture rate converter can contribute up to 56 samples per slot.
    static constexpr int bypassHistorySize = ugc::slots * 64 + 1;
    float bypassHistory[2][bypassHistorySize]{};
    int bypassWrite = 0;
    bool hostBypassed = false;
    bool resumeFromHostBypass = false;
    juce::AudioBuffer<float> bypassDry{2, ugc::chunkSize};
    struct Graph
    {
        std::array<int, ugc::slots> ordering{};
        std::array<ugc::Kind, ugc::slots> kinds{};
        uint16_t mask = 0;
        bool operator==(const Graph &other) const
        {
            return ordering == other.ordering && mask == other.mask && kinds == other.kinds;
        }
        bool operator!=(const Graph &other) const
        {
            return !(*this == other);
        }
    };
    Graph appliedGraph;
    struct GraphFade
    {
        bool active = false;
        Graph target;
        std::array<int, ugc::slots> before{}, after{};
        int beforeCount = 0, afterCount = 0, prefix = 0, suffix = 0;
        uint16_t forkMask = 0;
        juce::SmoothedValue<float> mix;
    } graphFade;
    void beginGraphFade(const Graph &, uint16_t structuralMask = 0);
    void renderGraph(int samples, double bpm);
    void renderSlot(int slot, ugc::Kind, int lane, juce::AudioBuffer<float> &, double bpm,
                    bool publish = true);
    void serviceIRs();
    bool retireIR(ugc::IRBank *);
    Graph requestedGraph() const;
    int graphLatency(const Graph &, int quality) const;
    void applyGraph(const Graph &, int quality);
    std::atomic<bool> prepared{false};
    std::atomic<int> reportedLatency{-1};
    int quietSamples = 0;
    bool hasRendered = false;
    std::array<std::atomic<int>, 4> qualityLatencies{{0, 4, 6, 6}};
    std::atomic<float> *inputParam = nullptr;
    std::atomic<float> *outputParam = nullptr;
    std::atomic<float> *bpmParam = nullptr;
    std::atomic<float> *muteParam = nullptr;
    std::atomic<float> *qualityParam = nullptr;
    std::atomic<float> *smoothingParam = nullptr;
    std::array<std::atomic<float> *, ugc::global::count> extra{};
    std::array<juce::SmoothedValue<float>, 4> inputMatrix;
    juce::SmoothedValue<float> dcMix, monoMix, leftBalance, rightBalance;
    ugc::Biquad dcFilter;
    int inputPeakRemaining = 0, outputPeakRemaining = 0, inputClipRemaining = 0, outputClipRemaining = 0;
    double displayedNote = -1000;
    std::atomic<double> sampleRate{48000};
    std::atomic<int> rigOrigin{-1};
    std::atomic<unsigned> resetCounter{0}, restoredRigs{0};
    unsigned processedReset = 0;
    struct Asset
    {
        juce::MemoryBlock bytes;
        juce::String filename;
        std::shared_ptr<const ugc::NamFile> model;
    };
    static juce::Result decodeAssets(const juce::ValueTree &, std::array<Asset, 2> &, size_t &total);
    mutable juce::CriticalSection metadata;
    std::array<std::array<Asset, 2>, ugc::slots> assets;
    std::array<int, ugc::slots> revision{};
    std::array<juce::String, ugc::slots> modelStatus;
    std::array<juce::String, ugc::slots> signatures;
    std::array<std::array<std::atomic<float>, 2>, ugc::slots> irEffective{};
    std::array<std::atomic<bool>, ugc::slots> irEfficient{};
    juce::String message;
    juce::AbstractFifo garbageFifo{128};
    std::array<ugc::IRBank *, 128> garbage{};
    juce::AbstractFifo tunerFifo{16384};
    std::array<float, 16384> tunerData{};
    int decimate = 0;
    juce::AbstractFifo spectrumFifo{32768};
    std::array<float, 32768> spectrumData{};
    std::array<float, 32768> inputSpectrumData{};
    void run() override;
    void handleAsyncUpdate() override;
    juce::Result restoreState(const void *, int);
    void cleanup();
    void analysePitch(const float *, int, double);
    void buildIRs();
    void buildNAM(int slot);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UGCProcessor)
};
