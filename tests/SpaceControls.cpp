#include "../Source/Processor.h"
#include <iostream>
namespace
{
using namespace ugc;
void check(bool ok, const char *message)
{
    if (!ok)
    {
        std::cerr << "FAIL: " << message << "\n";
        std::exit(1);
    }
}
std::vector<float> defaults(Kind kind)
{
    std::vector<float> p;
    for (const auto &s : specs(kind))
        p.push_back(s.def);
    return p;
}
void set(std::vector<float> &p, Kind kind, const char *key, float value)
{
    for (size_t i = 0; i < specs(kind).size(); ++i)
        if (specs(kind)[i].key == key)
        {
            p[i] = value;
            return;
        }
    check(false, "space parameter exists");
}
using Stereo = std::array<std::vector<float>, 2>;
Stereo impulse(Kind kind, const std::vector<float> &p, int length = 8192, float burstHz = 0, float wet = 1,
               double bpm = 120, int freezeAt = -1, int releaseAt = -1)
{
    auto values = p;
    SlotDSP dsp;
    dsp.prepare(48000);
    dsp.setSmoothing(0);
    Stereo result;
    for (auto &c : result)
        c.resize((size_t)length);
    juce::AudioBuffer<float> b(2, 256), raw(2, 256);
    raw.clear();
    for (int block = 0; block < 16; ++block)
    {
        b.clear();
        dsp.process(b, raw, kind, values.data(), 0, 0, wet, true, false, 120, nullptr);
    }
    for (int offset = 0; offset < length; offset += 256)
    {
        b.clear();
        if (burstHz > 0 && offset < 1024)
        {
            for (int n = 0; n < 256; ++n)
            {
                const auto t = juce::MathConstants<double>::twoPi * (offset + n);
                const float tone = .125f * (float)(std::sin(t * burstHz / 48000.) * (.5 - .5 * std::cos(t / 1024.)));
                b.setSample(0, n, tone);
                b.setSample(1, n, tone);
            }
        }
        else if (!offset)
        {
            b.setSample(0, 0, 1);
            b.setSample(1, 0, 1);
        }
        if (offset == freezeAt)
            set(values, kind, "freeze", 1);
        if (offset == releaseAt)
            set(values, kind, "freeze", 0);
        raw.makeCopyOf(b);
        dsp.process(b, raw, kind, values.data(), 0, 0, wet, true, false, bpm, nullptr);
        for (int c = 0; c < 2; ++c)
            std::copy_n(b.getReadPointer(c), std::min(256, length - offset), result[c].begin() + offset);
    }
    return result;
}
double energy(const Stereo &signal, int begin, int end)
{
    double result = 0;
    for (const auto &channel : signal)
        for (int i = begin; i < end; ++i)
            result += channel[(size_t)i] * channel[(size_t)i];
    return result;
}
float peak(const std::vector<float> &signal, int position)
{
    float result = 0;
    for (int i = position - 2; i < position + 30; ++i)
        result = std::max(result, std::abs(signal[(size_t)i]));
    return result;
}
// Render a block during the host notification, when the individual mode-switch
// parameters have not all been written yet. Compare with a pedal left untouched.
void delaySwitchPlayback()
{
    constexpr auto k = Kind::delay;
    auto edited = std::make_unique<UGCProcessor>();
    auto reference = std::make_unique<UGCProcessor>();
    for (auto *rig : {edited.get(), reference.get()})
    {
        for (int s = 0; s < slots; ++s)
            if (s != 6)
                rig->remove(s);
        rig->setValue(commonId(6, "enabled"), 1);
        rig->setValue(commonId(6, "mix"), .7f);
        rig->setValue(id(6, k, "dry"), .8f);
        rig->setValue(id(6, k, "time"), 12);
        rig->setValue(id(6, k, "feedback"), .65f);
        rig->setValue("smoothing", 0);
        rig->prepareToPlay(48000, 64);
    }
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> actual(2, 64), expected(2, 64);
    int sample = 0;
    bool tail = false;
    float maxError = 0, tailPeak = 0;
    auto render = [&]
    {
        for (int i = 0; i < 64; ++i, ++sample)
            for (int c = 0; c < 2; ++c)
                actual.setSample(c, i, tail ? 0.f : .2f * (float)std::sin(sample * (.071 + .009 * c)));
        expected.makeCopyOf(actual);
        edited->processBlock(actual, midi);
        reference->processBlock(expected, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 64; ++i)
                maxError = std::max(maxError, std::abs(actual.getSample(c, i) - expected.getSample(c, i)));
        if (tail)
            tailPeak = std::max(tailPeak, actual.getMagnitude(0, 0, 64));
    };
    struct DuringEdit final : juce::AudioProcessorParameter::Listener
    {
        std::function<void()> render;
        int calls = 0;
        void parameterValueChanged(int, float) override { ++calls; render(); }
        void parameterGestureChanged(int, bool) override {}
    } listener;
    listener.render = render;
    auto *mix = edited->state.getParameter(commonId(6, "mix"));
    mix->addListener(&listener);
    for (int i = 0; i < 64; ++i)
        render();
    for (int i = 0; i < 16; ++i)
    {
        tail = i >= 8;
        edited->setLevelsSeparate(6, i % 2 != 0);
        render();
    }
    mix->removeListener(&listener);
    check(listener.calls == 16 && tailPeak > .001f && maxError < 1.e-6f,
          "split/combine preserves live input and delay tails even inside host notifications");
    std::cout << "Dry/Wet switching during playback and tails: peak difference " << maxError << '\n';
}
void delayTimingChecks()
{
    constexpr auto k = Kind::delay;
    auto p = defaults(k);
    set(p, k, "feedback", 0);
    set(p, k, "sync", 1);
    for (int mode : {0, 1, 2})
    {
        set(p, k, "mode", (float)mode);
        set(p, k, "time_mode", mode == 2 ? 1.f : 0.f);
        for (int n = 0; n < 4; ++n)
        {
            set(p, k, "triplet_division", (float)(n + 1));
            for (double bpm : {96., 120.})
            {
                const int expected = (bpm == 120 ? 4000 : 5000) * (1 << n);
                const auto rendered = impulse(k, p, expected + 256, 0, 1, bpm);
                check(energy(rendered, 0, expected - 2) < 1.e-8 && peak(rendered[0], expected) > .1f,
                      "main triplet echoes arrive at two thirds of the straight note");
            }
        }
    }
    set(p, k, "mode", 3);
    set(p, k, "tap0_time", 10);
    set(p, k, "tap1_division", 8); // 1/8 T
    set(p, k, "tap2_division", 3); // dotted eighth
    set(p, k, "tap3_division", 4); // quarter
    for (int tap = 0; tap < 4; ++tap)
        set(p, k, ("tap" + juce::String(tap) + "_pan").toRawUTF8(), 0);
    for (double bpm : {96., 120.})
    {
        set(p, k, "sync", bpm == 96 ? 0.f : 1.f);
        set(p, k, "time_mode", bpm == 96 ? 1.f : 0.f);
        auto rendered = impulse(k, p, 32000, 0, 1, bpm);
        for (int expected : {480, bpm == 120 ? 8000 : 10000, bpm == 120 ? 18000 : 22500, bpm == 120 ? 24000 : 30000})
            check(peak(rendered[0], expected) > .05f && peak(rendered[1], expected) > .05f,
                  "mixed ms, triplet, dotted and straight taps follow their own timing");
        check(peak(rendered[0], 12000) < .001f, "synced tap ignores its stored millisecond time");
    }

    p = defaults(k);
    // Isolate loop gain: Freeze also closes the independent recording filter’s residual output.
    set(p, k, "echo_path", 0);
    set(p, k, "time", 32);
    set(p, k, "feedback", .8f);
    set(p, k, "feedback_limit", 40);
    const auto capped = impulse(k, p);
    const auto frozen = impulse(k, p, 8192, 0, 1, 120, 256);
    set(p, k, "feedback", .4f);
    set(p, k, "feedback_limit", 99.95f);
    const auto reference = impulse(k, p);
    check(peak(reference[0], 3072) > .01f, "reference has recirculating echoes");
    for (size_t i = 0; i < reference[0].size(); ++i)
        check(std::abs(capped[0][i] - reference[0][i]) < 1.e-6f &&
                  std::abs(frozen[0][i] - reference[0][i]) < 1.e-6f, "normal and frozen feedback obey the cap");
    set(p, k, "feedback_limit", 0);
    auto once = impulse(k, p);
    check(peak(once[0], 1536) > .1f && energy(once, 3072, 8192) < 1.e-8, "zero ceiling keeps just the first echo");
    UGCProcessor rig;
    for (int slot = 0; slot < slots; ++slot)
        if (slot != 6)
            rig.remove(slot);
    rig.setValue(commonId(6, "enabled"), 1);
    rig.setValue(id(6, k, "freeze"), 1);
    check(std::isinf(rig.getTailLengthSeconds()), "default Freeze retains indefinite host tail");
    rig.setValue(id(6, k, "feedback_limit"), 40);
    check(std::isfinite(rig.getTailLengthSeconds()), "capped Freeze reports a decaying host tail");
    rig.setValue(id(6, k, "triplet_division"), 3);
    rig.setValue(id(6, k, "tap2_division"), 9);
    juce::TemporaryFile preset(".ugcp");
    check(rig.saveModule(6, preset.getFile()), "save new delay timing in a module preset");
    rig.resetModule(6);
    check(rig.loadModule(6, preset.getFile()), "restore delay timing module preset");
    auto value = [&](const char *key) { return rig.state.getRawParameterValue(id(6, k, key))->load(); };
    check(value("triplet_division") == 3 && value("tap2_division") == 9 &&
              std::abs(value("feedback_limit") - 40.f) < .0001f, "new timing and ceiling survive module preset restore");
    std::cout << "Main triplets, per-tap tempo timing and feedback ceilings passed\n";
}
void delayColourChecks()
{
    constexpr auto k = Kind::delay;
    auto p = defaults(k);
    set(p, k, "time", 32);  // 1536 samples per repeat
    set(p, k, "feedback", 0);
    auto clean = impulse(k, p);
    // Verify the actual direct sample and every repeat independently, including both endpoints.
    for (float dry : {0.f, .6f, 1.f})
        for (float wet : {0.f, .3f, 1.f})
        {
            auto levels = p;
            levels[delay::dry] = dry;
            const auto summed = impulse(k, levels, 8192, 0, wet);
            for (int ch = 0; ch < 2; ++ch)
                for (size_t i = 0; i < clean[ch].size(); ++i)
                    check(std::abs(summed[ch][i] - ((i == 0 ? dry : 0.f) + wet * clean[ch][i])) < 1.e-6f,
                          "independent dry and wet paths add linearly");
        }
    UGCProcessor rig;
    auto getLevel = [&](const juce::String &key) { return rig.state.getRawParameterValue(key)->load(); };
    const auto modeID = id(6, k, "level_mode"), dryID = id(6, k, "dry");
    const auto mixID = commonId(6, "mix"), levelID = id(6, k, "linked_level");
    for (auto dry : {0.f, .23f, 1.f})
        for (auto wet : {0.f, .71f, 1.f})
        {
            rig.setValue(dryID, dry);
            rig.setValue(mixID, wet);
            rig.setLevelsSeparate(6, false);
            const float total = dry + wet, fraction = total == 0 ? .5f : wet / total;
            check(getLevel(modeID) == 0 && std::abs(getLevel(mixID) - fraction) < 1.e-6f &&
                      std::abs(getLevel(levelID) - total) < 1.e-6f, "combine stores balance and total");
            auto combined = p;
            combined[delay::levelMode] = 0;
            combined[delay::linkedLevel] = getLevel(levelID);
            auto rendered = impulse(k, combined, 8192, 0, getLevel(mixID));
            for (int ch = 0; ch < 2; ++ch)
                for (size_t i = 0; i < clean[ch].size(); ++i)
                    check(std::abs(rendered[ch][i] - ((i == 0 ? dry : 0.f) + wet * clean[ch][i])) < 1.e-6f,
                          "combining preserves the audible direct and echo levels");
            rig.setLevelsSeparate(6, true);
            check(getLevel(modeID) == 1 && std::abs(getLevel(mixID) - wet) < 1.e-6f &&
                      std::abs(getLevel(dryID) - dry) < 1.e-6f, "split restores both levels");
        }
    rig.setLevelsSeparate(6, false); // 100% dry and wet, total 2.
    rig.setValue(mixID, .8f);
    juce::MemoryBlock combinedState;
    rig.getStateInformation(combinedState);
    rig.setValue(levelID, 0);
    rig.setStateInformation(combinedState.getData(), (int)combinedState.getSize());
    rig.setLevelsSeparate(6, true);
    check(std::abs(getLevel(dryID) - .25f) < 1.e-6f && getLevel(mixID) == 1.f,
          "split after restore and Mix automation keeps the 1:4 ratio within both knob ranges");
    auto first = p;
    set(first, k, "first_drive", 18);
    const auto saturated = impulse(k, first);
    check(energy(saturated, 1536, 3000) < .75 * energy(clean, 1536, 3000),
          "first-echo saturation works with feedback zero");
    set(first, k, "first_drive", 0);
    set(first, k, "first_lp", 1200);
    check(energy(impulse(k, first), 1536, 3000) < .5 * energy(clean, 1536, 3000),
          "first-echo EQ works with feedback zero");
    for (int mode = 0; mode < 4; ++mode)
    {
        auto repeats = p;
        set(repeats, k, "mode", (float)mode);
        set(repeats, k, "taps", 1);
        set(repeats, k, "tap0_time", 32);
        set(repeats, k, "feedback", .65f);
        auto normal = impulse(k, repeats);
        set(repeats, k, "lp", 1500);
        set(repeats, k, "drive", 18);
        auto coloured = impulse(k, repeats);
        for (int c = 0; c < 2; ++c)
            check(std::equal(normal[c].begin(), normal[c].begin() + 3072, coloured[c].begin()),
                  "feedback coloration leaves the first repeat intact in every routing");
        check(energy(coloured, 3072, 4500) < .8 * energy(normal, 3072, 4500),
              "feedback coloration changes the second repeat");
    }
    set(p, k, "echo_path", 0);
    auto legacy = impulse(k, p);
    set(p, k, "first_drive", 18);
    set(p, k, "first_lp", 1500);
    check(impulse(k, p) == legacy, "legacy ignores all independent first-echo settings");

    rig.setValue(id(6, k, "dry"), .62f);
    rig.setValue(id(6, k, "time"), 50);
    rig.setValue(id(6, k, "feedback"), .55f);
    rig.setValue(id(6, k, "mode"), 2);
    rig.setValue(commonId(6, "mix"), .37f);
    double brightness[3][2]{};
    for (int voice = 0; voice < 3; ++voice)
    {
        rig.factoryModule(6, 3 + voice);
        check(rig.matchingDelayCharacter(6) == voice, "selected echo character is identified");
        std::vector<float> values;
        for (const auto &spec : specs(k))
            values.push_back(rig.state.getRawParameterValue(id(6, k, spec.key))->load());
        check(std::abs(values[0] - 50) < .001 && std::abs(values[4] - .55) < .0001 && values[13] == 2 &&
                  std::abs(rig.state.getRawParameterValue(commonId(6, "mix"))->load() - .37) < .0001,
              "echo character retains timing, feedback, routing and mix");
        check(std::abs(values[delay::dry] - .62f) < .0001f, "echo character retains dry level");
        values[delay::dry] = 0;
        auto high = impulse(k, values, 12032, 6000);
        auto mid = impulse(k, values, 12032, 750);
        for (int i = 0; i < 2; ++i)
        {
            const int start = i ? 9600 : 2400;
            brightness[voice][i] = 10 * std::log10(energy(high, start - 200, start + 1500) /
                                                   energy(mid, start - 200, start + 1500));
        }
        std::cout << delay::characterNames[voice] << " 6k/750 Hz first and fourth echoes "
                  << brightness[voice][0] << ", " << brightness[voice][1] << " dB\n";
        if (voice == 2)
        {
            const auto moving = impulse(k, values);
            set(values, k, "time_mode", 1);
            auto crossfaded = impulse(k, values);
            float maximum = 0;
            for (int c = 0; c < 2; ++c)
                for (size_t i = 0; i < moving[c].size(); ++i)
                    maximum = std::max(maximum, std::abs(crossfaded[c][i] - moving[c][i]));
            std::cout << "Tape moving heads at fixed time, glide/crossfade peak difference " << maximum << '\n';
            // Glide runs time through log/exp smoothing, unlike the explicit crossfade target.
            check(maximum < .0002f, "tape motion does not restart time crossfades");
            for (auto motion : {delay::wowDepth, delay::flutterDepth})
            {
                auto one = values;
                one[motion] = 0;
                check(impulse(k, one) != moving, "wow and flutter independently affect echo timing");
            }
        }
    }
    for (int repeat = 0; repeat < 2; ++repeat)
        check(brightness[1][repeat] < brightness[2][repeat] - 2 &&
                  brightness[2][repeat] < brightness[0][repeat] - .4, "factory echo spectra are distinct");
    check(brightness[1][1] < brightness[1][0] - 6, "analog feedback progressively rolls off highs");
    rig.setValue(id(6, k, "first_drive"), 11);
    juce::MemoryBlock state;
    rig.getStateInformation(state);
    rig.setValue(id(6, k, "first_drive"), 0);
    rig.setStateInformation(state.getData(), (int)state.getSize());
    auto value = [&](const char *key) { return rig.state.getRawParameterValue(id(6, k, key))->load(); };
    check(value("level_mode") == 1 && std::abs(value("dry") - .62f) < .0001f, "split levels round-trip");
    check(value("echo_path") == 1 && std::abs(value("first_drive") - 11) < .001f,
          "independent delay colour round-trips in a saved rig");
    auto old = juce::ValueTree::readFromData(state.getData(), state.getSize());
    for (const auto &spec : specs(k))
        if (spec.version >= 12)
            old.removeChild(old.getChildWithProperty("id", id(6, k, spec.key)), nullptr);
    state.reset();
    {
        juce::MemoryOutputStream stream(state, false);
        old.writeToStream(stream);
    }
    rig.setStateInformation(state.getData(), (int)state.getSize());
    check(value("echo_path") == 0 && value("first_drive") == 0, "pre-0.12 rigs select legacy audio path");
    check(std::abs(value("feedback_limit") - 99.95f) < .0001f && value("triplet_division") == 0 &&
              value("tap0_division") == 0 && value("tap3_division") == 0, "old rigs restore original timing and freeze limit");
    check(value("level_mode") == 0 && value("linked_level") == 1, "older rigs keep complementary Mix automation");
    rig.setValue(commonId(6, "mix"), .42f);
    rig.setLevelsSeparate(6, true);
    check(value("level_mode") == 1 && std::abs(value("dry") - .58f) < .0001f,
          "splitting a restored delay latches the current automated mix");
}
void modulationChecks()
{
    constexpr auto k = Kind::chorus;
    auto p = defaults(k);
    check(p[modulation::mode] == modulation::chorus, "existing modulation rigs default to chorus");
    set(p, k, "hp", 20);
    set(p, k, "lp", 20000);
    set(p, k, "mod_mode", modulation::phaser);
    set(p, k, "phaser_centre", 1000);
    set(p, k, "phaser_sweep", 0);
    const auto phased = impulse(k, p, 8192, 0, .5f);
    auto magnitude = [](const Stereo &signal, double hz)
    {
        double real = 0, imag = 0;
        for (size_t n = 0; n < signal[0].size(); ++n)
        {
            const double angle = juce::MathConstants<double>::twoPi * hz * n / 48000.;
            real += signal[0][n] * std::cos(angle);
            imag += signal[0][n] * std::sin(angle);
        }
        return std::hypot(real, imag);
    };
    check(magnitude(phased, 414) < .15 && magnitude(phased, 2414) < .15 && magnitude(phased, 1000) > .9,
          "four all-pass stages produce two notches around the phaser centre");

    set(p, k, "mod_mode", modulation::flanger);
    set(p, k, "flanger_delay", 2);
    set(p, k, "flanger_sweep", 0);
    const auto comb = impulse(k, p, 8192, 0, .5f);
    check(magnitude(comb, 250) < .15 && magnitude(comb, 750) < .15 && magnitude(comb, 500) > .9,
          "2 ms flanger produces evenly spaced comb notches");
    const auto noFeedback = impulse(k, p);
    set(p, k, "feedback", -.7f);
    const auto negative = impulse(k, p);
    set(p, k, "feedback", .7f);
    const auto positive = impulse(k, p);
    check(energy(positive, 0, 96) < 1.e-10 && positive[0][96] > .1f &&
              positive[0][192] - noFeedback[0][192] > .1f &&
              negative[0][192] - noFeedback[0][192] < -.1f, "signed flanger regeneration at 2 ms intervals");

    for (auto mode : {modulation::phaser, modulation::flanger})
    {
        p = defaults(k);
        p[modulation::mode] = (float)mode;
        set(p, k, "rate", 2);
        const auto free = impulse(k, p, 8192, 440);
        set(p, k, "sync", 1);
        set(p, k, "division", 2); // One beat at 120 BPM = 2 Hz.
        const auto synced = impulse(k, p, 8192, 440);
        check(free == synced && energy(free, 0, 8192) > .01 && free[0] != free[1],
              "tempo-synced sweep matches free rate and stereo phase separates channels");
        p[mode == modulation::phaser ? modulation::phaserSweep : modulation::flangerSweep] = 0;
        check(impulse(k, p, 8192, 440) != synced, "sweep depth audibly modulates the wet path");
    }
    UGCProcessor rig;
    const auto modeId = id(5, k, "mod_mode");
    juce::TemporaryFile saved(".ugcp");
    rig.setValue(modeId, modulation::flanger);
    rig.setValue(id(5, k, "flanger_delay"), 3.25f);
    check(rig.saveModule(5, saved.getFile()), "save flanger module");
    rig.setValue(modeId, modulation::phaser);
    check(rig.loadModule(5, saved.getFile()) && rig.state.getRawParameterValue(modeId)->load() == modulation::flanger &&
              rig.state.getRawParameterValue(id(5, k, "flanger_delay"))->load() == 3.25f, "restore mode and comb delay");
    for (int s = 0; s < slots; ++s)
        if (s != 5 && rig.present(s))
            rig.remove(s);
    rig.setValue(commonId(5, "enabled"), 1);
    rig.setValue(commonId(5, "mix"), .5f);
    rig.setValue(id(5, k, "feedback"), .8f);
    rig.prepareToPlay(48000, 64);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> live(2, 64);
    bool crossfaded = false;
    float last = 0, maxStep = 0;
    for (int block = 0; block < 240; ++block)
    {
        if (block >= 20 && block < 200 && block % 9 == 0)
            rig.setValue(modeId, (block / 9) % 3);
        for (int i = 0; i < 64; ++i)
            for (int c = 0; c < 2; ++c)
                live.setSample(c, i, .1f * std::sin((64 * block + i) * .0288f));
        rig.processBlock(live, midi);
        crossfaded |= rig.transitionActive.load();
        for (int i = 0; i < 64; ++i)
        {
            const float sample = live.getSample(0, i);
            check(std::isfinite(sample) && std::abs(sample) < 1, "modulation remains bounded while switching");
            maxStep = std::max(maxStep, std::abs(sample - last));
            last = sample;
        }
    }
    check(crossfaded && !rig.transitionActive.load() && maxStep < .03f && rig.renderedLatency.load() == 0,
          "rapid live mode changes complete the graph crossfade without steps or extra latency");
    rig.releaseResources();
    std::cout << "Phaser notches, flanger comb and feedback, stereo modulation, sync and preset checks passed\n";
}
void reverbChecks()
{
    constexpr auto k = Kind::reverb;
    UGCProcessor rig;
    const auto typeID = id(7, k, "reverb_type");
    auto value = [&](const char *key) { return rig.state.getRawParameterValue(id(7, k, key))->load(); };
    check(value("reverb_type") == space::chamber, "fresh chamber");
    check(rig.state.getParameter(id(7,k,"algorithm"))->getNumSteps() == 3, "original Algorithm retained");
    double minPower = 1.e8, maxPower = 0;
    Stereo previous;
    for (int mode = space::room; mode <= space::spring; ++mode)
    {
        auto p = defaults(k);
        p[space::type] = (float)mode;
        const auto wet = impulse(k, p, 144000);
        const auto power = energy(wet, 0, 144000);
        minPower = std::min(minPower, power);
        maxPower = std::max(maxPower, power);
        check(std::isfinite(power) && power > .001 && wet[0] != wet[1] && wet != previous,
              "distinct finite stereo reverb");
        previous = wet;
        auto held = impulse(k, p, 240000, 0, 1, 120, 12288, 144128);
        const auto before = energy(held, 48000, 72000), after = energy(held, 120000, 144000);
        check(before > 1.e-6 && after > before * .65 && after < before * 1.5 &&
              energy(held, 216000, 240000) < after * .02, "freeze holds a real tail then releases");
        std::cout << "Reverb " << mode << " wet dB " << 10 * std::log10(power / 2)
                  << " freeze change dB " << 10 * std::log10(after / before) << "\n";
        auto ducked = p;
        ducked[space::duckMode] = ducked[space::duck] = 1;
        ducked[space::duckThreshold] = -60;
        ducked[space::duckAttack] = .1f;
        ducked[space::duckRelease] = 500;
        const auto open = impulse(k, p, 24000, 440);
        check(energy(impulse(k, ducked, 24000, 440), 0, 24000) < energy(open, 0, 24000) * .1,
              "envelope ducking clears space for picking");
        p[space::decay] = .45f;
        check(energy(impulse(k, p, 72000), 48000, 72000) < .01 * energy(wet, 48000, 72000),
              "short decay reduces late energy");
        p[space::width] = 0;
        auto mono = impulse(k,p,12000);
        check(mono[0] == mono[1], "mono width");
        p = defaults(k);
        p[space::type] = (float)mode;
        p[space::levelMode] = 1;
        p[space::dry] = .7f;
        const auto split = impulse(k,p,12000,0,.6f);
        for (int n = 0; n < 12000; ++n)
            check(std::abs(split[0][n] - ((n == 0 ? .7f : 0.f) + .6f * wet[0][n])) < 1.e-5f,
                  "reverb dry and wet are independent");
        p[space::levelMode] = 0;
        p[mode == space::spring ? space::dispersion : mode == space::plate ? space::tank : space::shape] = 0;
        const auto edited = impulse(k,p,24000);
        check(!std::equal(edited[0].begin(),edited[0].end(),wet[0].begin()), "voice-specific control reaches DSP");
        rig.factoryModule(7,mode+2);
        check(value("reverb_type") == mode, "voice preset selects correct type");
        const auto decay = value("decay");
        juce::TemporaryFile file(".ugcp");
        check(rig.saveModule(7,file.getFile()), "save reverb preset");
        rig.setValue(typeID,0);
        check(rig.loadModule(7,file.getFile()) && value("reverb_type") == mode &&
              value("decay") == decay, "reverb preset round-trip");
    }
    check(maxPower < 3.2 * minPower, "less than 5.1 dB impulse energy spread");
    rig.setLevelsSeparate(7,true);
    rig.setValue(id(7,k,"dry"),.77f);
    rig.setValue(commonId(7,"mix"),.57f);
    rig.setLevelsSeparate(7,false);
    rig.setLevelsSeparate(7,true);
    check(std::abs(value("dry")-.77f)<.0001f &&
          std::abs(rig.state.getRawParameterValue(commonId(7,"mix"))->load()-.57f)<.0001f,
          "reverb level linking preserves gain");
    for (int s=0; s<slots; ++s)
        if (s!=7 && rig.present(s)) rig.remove(s);
    rig.setValue(id(7,k,"decay"),10);
    rig.setValue(id(7,k,"low_decay"),.25f);
    rig.setValue(id(7,k,"high_decay"),.1f);
    check(rig.getTailLengthSeconds() >= 15, "mid decay included in host tail");
    rig.prepareToPlay(48000,64);
    juce::AudioBuffer<float> b(2,64);
    juce::MidiBuffer midi;
    bool faded=false;
    float last=0, maxStep=0;
    for(int block=0;block<720;++block)
    {
        if(block%90==0) rig.setValue(typeID,(block/90)%7);
        for(int n=0;n<64;++n)
            for(int c=0;c<2;++c)
                b.setSample(c,n,.08f*std::sin((block*64+n)*.0432f));
        rig.processBlock(b,midi);
        faded |= rig.transitionActive.load();
        for(int n=0;n<64;++n)
        {
            const float x=b.getSample(0,n);
            check(std::isfinite(x) && std::abs(x)<1, "finite reverb transition");
            maxStep=std::max(maxStep,std::abs(x-last));
            last=x;
        }
    }
    check(faded && !rig.transitionActive.load() && rig.renderedLatency.load()==0 && maxStep<.05f,
          "reverb transition and zero additional latency");
    rig.releaseResources();
    std::cout << "Reverb live type change peak step " << maxStep << "\n";
}
} // namespace
void spaceControlChecks()
{
    delayTimingChecks();
    delayColourChecks();
    delaySwitchPlayback();
    modulationChecks();
    reverbChecks();
    using namespace ugc;
    {
        auto p = defaults(Kind::delay);
        set(p, Kind::delay, "time", 10);
        set(p, Kind::delay, "feedback", .5f);
        set(p, Kind::delay, "mode", 2);
        auto ping = impulse(Kind::delay, p);
        check(peak(ping[0], 480) > .1f && peak(ping[1], 480) < 1.e-6f && peak(ping[1], 960) > .01f,
              "ping-pong alternates left then right repeats");
        set(p, Kind::delay, "mode", 0);
        set(p, Kind::delay, "independent", 1);
        set(p, Kind::delay, "right_time", 20);
        auto independent = impulse(Kind::delay, p);
        check(peak(independent[0], 480) > .1f && peak(independent[1], 480) < 1.e-6f &&
                  peak(independent[1], 960) > .1f,
              "independent right delay time");
        set(p, Kind::delay, "mode", 3);
        set(p, Kind::delay, "taps", 2);
        set(p, Kind::delay, "feedback", 0);
        set(p, Kind::delay, "tap0_time", 10);
        set(p, Kind::delay, "tap0_pan", -1);
        set(p, Kind::delay, "tap1_time", 20);
        set(p, Kind::delay, "tap1_pan", 1);
        auto taps = impulse(Kind::delay, p);
        check(peak(taps[0], 480) > .05f && peak(taps[1], 480) < 1.e-6f && peak(taps[1], 960) > .05f,
              "multi-tap times and pan routes");
        auto jump = [](int mode)
        {
            SlotDSP dsp;
            dsp.prepare(48000);
            dsp.setSmoothing(0);
            auto p = defaults(Kind::delay);
            set(p, Kind::delay, "feedback", 0);
            set(p, Kind::delay, "time", 10);
            set(p, Kind::delay, "time_mode", (float)mode);
            juce::AudioBuffer<float> b(2, 256), raw(2, 256);
            float previous = 0, maximum = 0;
            for (int block = 0; block < 80; ++block)
            {
                if (block == 40)
                    set(p, Kind::delay, "time", 13.17f);
                for (int c = 0; c < 2; ++c)
                    for (int j = 0; j < 256; ++j)
                        b.setSample(c, j, .1f * std::sin((block * 256 + j) * .017));
                raw.makeCopyOf(b);
                dsp.process(b, raw, Kind::delay, p.data(), 0, 0, 1, true, false, 120, nullptr);
                for (int j = 0; j < 256; ++j)
                {
                    float value = b.getSample(0, j);
                    if (block >= 40 && block < 45)
                        maximum = std::max(maximum, std::abs(value - previous));
                    previous = value;
                }
            }
            return maximum;
        };
        float step = jump(0), fade = jump(1);
        std::cout << "Delay time edit maximum sample delta step " << step << " / crossfade " << fade << "\n";
        check(fade < step * .2f, "delay time crossfade reduces read-head discontinuity");
    }
    {
        auto p = defaults(Kind::chorus);
        set(p, Kind::chorus, "voices", 1);
        set(p, Kind::chorus, "v0_pan", 1);
        auto pan = impulse(Kind::chorus, p);
        double left = 0, right = 0;
        for (float x : pan[0])
            left += x * x;
        for (float x : pan[1])
            right += x * x;
        check(left < 1.e-12 && right > .0001, "chorus voice pan controls stereo balance");
        set(p, Kind::chorus, "v0_pan", 0);
        set(p, Kind::chorus, "sync", 1);
        set(p, Kind::chorus, "division", 2);
        auto first = impulse(Kind::chorus, p);
        set(p, Kind::chorus, "v0_phase", 180);
        auto second = impulse(Kind::chorus, p);
        double difference = 0;
        for (size_t i = 0; i < first[0].size(); ++i)
            difference += std::abs(first[0][i] - second[0][i]);
        check(difference > .01, "chorus independent phase changes modulated response");
    }
    {
        auto p = defaults(Kind::reverb);
        set(p, Kind::reverb, "algorithm", 1);
        set(p, Kind::reverb, "decay", .5f);
        auto shortTail = impulse(Kind::reverb, p, 144000);
        set(p, Kind::reverb, "decay", 4);
        auto longTail = impulse(Kind::reverb, p, 144000);
        double shorter = energy(shortTail, 48000, 96000), longer = energy(longTail, 48000, 96000);
        std::cout << "Network reverb late energy short " << shorter << " / long " << longer << "\n";
        check(longer > shorter * 20 && longer > .0000001, "reverb decay independently extends tail");
        set(p, Kind::reverb, "late_blend", 0);
        set(p, Kind::reverb, "early_pattern", 0);
        auto compact = impulse(Kind::reverb, p);
        set(p, Kind::reverb, "early_pattern", 2);
        auto slap = impulse(Kind::reverb, p);
        check(energy(compact, 0, 1600) > energy(slap, 0, 1600) * 2,
              "early reflection pattern changes arrival times");
        for (int algorithm = 1; algorithm <= 2; ++algorithm)
        {
            set(p, Kind::reverb, "algorithm", (float)algorithm);
            set(p, Kind::reverb, "decay", 20);
            set(p, Kind::reverb, "low_decay", 2);
            set(p, Kind::reverb, "high_decay", 2);
            set(p, Kind::reverb, "late_blend", 1);
            set(p, Kind::reverb, "size", 1);
            set(p, Kind::reverb, "diffusion", 1);
            set(p, Kind::reverb, "freeze", 1);
            auto frozen = impulse(Kind::reverb, p, 24000);
            check(std::isfinite(energy(frozen, 0, 24000)), "network freeze finite");
        }
    }
    {
        UGCProcessor p;
        for (int s = 0; s < slots; ++s)
            p.remove(s);
        p.setValue("output", 0);
        p.prepareToPlay(48000, 64);
        juce::AudioBuffer<float> b(2, 64);
        juce::MidiBuffer midi;
        auto process = [&](float l, float r, int blocks)
        {
            for (int block = 0; block < blocks; ++block)
            {
                for (int i = 0; i < 64; ++i)
                {
                    b.setSample(0, i, l);
                    b.setSample(1, i, r);
                }
                p.processBlock(b, midi);
            }
        };
        p.setValue("channel_mode", 1);
        process(.2f, -.1f, 40);
        check(std::abs(b.getSample(0, 63) - .2f) < 1.e-5 && std::abs(b.getSample(1, 63) - .2f) < 1.e-5,
              "left mono input routing");
        p.setValue("channel_mode", 0);
        p.setValue("io_polarity", 2);
        process(.2f, -.1f, 40);
        check(std::abs(b.getSample(0, 63) - .2f) < 1.e-5 && std::abs(b.getSample(1, 63) - .1f) < 1.e-5,
              "independent input polarity");
        p.setValue("mono_check", 1);
        process(.2f, -.1f, 40);
        check(std::abs(b.getSample(0, 63) - .15f) < 1.e-5 && std::abs(b.getSample(1, 63) - .15f) < 1.e-5,
              "output mono check");
        p.setValue("io_balance", 1);
        process(.2f, -.1f, 40);
        check(std::abs(b.getSample(0, 63)) < 1.e-5, "output balance");
        p.setValue("dc_block", 1);
        process(.25f, .25f, 1000);
        check(b.getMagnitude(0, 64) < 1.e-4, "DC filter removes sustained offset");
        p.setValue("dc_block", 0);
        p.setValue("mono_check", 0);
        p.setValue("io_polarity", 0);
        p.setValue("io_balance", 0);
        process(0, 0, 40);
        p.setValue("clip_hold", 100);
        process(1.1f, 1.1f, 1);
        process(0, 0, 5);
        check(p.inputClip.load() && p.outputClip.load(), "clip latch holds after overload");
        process(0, 0, 100);
        check(!p.inputClip.load() && !p.outputClip.load(), "clip latch expires");
        // Isolate display formatting from the worker that is still analysing the I/O test signal.
        p.releaseResources();
        p.tunerHz = 82.4069f;
        p.setValue("tuner_mode", 1);
        check(p.tunerText(.05).contains("S6 E2") && p.tunerText(.05).contains("Hz"),
              "standard guitar target and Hz display");
        p.tunerHz = 73.4162f;
        p.setValue("tuning", 1);
        check(p.tunerText(.05).contains("S6 D2"), "Drop D guitar target");
        p.setValue("tuning", 6);
        p.setValue("tuner_s6", 36);
        p.tunerHz = 65.4064f;
        check(p.tunerText(.05).contains("S6 C2"), "custom target note");
    }
    for (int preset = 0; preset < 4; ++preset)
    {
        UGCProcessor p;
        p.factoryRig(preset);
        // Check the original voicing independently of the DI-based final output calibration.
        constexpr float originalOutput[] = {.77f, -.22f, .26f, 6.55f};
        constexpr float calibrated[] = {-1.25f, .71f, -.09f, 4.97f};
        check(std::abs(p.state.getRawParameterValue("output")->load() - calibrated[preset]) < .001f,
              "DI calibration of the four original rigs");
        p.setValue("output", originalOutput[preset]);
        p.prepareToPlay(48000, 256);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        double energy = 0;
        int count = 0;
        for (int block = 0; block < 600; ++block)
        {
            for (int j = 0; j < 256; ++j)
            {
                double t = (block * 256 + j) / 48000.;
                float value = .07f * (float)(std::sin(2 * juce::MathConstants<double>::pi * 110 * t) +
                                             .5 * std::sin(2 * juce::MathConstants<double>::pi * 165 * t) +
                                             .3 * std::sin(2 * juce::MathConstants<double>::pi * 247 * t));
                b.setSample(0, j, value);
                b.setSample(1, j, value);
            }
            p.processBlock(b, midi);
            if (block >= 200)
                for (int j = 0; j < 256; ++j)
                {
                    energy += b.getSample(0, j) * b.getSample(0, j);
                    ++count;
                }
        }
        double rms = std::sqrt(energy / count);
        std::cout << "Factory rig " << preset << " RMS " << rms << " calibration "
                  << 20 * std::log10(.06 / rms) << " dB\n";
        check(std::isfinite(rms) && std::abs(rms - .06) < .002,
              "factory rig reference level matches RMS 0.06");
    }
    std::cout << "Spatial effects, tuner, I/O and factory rig checks passed\n";
}
