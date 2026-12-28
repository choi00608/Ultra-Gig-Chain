#include "../Source/Processor.h"
#include "../Source/AmpGain.h"
#include <complex>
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
std::vector<float> defaults()
{
    std::vector<float> p;
    for (const auto &s : specs(Kind::cabinet))
        p.push_back(s.def);
    return p;
}
std::vector<float> render(const std::vector<float> &p, double rate = 48000, bool impulse = false)
{
    CabinetPickup pickup;
    pickup.prepare(rate);
    std::vector<float> result;
    juce::AudioBuffer<float> b(2, 127);
    for (int block = 0; block < 200; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 127; ++j)
            {
                int sample = block * 127 + j;
                b.setSample(c, j,
                            impulse ? (sample == 0 ? .5f : 0)
                                    : .1f * std::sin(sample * (.071f + c * .032f)) +
                                          .05f * std::sin(sample * .63f));
            }
        pickup.process(b, p.data());
        for (int j = 0; j < 127; ++j)
        {
            float v = b.getSample(0, j);
            check(std::isfinite(v) && std::abs(v) < 10, "finite bounded microphone output");
            result.push_back(v);
        }
    }
    pickup.reset();
    b.clear();
    pickup.process(b, p.data());
    check(b.getMagnitude(0, 127) == 0, "pickup reset does not replay old delay/filter history");
    return result;
}
double difference(const std::vector<float> &a, const std::vector<float> &b)
{
    double sum = 0;
    for (size_t i = 0; i < a.size(); ++i)
        sum += std::abs(a[i] - b[i]);
    return sum / a.size();
}
// Measure a coherent 48 kHz tone after the filters and sag envelope have settled.
struct Tone
{
    double fundamentalDb, harmonicsPercent;
};
Tone tone(Kind kind, const std::vector<float> &params, int hz)
{
    constexpr int period = 128;
    SlotDSP dsp;
    dsp.prepare(48000, 1);
    juce::AudioBuffer<float> b(2, period), dry(2, period);
    const double step = hz * juce::MathConstants<double>::twoPi / 48000;
    for (int n = 0; n < period; ++n)
        for (int c = 0; c < 2; ++c)
            dry.setSample(c, n, .12f * (float)std::sin(n * step));
    for (int i = 0; i < 260; ++i)
    {
        b.makeCopyOf(dry, true);
        dsp.process(b, dry, kind, params.data(), 0, 0, 1, true, false, 120, nullptr);
    }
    double fundamental = 0, harmonics = 0;
    for (int h = 1; h <= 7 && hz * h < 24000; ++h)
    {
        std::complex<double> bin{};
        for (int n = 0; n < period; ++n)
            bin += (double)b.getSample(0, n) * std::polar(1., -step * h * n);
        if (h == 1)
            fundamental = std::abs(bin);
        else
            harmonics += std::norm(bin);
    }
    return {20 * std::log10(2 * fundamental / period), 100 * std::sqrt(harmonics) / fundamental};
}
} // namespace
void cabinetChecks(const juce::File &root, bool calibrate)
{
    using namespace ugc;
    using namespace cabinet;
    auto p = defaults();
    check(p.size() == parameterCount, "cabinet parameter append order");
    auto neutral = render(p);
    for (size_t n = 0; n < neutral.size(); ++n)
        check(neutral[n] == .1f * std::sin(n * .071f) + .05f * std::sin(n * .63f),
              "one speaker with pickup off preserves input exactly");
    p[speakers] = 1;
    check(difference(neutral, render(p)) > .001, "second speaker changes array voicing");
    p = defaults();
    p[micEnabled] = 1;
    auto close = render(p);
    for (int t = 1; t < 4; ++t)
    {
        p[micBase + type] = (float)t;
        check(difference(close, render(p)) > .001, "microphone types have distinct responses");
    }
    p = defaults();
    p[micEnabled] = 1;
    p[micBase + angle] = 90;
    check(difference(close, render(p)) > .001, "microphone angle changes tone");
    p[micBase + angle] = 0;
    p[micBase + position] = 1;
    check(difference(close, render(p)) > .001, "cone position changes tone");
    for (double rate : {44100., 48000., 96000., 192000.})
    {
        p[micBase + distance] = 200;
        auto far = render(p, rate, true);
        const int arrival = (int)(2 * rate / 343);
        for (int j = 0; j < arrival; ++j)
            check(far[j] == 0, "distance preserves causal acoustic arrival");
        check(std::abs(far[arrival]) > 1.e-9f, "distance delay arrives without an extra block");
    }
    p = defaults();
    p[micEnabled] = 1;
    p[micCount] = 1;
    std::copy_n(p.begin() + micBase, micStride, p.begin() + micBase + micStride);
    check(difference(close, render(p)) < 1.e-7, "identical dual mics do not double the level");
    p[micBase + micStride + polarity] = 1;
    auto cancelled = render(p);
    for (auto value : cancelled)
        check(value == 0, "opposite polarity identical microphones cancel");
    p[micCount] = 0;
    p[micBase + pan] = 1;
    for (auto value : render(p))
        check(value == 0, "right mic balance removes left output");
    UGCProcessor processor;
    for (auto kind : {Kind::amp, Kind::cabinet})
    {
        const int slot = kind == Kind::amp ? 3 : 4, first = kind == Kind::amp ? 10 : 3;
        std::vector<std::vector<float>> responses;
        for (int preset = 0; preset < 6; ++preset)
        {
            processor.factoryModule(slot, first + preset);
            std::vector<float> params;
            for (const auto &spec : specs(kind))
            {
                const auto value = processor.state.getRawParameterValue(id(slot, kind, spec.key))->load();
                check(value >= spec.lo && value <= spec.hi, "preset parameters stay in range");
                params.push_back(value);
            }
            if (kind == Kind::amp)
            {
                auto sweep = params;
                check(sweep[ampGain::profileIndex] == preset + 1 && sweep[ampGain::gainIndex] == 5,
                      "amp factory selects linked gain at centre");
                sweep[ampGain::gainIndex] = 0;
                auto low = tone(kind, sweep, 375);
                for (float gain : {2.5f, 5.f, 7.5f})
                {
                    sweep[ampGain::gainIndex] = gain;
                    auto measured = tone(kind, sweep, 375);
                    auto manual = sweep;
                    manual[ampGain::profileIndex] = 0;
                    for (const auto &track : ampGain::profile(preset + 1).tracks)
                        manual[track.target] = track.applied(manual[track.target], gain, Kind::amp);
                    auto expected = tone(kind, manual, 375);
                    check(std::abs(measured.fundamentalDb - expected.fundamentalDb) < .0001 &&
                              std::abs(measured.harmonicsPercent - expected.harmonicsPercent) < .0001,
                          "linked amp renders the independently editable stage controls");
                }
                sweep[ampGain::gainIndex] = 10;
                auto high = tone(kind, sweep, 375);
                std::cout << "Amp " << preset << " gain 0/10 harmonics % " << low.harmonicsPercent
                          << " / " << high.harmonicsPercent << " fundamental dB " << low.fundamentalDb << " / " << high.fundamentalDb << '\n';
                check(high.harmonicsPercent > low.harmonicsPercent && high.fundamentalDb > low.fundamentalDb,
                      "amp gain changes clipping spectrum and fundamental level");
            }
            else
            {
                auto placement = params;
                placement[micCount] = 0;
                placement[micBase + type] = 0;
                placement[micBase + angle] = 0;
                placement[micBase + distance] = 5;
                placement[micBase + position] = 0;
                const auto centre = tone(kind, placement, 6000).fundamentalDb - tone(kind, placement, 375).fundamentalDb;
                placement[micBase + position] = 1;
                const auto edge = tone(kind, placement, 6000).fundamentalDb - tone(kind, placement, 375).fundamentalDb;
                std::cout << "Cab " << preset << " cone edge change 6k/375 Hz " << edge - centre << " dB\n";
                check(edge < centre - 1, "edge placement softens speaker top end");
                placement[edgeLoss] = placement[edgeRoll] = 0;
                check(std::abs(tone(kind, placement, 6000).fundamentalDb - tone(kind, placement, 375).fundamentalDb - centre) < .01,
                      "manual cone settings can neutralise position colour");
            }
            SlotDSP dsp;
            dsp.prepare(48000, 2);
            juce::AudioBuffer<float> b(2, 127), dry(2, 127);
            std::vector<float> response;
            double energy = 0;
            const auto output = processor.state.getRawParameterValue(commonId(slot, "output"))->load();
            for (int block = 0; block < 300; ++block)
            {
                for (int c = 0; c < 2; ++c)
                    for (int j = 0; j < 127; ++j)
                    {
                        const double t = (block * 127 + j) * juce::MathConstants<double>::twoPi / 48000;
                        b.setSample(c, j,
                                    .07f * (float)(std::sin(110 * t) + .5 * std::sin(165 * t) +
                                                   .3 * std::sin(247 * t)));
                    }
                dry.makeCopyOf(b, true);
                dsp.process(b, dry, kind, params.data(), 0, output, 1, true, false, 120, nullptr);
                if (block > 100)
                    for (int j = 0; j < 127; ++j)
                    {
                        auto v = b.getSample(0, j);
                        check(std::isfinite(v) && std::abs(v) < 2, "preset bounded output");
                        response.push_back(v);
                        energy += v * v;
                    }
            }
            check(energy > .01, "preset produces audible output");
            check(calibrate || std::abs(std::sqrt(energy / response.size()) - .06) < .0002,
                  "factory voices use comparable fixed reference levels");
            for (const auto &other : responses)
                check(difference(other, response) > .0001, "all six presets produce distinct output");
            std::cout << name(kind) << " preset " << preset << " RMS " << std::sqrt(energy / response.size())
                      << " output trim " << output << " correction "
                      << 20 * std::log10(.06 / std::sqrt(energy / response.size())) << '\n';
            responses.push_back(std::move(response));
        }
    }
    processor.factoryModule(4, 8);
    processor.setValue(id(4, Kind::cabinet, "mic1_angle"), 63);
    processor.setValue(id(4, Kind::cabinet, "mic1_distance"), 87);
    processor.setValue(id(3, Kind::amp, "amp_gain"), 8);
    processor.setValue(id(3, Kind::amp, "s0_drive"), 18);
    processor.setValue(id(4, Kind::cabinet, "edge_loss"), 9);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    UGCProcessor restored;
    restored.setStateInformation(state.getData(), (int)state.getSize());
    auto ampValue = [&](const char *key) { return restored.state.getRawParameterValue(id(3, Kind::amp, key))->load(); };
    check(ampValue("amp_gain") == 8 && ampValue("amp_link") == 6 && ampValue("s0_drive") == 18,
          "restored amp retains independent manual gain and linked position");
    auto value = [&](const char *key)
    { return restored.state.getRawParameterValue(id(4, Kind::cabinet, key))->load(); };
    check(value("edge_loss") == 9, "restored cabinet retains manual speaker dispersion");
    check(value("speakers") == 1 && value("mic_count") == 1 && std::abs(value("mic1_angle") - 63) < .001f &&
              std::abs(value("mic1_distance") - 87) < .001f,
          "rig restores speaker and independent microphone settings");
    auto file = root.getChildFile("build/cabinet-roundtrip.ugcp");
    check(processor.saveModule(4, file), "save cabinet preset");
    restored.resetModule(4);
    check(restored.loadModule(4, file) && std::abs(value("mic1_angle") - 63) < .001f,
          "load cabinet preset with mics");
    file.deleteFile();
    auto old = juce::ValueTree::readFromData(state.getData(), state.getSize());
    for (int slot = 0; slot < slots; ++slot)
        for (const auto &spec : specs(Kind::cabinet))
            if (spec.version >= 6)
                old.removeChild(old.getChildWithProperty("id", id(slot, Kind::cabinet, spec.key)), nullptr);
    for (const auto &spec : specs(Kind::amp))
        if (spec.version == 11)
            old.removeChild(old.getChildWithProperty("id", id(3, Kind::amp, spec.key)), nullptr);
    state.reset();
    {
        juce::MemoryOutputStream stream(state, false);
        old.writeToStream(stream);
    }
    restored.setStateInformation(state.getData(), (int)state.getSize());
    check(ampValue("amp_link") == 0 && ampValue("s0_drive") == 18 && value("edge_loss") == 5 &&
              std::abs(value("edge_roll") - .35f) < .00001f, "old amp and cabinet restore historical controls");
    check(value("speakers") == 0 && value("mic_enabled") == 0 && value("mic_count") == 0 &&
              value("mic_response") == 0,
          "old rig restores the legacy one-speaker path without adding microphones");
    check(std::abs(value("hp") - 90) < .001f && std::abs(value("midgain") - 2) < .001f,
          "old cabinet tone parameters are retained");
    std::cout << "Amp presets, cabinet pickup, distance/phase, reset and compatibility checks passed\n";
}
