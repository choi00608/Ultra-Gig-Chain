#include "../Source/Processor.h"
#include <iostream>
namespace
{
using namespace ugc;
void check(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
std::vector<float> defaults(Kind k)
{
    std::vector<float> p;
    for (auto &s : specs(k))
        p.push_back(s.def);
    return p;
}
using Harmonics = std::array<double, 6>;
Harmonics spectrum(std::vector<float> p, float frequency = 500, bool clip = false)
{
    DriveCharacter d;
    d.configure(p.data() + characterBase(Kind::drive), 48000);
    std::array<double, 6> real{}, imaginary{};
    for (int n = 0; n < 72000; ++n)
    {
        double phase = juce::MathConstants<double>::twoPi * frequency * n / 48000;
        float input = .15f * (float)std::sin(phase), before = d.before(input, 0);
        float out = d.after(clip ? std::tanh(before * 6) / 6 : before, before, 0);
        check(std::isfinite(out), "finite character spectrum");
        if (n >= 24000)
            for (int h = 0; h < 6; ++h)
            {
                real[h] += out * std::cos(phase * (h + 1));
                imaginary[h] += out * std::sin(phase * (h + 1));
            }
    }
    Harmonics result{};
    for (int h = 0; h < 6; ++h)
        result[h] = 2 * std::hypot(real[h], imaginary[h]) / 48000;
    return result;
}
} // namespace
void characterChecks()
{
    using namespace ugc;
    using namespace character;
    auto p = defaults(Kind::drive);
    const int base = characterBase(Kind::drive);
    auto set = [&](int index, float value) { p[(size_t)(base + index)] = value; };
    DriveCharacter neutral;
    neutral.configure(p.data() + base, 48000);
    for (int n = 0; n < 1000; ++n)
    {
        float x = std::sin(n * .17f);
        check(neutral.before(x, 0) == x && neutral.after(.25f * x, x, 0) == .25f * x,
              "neutral character preserves legacy samples exactly");
    }
    set(amount, 1);
    set(even, 1);
    set(odd, 0);
    auto evenSpectrum = spectrum(p);
    set(even, 0);
    set(odd, 1);
    auto oddSpectrum = spectrum(p);
    check(evenSpectrum[1] > .005 && evenSpectrum[2] < evenSpectrum[1] * .001,
          "even body adds even harmonics without hard clipping");
    check(oddSpectrum[2] > .001 && oddSpectrum[1] < oddSpectrum[2] * .001,
          "odd bite adds odd harmonics without hard clipping");
    auto addedToClip = spectrum(p, 500, true);
    auto uncoloured = spectrum(defaults(Kind::drive), 500, true);
    check(addedToClip[2] > uncoloured[2], "odd color reinforces the reference soft clip harmonic");
    set(grain, 1);
    auto grainSpectrum = spectrum(p);
    check(grainSpectrum[4] > oddSpectrum[4] * 1.5, "grain changes high-order balance");
    std::cout << "Character sine H2 " << evenSpectrum[1] << ", H3 " << oddSpectrum[2] << ", H5 smooth/grain "
              << oddSpectrum[4] << '/' << grainSpectrum[4] << '\n';
    p = defaults(Kind::drive);
    auto flat = spectrum(p, 500, true);
    set(focusFreq, 500);
    set(focusGain, 12);
    set(recover, 1);
    auto focused = spectrum(p, 500, true);
    check(focused[2] / focused[0] > flat[2] / flat[0] * 2,
          "pre-emphasis changes distortion despite post correction");
    std::cout << "Focus H3/fundamental flat/focused " << flat[2] / flat[0] << '/' << focused[2] / focused[0]
              << '\n';
    p = defaults(Kind::drive);
    set(touch, 12);
    DriveCharacter pick;
    pick.configure(p.data() + base, 48000);
    double first = 0;
    float late = 0;
    for (int n = 0; n < 48000; ++n)
    {
        late = pick.before(.2f, 0);
        if (n < 480)
            first += late;
    }
    check(first / 480 > .23 && std::abs(late - .2f) < .002, "pick response decays back to sustained level");
    set(touch, 0);
    set(sag, 12);
    DriveCharacter sagging;
    sagging.configure(p.data() + base, 48000);
    for (int n = 0; n < 48000; ++n)
        late = sagging.before(.2f, 0);
    check(late < .12f, "sustain compression develops over time");
    p = defaults(Kind::drive);
    set(edge, 1);
    set(edgeTime, 1);
    DriveCharacter edges;
    edges.configure(p.data() + base, 48000);
    float previous = 0;
    for (int n = 0; n < 1000; ++n)
    {
        float out = edges.after(n % 80 < 40 ? 1.f : -1.f, 0, 0);
        check(std::abs(out - previous) <= 1.f / 48 + .00001f, "edge response limits sample slope");
        previous = out;
    }
    {
        UGCProcessor processor;
        processor.setValue(id(2, Kind::drive, "s0_drive"), 19);
        juce::MemoryBlock data;
        processor.getStateInformation(data);
        auto tree = juce::ValueTree::readFromData(data.getData(), data.getSize());
        for (int s = 0; s < slots; ++s)
            for (auto kind : {Kind::drive, Kind::amp})
                for (auto &spec : specs(kind))
                    if (spec.version == 4)
                        tree.removeChild(tree.getChildWithProperty("id", id(s, kind, spec.key)), nullptr);
        processor.setValue(id(2, Kind::drive, "harm_amount"), 1);
        juce::MemoryBlock old;
        {
            juce::MemoryOutputStream stream(old, false);
            tree.writeToStream(stream);
        }
        processor.setStateInformation(old.getData(), (int)old.getSize());
        check(processor.state.getRawParameterValue(id(2, Kind::drive, "harm_amount"))->load() == 0 &&
                  processor.state.getRawParameterValue(id(2, Kind::drive, "s0_drive"))->load() == 19,
              "v0.3 state retains old tone and defaults new character to neutral");
        for (auto kind : {Kind::drive, Kind::amp})
        {
            int slot = kind == Kind::drive ? 2 : 3;
            for (int profile = 3; profile <= 9; ++profile)
            {
                processor.factoryModule(slot, profile);
                std::vector<float> params;
                for (auto &spec : specs(kind))
                    params.push_back(processor.state.getRawParameterValue(id(slot, kind, spec.key))->load());
                SlotDSP dsp;
                dsp.prepare(48000, 2);
                juce::AudioBuffer<float> b(2, 256), raw(2, 256);
                const float mix = processor.state.getRawParameterValue(commonId(slot, "mix"))->load();
                const float outputDb = processor.state.getRawParameterValue(commonId(slot, "output"))->load();
                if (kind == Kind::drive && profile <= 8)
                {
                    check(processor.state.getRawParameterValue(id(slot, kind, "s0_shape"))->load() == 5,
                          "pedal reference uses custom clipper");
                    float previousPoint = -1;
                    for (int i = 0; i < 9; ++i)
                    {
                        float point =
                            processor.state.getRawParameterValue(id(slot, kind, "curve" + juce::String(i)))
                                ->load();
                        check(point >= previousPoint && (i != 4 || point == 0),
                              "monotone centered pedal curve");
                        previousPoint = point;
                    }
                }
                double sum = 0;
                for (int block = 0; block < 180; ++block)
                {
                    for (int c = 0; c < 2; ++c)
                        for (int n = 0; n < 256; ++n)
                        {
                            double t = (block * 256 + n) / 48000.;
                            float input =
                                (float)(.07 * (std::sin(t * 2 * juce::MathConstants<double>::pi * 110) +
                                               .5 * std::sin(t * 2 * juce::MathConstants<double>::pi * 165) +
                                               .3 * std::sin(t * 2 * juce::MathConstants<double>::pi * 247)));
                            b.setSample(c, n, input);
                        }
                    raw.makeCopyOf(b);
                    dsp.process(b, raw, kind, params.data(), 0, outputDb, mix, true, false, 120, nullptr);
                    for (int n = 0; n < 256; ++n)
                    {
                        float v = b.getSample(0, n);
                        check(std::isfinite(v) && std::abs(v) < 4, "bounded reference voicing");
                        if (block >= 100)
                            sum += v * v;
                    }
                }
                double rms = std::sqrt(sum / (80 * 256));
                check(rms > .001, "reference voicing passes signal");
                check(std::abs(rms - .06) < .002, "voicing RMS matched for the reference input");
                std::cout << "Voicing " << (kind == Kind::drive ? "drive" : "amp") << ' ' << profile - 3
                          << " RMS " << rms << " calibration dB " << 20 * std::log10(.06 / rms) << '\n';
            }
        }
        juce::MemoryBlock modern;
        processor.getStateInformation(modern);
        UGCProcessor restored;
        restored.setStateInformation(modern.getData(), (int)modern.getSize());
        for (auto kind : {Kind::drive, Kind::amp})
            for (auto &spec : specs(kind))
                if (spec.version == 4)
                {
                    auto parameter = id(kind == Kind::drive ? 2 : 3, kind, spec.key);
                    check(std::abs(processor.state.getRawParameterValue(parameter)->load() -
                                   restored.state.getRawParameterValue(parameter)->load()) < 1.e-4f,
                          "character values round-trip with the rig");
                }
    }
    for (bool automate : {false, true})
    {
        UGCProcessor processor;
        processor.factoryModule(2, 5);
        processor.factoryModule(3, 7);
        processor.setValue("quality", 3);
        processor.prepareToPlay(48000, 64);
        juce::AudioBuffer<float> b(2, 64);
        juce::MidiBuffer midi;
        double total = 0, maximum = 0;
        for (int block = 0; block < 700; ++block)
        {
            if (automate)
                processor.setValue(id(2, Kind::drive, "focus_freq"), 500.f + (block % 20) * 100);
            for (int c = 0; c < 2; ++c)
                for (int n = 0; n < 64; ++n)
                    b.setSample(c, n, .15f * std::sin((block * 64 + n) * .04f));
            processor.processBlock(b, midi);
            check(std::isfinite(b.getMagnitude(0, 64)), "finite character automation");
            if (block >= 100)
            {
                total += processor.cpuPercent.load();
                maximum = std::max(maximum, (double)processor.cpuPercent.load());
            }
        }
        std::cout << "Character Drive+Amp 8x /48k/64 " << (automate ? "automated" : "steady") << ": mean "
                  << total / 600 << "% peak " << maximum << "% deadline\n";
        processor.releaseResources();
    }
    std::cout << "v0.4 harmonic character, focus, touch and compatibility checks passed\n";
}
