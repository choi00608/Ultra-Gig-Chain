#pragma once
#include <juce_dsp/juce_dsp.h>
namespace ugc
{
// A zero-latency head covers the first two tail partitions. The remaining FIR
// is calculated one block ahead, distributing MACs over incoming samples.
// The IR's own offset pays for that lookahead; no added latency or truncation.
// The head uses 256-sample partitions. Tail partitions are 256 (Uniform) or
// 1024 (efficient), staggered across channels and IRs. The entire IR is retained.
class IRConvolver
{
  public:
    explicit IRConvolver(bool efficient, int partitionPhase = 0);
    ~IRConvolver();
    void loadImpulseResponse(juce::AudioBuffer<float> &&, double, juce::dsp::Convolution::Stereo,
                             juce::dsp::Convolution::Trim, juce::dsp::Convolution::Normalise);
    void prepare(const juce::dsp::ProcessSpec &);
    void reset();
    int getLatency() const;
    void process(const juce::dsp::ProcessContextReplacing<float> &);

  private:
    struct Tail;
    std::unique_ptr<Tail> tail;
    const bool efficient;
    const int partitionPhase;
    juce::dsp::Convolution head;
    juce::AudioBuffer<float> impulse, input;
    double sourceRate = 48000;
};
} // namespace ugc
