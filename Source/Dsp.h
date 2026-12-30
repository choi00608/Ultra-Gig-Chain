#pragma once
#include "IRConvolver.h"
#include "NamModel.h"
#include "Parameters.h"
#include <juce_dsp/juce_dsp.h>
namespace ugc
{
// Numerical fault boundary, not an audio limiter: +240 dBFS of floating-point headroom.
// The comparison also rejects NaN/Inf before recursive DSP or envelope squaring.
inline bool withinAudioNumericalRange(float sample)
{
    return std::abs(sample) <= 1.0e12f;
}
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2]{}, z2[2]{};
    std::array<double, 6> coefficientKey{std::numeric_limits<double>::quiet_NaN()};
    bool identity = true;
    void set(int type, double hz, double q, double db, double sr, int shelfShape = 0);
    float tick(float x, int c)
    {
        if (identity && z1[c] == 0 && z2[c] == 0)
            return x;
        double y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return (float)y;
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c)
            z1[c] = z2[c] = 0;
    }
};
struct IRBank
{
    // File-backed effects share the two-lane swap and retirement queue.
    Kind kind = Kind::ir;
    std::unique_ptr<NamModel> model;
    int modelRevision = 0;
    bool played = false, stale = false;
    int latency() const { return model ? model->latency() : 0; }
    IRConvolver a, b;
    juce::AudioBuffer<float> work, previousOutput;
    bool hasA = false, hasB = false;
    std::array<float, 2> effectiveMs{};
    bool efficient = false;
    double sampleRate = 48000;
    bool levelsReady = false;
    std::array<juce::SmoothedValue<float>, 2> levels;
    IRBank *previous = nullptr;
    int fadeRemaining = 0, fadeLength = 1;
    explicit IRBank(bool efficient = false, int phaseOffset = 0)
        : a(efficient, phaseOffset), b(efficient, phaseOffset + (efficient ? 256 : 64)), work(2, chunkSize),
          previousOutput(2, chunkSize)
    {
    }
    ~IRBank()
    {
        delete previous;
    }
    void reset()
    {
        if (played) stale = true;
        a.reset();
        b.reset();
        levelsReady = false;
    }
    void render(juce::AudioBuffer<float> &, const float *);
    void renderKernel(juce::AudioBuffer<float> &, const float *);
};
// A configurable digital coloration path. No component/circuit model or pitch tracker.
class DriveCharacter
{
  public:
    void configure(const float *, double sampleRate);
    void reset();
    float before(float input, int channel);
    void beforeBlock(juce::dsp::AudioBlock<float> &);
    float after(float shaped, float input, int channel);
    void afterBlock(juce::dsp::AudioBlock<float> &, const juce::AudioBuffer<float> &);
    float headroom() const
    {
        return headroomGain;
    }

  private:
    float blend(float shaped, float input, float excited, int channel);
    Biquad focus, correction, harmonicHP, harmonicLP;
    std::array<float, character::count> values{};
    float fast[2]{}, slow[2]{}, edgeMemory[2]{};
    float fastAttack = 0, fastRelease = 0, slowAttack = 0, slowRelease = 0;
    float referenceGain = 1, excitation = 1, headroomGain = 1, maximumStep = 1;
    bool active = false;
    double configuredRate = 0;
};
class NetworkReverb
{
  public:
    void processPlusTank(juce::AudioBuffer<float> &, const float *);
    void processVoice(juce::AudioBuffer<float> &, const float *);
    void prepare(double);
    void reset();
    void process(juce::AudioBuffer<float> &, const float *);

  private:
    // Shared buffers, mutually exclusive with the original network.
    struct VoiceState
    {
        float phase = 0, hold = 0;
        float pitchPhase[2]{}, pitchLow[2][2]{}, pitchHigh[2][2]{};
        float current[8]{}, next[8]{}, blend = 1;
        float springMemory[3][24]{}, springTone[3]{};
    } voice;
    juce::AudioBuffer<float> lines, early, diffusion;
    double rate = 48000;
    int write = 0, valid = 0;
    float low[8]{}, high[8]{};
    float read(const juce::AudioBuffer<float> &, int channel, float delay) const;
};
// Lightweight speaker-array and microphone coloration; no room or captured IR model.
class CabinetPickup
{
  public:
    void prepare(double sampleRate);
    void reset();
    void process(juce::AudioBuffer<float> &, const float *);

  private:
    double sr = 48000;
    juce::AudioBuffer<float> history;
    std::array<std::array<Biquad, 8>, 2> micFilters;
    std::array<std::array<float, 8>, 2> configured;
    std::array<float, 2> directionalGain{{1, 1}};
    Biquad speakerBody, speakerNotch;
    int write = 0, valid = 0;
};
class SlotDSP
{
  public:
    void prepare(double rate, int quality = 1);
    void setQuality(int);
    void setSmoothing(float milliseconds)
    {
        smoothingMs = milliseconds;
    }
    void reset();
    void process(juce::AudioBuffer<float> &, const juce::AudioBuffer<float> &detector, Kind,
                 const float *values, float input, float output, float mix, bool enabled, bool polarity,
                 double bpm, IRBank *ir);
    void primeCommon(Kind, float input, float output, float mix, float dryGain, bool enabled, bool polarity);
    int latency() const
    {
        return oversamplers[(size_t)quality] ? (int)oversamplers[(size_t)quality]->getLatencyInSamples() : 4;
    }
    int latencyForQuality(int q) const
    {
        return oversamplers[(size_t)q] ? (int)oversamplers[(size_t)q]->getLatencyInSamples() : 4;
    }
    float gainReduction() const
    {
        return stopped ? 0.f : dynamics.current;
    }
    gate::Reading gateReading() const { return stopped ? gate::Reading{} : dynamics.meter; }
    float reductionPeak() const { return stopped ? 0.f : dynamics.peak; }
    static bool nonlinear(Kind k)
    {
        return k == Kind::drive || k == Kind::amp || k == Kind::preamp;
    }
    static float shape(float x, int curve, float hardness, float pos, float neg, float bias, float asym,
                       const float *points, float interpolation = 0);

  private:
    double sr = 48000, phase = 0;
    Kind last = Kind::empty;
    std::array<Biquad, 48> filters;
    DriveCharacter characterDSP;
    CabinetPickup cabinetDSP;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> oversamplers;
    int quality = 1;
    float smoothingMs = 20;
    bool parametersReady = false;
    std::array<float, maxParams> currentParams{}, rawTargets{}, evaluatedSmoothValues{};
    std::array<juce::SmoothedValue<float>, maxParams> smoothParams;
    juce::SmoothedValue<float> structureWet;
    void processCore(juce::AudioBuffer<float> &, const juce::AudioBuffer<float> &, Kind, const float *, float,
                     float, float, bool, bool, double, IRBank *);
    juce::AudioBuffer<float> dry{2, chunkSize}, ring;
    juce::AudioBuffer<float> stageDry{2, chunkSize * 8}, characterInputBuffer{2, chunkSize * 8};
    juce::Reverb reverb;
    NetworkReverb networkReverb;
    juce::SmoothedValue<float> inGain, outGain, wet, send, dryLevel;
    int write = 0, valid = 0, dryWrite = 0;
    float dryRing[2][64]{};
    void resetDynamics(float initialGain);
    void processDynamics(juce::AudioBuffer<float> &, const juce::AudioBuffer<float> &, Kind, const float *);
    struct DynamicsState
    {
        float slow[2]{1, 1}, fastLevel[2]{}, bodyLevel[2]{}, tail[2]{}, toneLow[2]{};
        float compensationDb = 0;
        float peak = 0, current = 0;
        int peakHold = 0;
        struct GateChannel
        {
            float peak = 0, body = 0, tail = 0;
        } channel[2];
        gate::Reading meter;
        float offset = 0, meterGain = 0;
        int warmup = 0;
        bool guitar = false;
    } dynamics;
    float envelope[2]{}, gain[2]{1, 1}, hold[2]{}, previous[2]{};
    struct DelayTap
    {
        float current = 0, target = 0, from = 0;
        int remaining = 0, glideRemaining = 0;
        float glideStep = 0;
        bool noteTimed = false;
    };
    std::array<DelayTap, 8> delayTaps{};
    std::array<double, 4> voicePhase{};
    std::array<std::array<float, 4>, 2> allpassMemory{};
    std::array<float, 2> phaserFeedback{};
    std::array<double, 2> tapePhase{};
    float duckEnvelope = 0;
    juce::SmoothedValue<float> independentEcho;
    bool echoPathReady = false;
    float tapRead(float samples, int tap, int channel, bool crossfade, float motion, bool noteTimed);
    struct ReverseWindow
    {
        int length = 0, previous = 0, position = 0;
    } reverseWindow;
    void processPlus(juce::AudioBuffer<float> &, const float *, double bpm);
    void processDelayChorus(juce::AudioBuffer<float> &, Kind, const float *, double bpm);
    void processPhaserFlanger(juce::AudioBuffer<float> &, const float *, double bpm);
    bool open[2]{}, stopped = false;
    float read(float delay, int c) const;
    void push(float a, float b);
};
} // namespace ugc
