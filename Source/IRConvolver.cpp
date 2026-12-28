#include "IRConvolver.h"
namespace ugc
{
struct IRConvolver::Tail
{
    const int block, fftSize, bins, stride;
    juce::dsp::FFT fft;
    juce::AudioBuffer<float> kernels, history, time{2, block}, output{2, block}, overlap{2, block},
        spectrum{2, stride}, scratch{2, fftSize * 2};
    int parts = 0;
    std::array<int, 2> phase{}, position{}, next{}, newest{}, available{}, done{};

    Tail(const juce::AudioBuffer<float> &ir, int partitionSize, int phaseOffset)
        : block(partitionSize), fftSize(block * 2), bins(block + 1), stride(bins * 2),
          fft(juce::roundToInt(std::log2(fftSize)))
    {
        phase = {phaseOffset % block, (phaseOffset + block / 2) % block};
        parts = (ir.getNumSamples() - 2 * block + block - 1) / block;
        kernels.setSize(2, parts * stride);
        history.setSize(2, parts * stride);
        history.clear(); // Allocate and touch pages on the asset worker, never at adoption/reset.
        for (int c = 0; c < 2; ++c)
            for (int part = 0; part < parts; ++part)
            {
                auto *work = scratch.getWritePointer(c);
                juce::FloatVectorOperations::clear(work, fftSize * 2);
                const int start = 2 * block + part * block;
                juce::FloatVectorOperations::copy(
                    work, ir.getReadPointer(std::min(c, ir.getNumChannels() - 1), start),
                    std::min(block, ir.getNumSamples() - start));
                fft.performRealOnlyForwardTransform(work, true);
                pack(work, kernels.getWritePointer(c, part * stride));
            }
        // Prime both transform directions before publication.
        scratch.clear();
        fft.performRealOnlyInverseTransform(scratch.getWritePointer(0));
        reset();
    }
    void pack(const float *source, float *dest) const
    {
        for (int k = 0; k < bins; ++k)
        {
            dest[k] = source[2 * k];
            dest[bins + k] = source[2 * k + 1];
        }
    }
    void reset()
    {
        // A partially filled first window is leading silence before time zero.
        // This staggers FFT deadlines without shifting any nonzero IR response.
        position = phase;
        next.fill(0);
        newest.fill(0);
        available.fill(0);
        done.fill(0);
        time.clear();
        output.clear();
        overlap.clear();
        spectrum.clear();
        // History slots are valid only after being rewritten. Reset is O(block), not O(IR length).
    }
    void accumulate(int c, int until)
    {
        for (; done[c] < until; ++done[c])
        {
            int slot = newest[c] - done[c];
            if (slot < 0)
                slot += parts;
            const auto *x = history.getReadPointer(c, slot * stride);
            const auto *h = kernels.getReadPointer(c, done[c] * stride);
            auto *sum = spectrum.getWritePointer(c);
            juce::FloatVectorOperations::addWithMultiply(sum, x, h, bins);
            juce::FloatVectorOperations::subtractWithMultiply(sum, x + bins, h + bins, bins);
            juce::FloatVectorOperations::addWithMultiply(sum + bins, x, h + bins, bins);
            juce::FloatVectorOperations::addWithMultiply(sum + bins, x + bins, h, bins);
        }
    }
    void finishBlock(int c)
    {
        auto *work = scratch.getWritePointer(c);
        if (available[c] > 0)
        {
            const auto *sum = spectrum.getReadPointer(c);
            for (int k = 0; k < bins; ++k)
            {
                work[2 * k] = sum[k];
                work[2 * k + 1] = sum[bins + k];
            }
            fft.performRealOnlyInverseTransform(work);
            juce::FloatVectorOperations::add(output.getWritePointer(c), work, overlap.getReadPointer(c),
                                             block);
            juce::FloatVectorOperations::copy(overlap.getWritePointer(c), work + block, block);
        }
        juce::FloatVectorOperations::clear(work, fftSize * 2);
        juce::FloatVectorOperations::copy(work, time.getReadPointer(c), block);
        fft.performRealOnlyForwardTransform(work, true);
        pack(work, history.getWritePointer(c, next[c] * stride));
        newest[c] = next[c];
        if (++next[c] == parts)
            next[c] = 0;
        available[c] = std::min(parts, available[c] + 1);
        position[c] = done[c] = 0;
        spectrum.clear(c, 0, stride);
    }
    void process(const juce::AudioBuffer<float> &in, juce::dsp::AudioBlock<float> &out)
    {
        for (int c = 0; c < 2; ++c)
        {
            int offset = 0;
            while (offset < (int)out.getNumSamples())
            {
                const int n = std::min((int)out.getNumSamples() - offset, block - position[c]);
                time.copyFrom(c, position[c], in, c, offset, n);
                juce::FloatVectorOperations::add(out.getChannelPointer(c) + offset,
                                                 output.getReadPointer(c, position[c]), n);
                position[c] += n;
                offset += n;
                accumulate(c, position[c] * available[c] / block);
                if (position[c] == block)
                    finishBlock(c);
            }
        }
    }
};
IRConvolver::IRConvolver(bool useEfficient, int phaseOffset)
    // Avoid an additional synchronized large FFT inside the short JUCE head.
    : efficient(useEfficient), partitionPhase(phaseOffset), head(juce::dsp::Convolution::NonUniform{0})
{
}
IRConvolver::~IRConvolver() = default;
void IRConvolver::loadImpulseResponse(juce::AudioBuffer<float> &&buffer, double rate,
                                      juce::dsp::Convolution::Stereo stereo,
                                      juce::dsp::Convolution::Trim trim,
                                      juce::dsp::Convolution::Normalise normalise)
{
    // All UGC callers edit/normalise/map the waveform on the worker before this call.
    jassert(stereo == juce::dsp::Convolution::Stereo::yes && trim == juce::dsp::Convolution::Trim::no &&
            normalise == juce::dsp::Convolution::Normalise::no);
    impulse = std::move(buffer);
    sourceRate = rate;
}
void IRConvolver::prepare(const juce::dsp::ProcessSpec &spec)
{
    if (impulse.getNumSamples() > 0)
    {
        // Match JUCE's resampler and amplitude convention exactly, once for head and tail together.
        if (!juce::approximatelyEqual(sourceRate, spec.sampleRate))
        {
            juce::MemoryAudioSource source(impulse, false);
            juce::ResamplingAudioSource resampler(&source, false, impulse.getNumChannels());
            const double ratio = sourceRate / spec.sampleRate;
            const int count = juce::roundToInt(std::max(1., impulse.getNumSamples() / ratio));
            resampler.setResamplingRatio(ratio);
            resampler.prepareToPlay(count, sourceRate);
            juce::AudioBuffer<float> converted(impulse.getNumChannels(), count);
            resampler.getNextAudioBlock({&converted, 0, count});
            converted.applyGain((float)ratio);
            impulse = std::move(converted);
        }
        const int partitionSize = efficient ? 1024 : 256;
        const int directLength = 2 * partitionSize;
        if (impulse.getNumSamples() > directLength)
            tail = std::make_unique<Tail>(impulse, partitionSize, partitionPhase);
        else
            tail.reset();
        juce::AudioBuffer<float> first(impulse.getNumChannels(),
                                       std::min(directLength, impulse.getNumSamples()));
        for (int c = 0; c < first.getNumChannels(); ++c)
            first.copyFrom(c, 0, impulse, c, 0, first.getNumSamples());
        head.loadImpulseResponse(std::move(first), spec.sampleRate, juce::dsp::Convolution::Stereo::yes,
                                 juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        impulse.setSize(0, 0);
    }
    input.setSize(2, (int)spec.maximumBlockSize);
    head.prepare(spec);
    // Exercise FFT/process code and touch short head state on the asset worker.
    // Reset reinstates zero history while retaining the staggered tail epochs.
    juce::AudioBuffer<float> warm(2, (int)spec.maximumBlockSize);
    for (int remaining = efficient ? 2048 : 512; remaining > 0;)
    {
        const int n = std::min(remaining, (int)spec.maximumBlockSize);
        warm.clear();
        auto block = juce::dsp::AudioBlock<float>(warm).getSubBlock(0, (size_t)n);
        juce::dsp::ProcessContextReplacing<float> context(block);
        process(context);
        remaining -= n;
    }
    reset();
}
void IRConvolver::reset()
{
    head.reset();
    if (tail)
        tail->reset();
}
int IRConvolver::getLatency() const
{
    return head.getLatency();
}
void IRConvolver::process(const juce::dsp::ProcessContextReplacing<float> &context)
{
    auto out = context.getOutputBlock();
    if (tail)
        for (int c = 0; c < 2; ++c)
            input.copyFrom(c, 0, out.getChannelPointer(c), (int)out.getNumSamples());
    head.process(context);
    if (tail)
        tail->process(input, out);
}
} // namespace ugc
