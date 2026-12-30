#include "Parameters.h"
#include "AmpGain.h"
namespace ugc
{
static Spec f(const char *k, const char *n, float l, float h, float d, const char *u = "", bool log = false)
{
    return {k, n, u, l, h, d, 0, log, {}};
}
static Spec i(const char *k, const char *n, int l, int h, int d)
{
    auto s = f(k, n, (float)l, (float)h, (float)d);
    s.step = 1;
    return s;
}
static Spec c(const char *k, const char *n, juce::StringArray a, int d = 0)
{
    auto s = i(k, n, 0, a.size() - 1, d);
    s.choices = a;
    return s;
}
juce::String name(Kind k)
{
    static const char *names[] = {"Empty",  "EQ",      "Compressor", "Drive",
                                  "Amp FX", "Cabinet", "Mic Preamp", "IR / WAV",
                                  "Delay",  "Phase Shifter", "Reverb", "Gate / Expander", "Reverb+", "NAM"};
    static_assert(std::size(names) == (size_t)Kind::count);
    return names[(int)k];
}
const std::vector<Spec> &specs(Kind k)
{
    static const auto all = []
    {
        std::array<std::vector<Spec>, (int)Kind::count> a;
        auto &eq = a[(int)Kind::eq];
        eq.push_back(c("target", "Channels", {"Stereo", "Left", "Right", "Mid", "Side"}));
        eq.push_back(f("scale", "Gain scale", 0, 2, 1));
        for (int b = 0; b < 6; ++b)
        {
            auto add = [&](Spec s)
            {
                s.key = "b" + juce::String(b) + "_" + s.key;
                s.name = "Band " + juce::String(b + 1) + " / " + s.name;
                eq.push_back(s);
            };
            add(c("on", "Enabled", {"Off", "On"}, b < 3 ? 1 : 0));
            add(c("shape", "Type",
                  {"Bell", "Low shelf", "High shelf", "High pass", "Low pass", "Notch", "Band pass"}));
            add(f("freq", "Frequency", 20, 20000, std::min(18000.f, 100.f * std::pow(3.f, (float)b)), "Hz",
                  true));
            add(f("gain", "Gain", -24, 24, 0, "dB"));
            add(f("q", "Q", .1f, 12, .707f, "", true));
        }
        auto dyn = std::vector<Spec>{f("threshold", "Threshold", -80, 0, -24, "dB"),
                                     f("ratio", "Ratio", 1, 30, 4),
                                     f("knee", "Knee", 0, 24, 6, "dB"),
                                     f("attack", "Attack", .1f, 200, 10, "ms", true),
                                     f("release", "Release", 5, 2000, 150, "ms", true),
                                     f("hold", "Hold", 0, 500, 0, "ms"),
                                     f("range", "Maximum reduction", 0, 90, 60, "dB"),
                                     f("rms", "RMS blend", 0, 1, .5f),
                                     f("sc_hp", "Detector low cut", 20, 2000, 40, "Hz", true),
                                     f("sc_lp", "Detector high cut", 1000, 20000, 20000, "Hz", true),
                                     c("source", "Detector source", {"Module input", "Chain input"}),
                                     f("link", "Stereo link", 0, 1, 1),
                                     f("makeup", "Makeup", -24, 24, 0, "dB")};
        a[(int)Kind::compressor] = dyn;
        a[(int)Kind::gate] = dyn;
        a[(int)Kind::gate][0].def = -55;
        a[(int)Kind::gate][1].def = 8;
        a[(int)Kind::gate][3].def = 2;
        a[(int)Kind::gate].push_back(f("hysteresis", "Hysteresis", 0, 20, 4, "dB"));
        for (auto kind : {Kind::drive, Kind::amp, Kind::preamp})
        {
            auto &v = a[(int)kind];
            v = {f("hp", "Input low cut", 20, 2000, kind == Kind::amp ? 80.f : 20.f, "Hz", true),
                 f("lp", "Input high cut", 1000, 20000, 20000, "Hz", true),
                 i("stages", "Active stages", 1, 4, kind == Kind::amp ? 2 : 1),
                 f("bass", "Bass", -18, 18, 0, "dB"),
                 f("mid", "Middle", -18, 18, 0, "dB"),
                 f("treble", "Treble", -18, 18, 0, "dB"),
                 f("midfreq", "Mid frequency", 150, 4000, 800, "Hz", true),
                 f("midq", "Mid Q", .2f, 5, .7f),
                 f("posthp", "Output low cut", 20, 1000, 20, "Hz", true),
                 f("postlp", "Output high cut", 1000, 20000, 18000, "Hz", true)};
            for (int st = 0; st < 4; ++st)
            {
                auto add = [&](Spec s)
                {
                    s.key = "s" + juce::String(st) + "_" + s.key;
                    s.name = "Stage " + juce::String(st + 1) + " / " + s.name;
                    v.push_back(s);
                };
                add(f("drive", "Drive", -12, 36,
                      kind == Kind::amp     ? 8.f
                      : kind == Kind::drive ? 12.f
                                            : 0.f,
                      "dB"));
                add(c("shape", "Curve", {"Tanh", "Atan", "Soft clip", "Hard clip", "Foldback", "Custom"}));
                add(f("hard", "Hardness", .5f, 4, 1));
                add(f("positive", "Positive threshold", .1f, 2, 1));
                add(f("negative", "Negative threshold", .1f, 2, 1));
                add(f("bias", "Bias", -.8f, .8f, 0));
                add(f("asym", "Asymmetry", -.8f, .8f, 0));
                add(f("level", "Level", -30, 12, -6, "dB"));
                add(f("hp", "Low cut", 20, 1000, 20, "Hz", true));
                add(f("lp", "High cut", 1000, 20000, 20000, "Hz", true));
            }
            for (int p = 0; p < 9; ++p)
                v.push_back(f(("curve" + juce::String(p)).toRawUTF8(),
                              ("Custom curve point " + juce::String(p + 1)).toRawUTF8(), -1, 1,
                              ((float)p - 4) / 4));
            if (kind == Kind::amp)
            {
                v.push_back(c("tonepos", "Tone position", {"Before stages", "After stages"}, 1));
                v.push_back(f("master", "Master drive", 0, 24, 3, "dB"));
                v.push_back(f("presence", "Presence", -18, 18, 0, "dB"));
                v.push_back(f("depth", "Depth", -18, 18, 0, "dB"));
            }
        }
        a[(int)Kind::cabinet] = {f("hp", "Low cut", 20, 500, 70, "Hz", true),
                                 f("lp", "High cut", 1000, 18000, 6500, "Hz", true),
                                 f("resfreq", "Low resonance", 40, 400, 110, "Hz", true),
                                 f("resgain", "Resonance gain", -18, 18, 3, "dB"),
                                 f("resq", "Resonance Q", .2f, 8, 1),
                                 f("midfreq", "Mid peak", 200, 5000, 1400, "Hz", true),
                                 f("midgain", "Mid gain", -18, 18, -3, "dB"),
                                 f("midq", "Mid Q", .2f, 10, 1),
                                 f("notchfreq", "Notch frequency", 200, 10000, 3500, "Hz", true),
                                 f("notchgain", "Notch depth", -24, 0, -4, "dB"),
                                 f("notchq", "Notch Q", .2f, 10, 2),
                                 f("highfreq", "High peak", 1000, 16000, 4500, "Hz", true),
                                 f("highgain", "High gain", -18, 18, 0, "dB")};
        a[(int)Kind::ir] = {f("balance", "A / B blend", 0, 1, 0),
                            f("a_gain", "IR A gain", -36, 18, 0, "dB"),
                            f("b_gain", "IR B gain", -36, 18, 0, "dB"),
                            c("a_polarity", "IR A polarity", {"Normal", "Invert"}),
                            c("b_polarity", "IR B polarity", {"Normal", "Invert"}),
                            f("a_offset", "IR A delay", 0, 100, 0, "ms"),
                            f("b_offset", "IR B delay", 0, 100, 0, "ms"),
                            f("start", "Trim start", 0, 9000, 0, "ms"),
                            f("length", "Maximum length", 10, 10000, 2000, "ms", true),
                            f("fade", "End fade", 0, 100, 5, "ms"),
                            c("normalize", "Normalize", {"Off", "Peak"}),
                            f("hp", "Low cut", 20, 1000, 20, "Hz", true),
                            f("lp", "High cut", 1000, 20000, 20000, "Hz", true)};
        juce::StringArray regularNotes, triplets{"Use Division"}, tapNotes{"Milliseconds"};
        for (int n = 0; n < (int)std::size(delay::notes); ++n)
        {
            (n < delay::straightAndDotted ? regularNotes : triplets).add(delay::notes[n].name);
            tapNotes.add(delay::notes[n].name);
        }
        a[(int)Kind::delay] = {
            f("time", "Time", 1, 2000, 350, "ms", true),
            c("sync", "Tempo sync", {"Off", "On"}),
            c("division", "Division", regularNotes, 3),
            f("offset", "Right offset", -100, 100, 0, "ms"),
            f("feedback", "Feedback", 0, .95f, .35f),
            f("cross", "Cross feedback", 0, 1, 0),
            f("hp", "Repeat low cut", 20, 2000, 100, "Hz", true),
            f("lp", "Repeat high cut", 500, 20000, 6000, "Hz", true),
            f("drive", "Repeat saturation", 0, 18, 0, "dB"),
            f("duck", "Ducking", 0, 1, 0),
            f("width", "Width", 0, 1, 1),
            c("freeze", "Freeze", {"Off", "On"})};
        a[(int)Kind::chorus] = {f("rate", "Rate", .05f, 10, .7f, "Hz", true),
                                f("depth", "Depth", 0, 12, 4, "ms"),
                                f("base", "Base delay", 2, 30, 15, "ms"),
                                i("voices", "Voices", 1, 4, 2),
                                f("phase", "Stereo phase", 0, 180, 90, "deg"),
                                f("spread", "Voice spread", 0, 1, .5f),
                                f("feedback", "Feedback", -.8f, .8f, 0),
                                c("wave", "Waveform", {"Sine", "Triangle"}),
                                f("hp", "Wet low cut", 20, 2000, 100, "Hz", true),
                                f("lp", "Wet high cut", 1000, 20000, 12000, "Hz", true),
                                f("width", "Width", 0, 1, 1)};
        a[(int)Kind::reverb] = {f("size", "Size", 0, 1, .65f),
                                f("damping", "Damping", 0, 1, .5f),
                                f("predelay", "Pre-delay", 0, 200, 20, "ms"),
                                f("width", "Width", 0, 1, 1),
                                f("hp", "Low cut", 20, 2000, 150, "Hz", true),
                                f("lp", "High cut", 500, 20000, 8000, "Hz", true),
                                f("duck", "Ducking", 0, 1, 0),
                                c("freeze", "Freeze", {"Off", "On"})};
        // Append-only parameter extension: v1 IDs and AU version ordering remain stable.
        auto append = [&](Kind kind, Spec spec)
        {
            spec.version = 2;
            a[(int)kind].push_back(spec);
        };
        for (int b = 0; b < 6; ++b)
            append(Kind::eq,
                   c(("b" + juce::String(b) + "_solo").toRawUTF8(), "Band audition", {"Off", "Solo"}));
        for (int b = 0; b < 6; ++b)
            append(Kind::eq, c(("b" + juce::String(b) + "_slope").toRawUTF8(), "HP / LP slope",
                               {"12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct"}));
        append(Kind::compressor, c("auto_makeup", "Auto makeup", {"Off", "On"}));
        append(Kind::compressor, c("auto_release", "Adaptive release", {"Off", "On"}));
        append(Kind::compressor, c("listen", "Detector listen", {"Off", "On"}));
        append(Kind::compressor, f("rms_window", "RMS integration", 1, 200, 4.156, "ms", true));
        append(Kind::gate, c("mode", "Gate mode", {"Expander", "Hard gate"}));
        append(Kind::gate, c("listen", "Detector listen", {"Off", "On"}));
        append(Kind::gate, f("rms_window", "RMS integration", 1, 200, 4.156, "ms", true));
        for (auto kind : {Kind::drive, Kind::amp, Kind::preamp})
        {
            for (int st = 0; st < 4; ++st)
                append(kind, f(("s" + juce::String(st) + "_blend").toRawUTF8(), "Stage blend", 0, 1, 1));
            append(kind, f("clean_hp", "Clean low cut", 20, 2000, 20, "Hz", true));
            append(kind, f("clean_lp", "Clean high cut", 1000, 20000, 20000, "Hz", true));
        }
        append(Kind::ir, f("a_pan", "Mic A stereo balance", -1, 1, 0));
        append(Kind::ir, f("b_pan", "Mic B stereo balance", -1, 1, 0));
        append(Kind::ir, c("a_mute", "Mic A mute", {"Off", "On"}));
        append(Kind::ir, c("b_mute", "Mic B mute", {"Off", "On"}));
        append(Kind::ir, c("a_solo", "Mic A solo", {"Off", "On"}));
        append(Kind::ir, c("b_solo", "Mic B solo", {"Off", "On"}));
        for (auto kind : {Kind::delay, Kind::reverb, Kind::ir})
            append(kind, c("trails", "Bypass trails", {"Off", "On"}));
        auto extend = [&](Kind kind, Spec spec)
        {
            spec.version = 3;
            a[(int)kind].push_back(spec);
        };
        for (auto kind : {Kind::drive, Kind::amp, Kind::preamp})
        {
            for (int stage = 0; stage < 4; ++stage)
                extend(kind, c(("s" + juce::String(stage) + "_enabled").toRawUTF8(), "Stage enabled",
                               {"Off", "On"}, 1));
            extend(kind, f("bassfreq", "Bass frequency", 40, 500, 120, "Hz", true));
            extend(kind, f("treblefreq", "Treble frequency", 1000, 12000, 3500, "Hz", true));
            for (auto prefix : {juce::String("pre_"), juce::String("post_")})
            {
                extend(kind, f((prefix + "bass").toRawUTF8(), "Bass", -18, 18, 0, "dB"));
                extend(kind, f((prefix + "mid").toRawUTF8(), "Mid", -18, 18, 0, "dB"));
                extend(kind, f((prefix + "treble").toRawUTF8(), "Treble", -18, 18, 0, "dB"));
                extend(kind,
                       f((prefix + "midfreq").toRawUTF8(), "Mid frequency", 100, 8000, 800, "Hz", true));
                extend(kind, f((prefix + "midq").toRawUTF8(), "Mid Q", .2f, 8, .7f));
            }
            extend(kind, f("curve_smooth", "Curve interpolation", 0, 1, 0));
        }
        extend(Kind::amp, f("tight_freq", "Tight frequency", 40, 500, 120, "Hz", true));
        extend(Kind::amp, f("tight", "Tight low reduction", -18, 0, 0, "dB"));
        extend(Kind::amp, f("bright_freq", "Bright frequency", 1000, 12000, 3000, "Hz", true));
        extend(Kind::amp, f("bright", "Bright", -12, 12, 0, "dB"));
        extend(Kind::amp, f("presence_freq", "Presence frequency", 1000, 14000, 4000, "Hz", true));
        extend(Kind::amp, f("depth_freq", "Depth frequency", 30, 500, 100, "Hz", true));
        extend(Kind::amp,
               c("tone_stage", "Tone routing",
                 {"Use tone position", "After stage 1", "After stage 2", "After stage 3", "After stage 4"}));
        extend(Kind::amp, c("master_shape", "Master curve",
                            {"Tanh", "Atan", "Soft clip", "Hard clip", "Foldback", "Custom"}));
        extend(Kind::amp, f("master_hard", "Master hardness", .5f, 4, 1));
        extend(Kind::amp, f("master_bias", "Master bias", -.8f, .8f, 0));
        extend(Kind::amp, f("master_asym", "Master asymmetry", -.8f, .8f, 0));
        extend(Kind::amp, f("master_positive", "Positive threshold", .1f, 2, 1));
        extend(Kind::amp, f("master_negative", "Negative threshold", .1f, 2, 1));
        extend(Kind::amp, f("master_blend", "Master blend", 0, 1, 1));
        extend(Kind::cabinet,
               c("hp_slope", "Low cut slope", {"12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct"}));
        extend(Kind::cabinet,
               c("lp_slope", "High cut slope", {"12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct"}));
        extend(Kind::cabinet, f("highq", "High peak Q", .2f, 10, 1));
        for (int band = 0; band < 2; ++band)
        {
            auto prefix = "extra" + juce::String(band) + "_";
            extend(Kind::cabinet, c((prefix + "on").toRawUTF8(), "Enabled", {"Off", "On"}));
            extend(Kind::cabinet, f((prefix + "freq").toRawUTF8(), "Frequency", 40, 14000,
                                    band == 0 ? 800.f : 3000.f, "Hz", true));
            extend(Kind::cabinet,
                   f((prefix + "gain").toRawUTF8(), "Gain", -24, band == 0 ? 18.f : 0.f, 0, "dB"));
            extend(Kind::cabinet, f((prefix + "q").toRawUTF8(), "Q", .2f, 10, 1));
        }
        for (auto kind : {Kind::drive, Kind::amp, Kind::preamp})
        {
            jassert(a[(int)kind].size() == (size_t)characterBase(kind));
            for (auto spec : {f("harm_amount", "Harmonics", 0, 1, 0),
                              f("harm_drive", "Harmonic excitation", 0, 30, 12, "dB"),
                              f("harm_even", "Even body", 0, 1, .6f),
                              f("harm_odd", "Odd bite", 0, 1, .4f),
                              f("harm_grain", "Grain / higher orders", 0, 1, 0),
                              f("harm_hp", "Harmonic low cut", 20, 2000, 80, "Hz", true),
                              f("harm_lp", "Harmonic high cut", 1000, 20000, 10000, "Hz", true),
                              f("focus_freq", "Focus frequency", 100, 6000, 800, "Hz", true),
                              f("focus_gain", "Focus drive", -18, 18, 0, "dB"),
                              f("focus_q", "Focus width / Q", .2f, 5, .7f),
                              f("focus_recover", "Post focus correction", 0, 1, 1),
                              f("edge_smooth", "Edge smoothing", 0, 1, 0),
                              f("edge_time", "Edge response", .01f, 2, .08f, "ms", true),
                              f("touch", "Pick attack", -12, 12, 0, "dB"),
                              f("sag", "Sustain compression", 0, 18, 0, "dB"),
                              f("sag_attack", "Compression build-up", 1, 200, 30, "ms", true),
                              f("sag_release", "Recovery", 20, 1000, 180, "ms", true),
                              f("touch_reference", "Input sensitivity", -48, 0, -18, "dB"),
                              f("headroom", "Clipping headroom", -12, 12, 0, "dB"),
                              f("clip_blend", "Clipped path blend", 0, 1, 1)})
            {
                spec.version = kind == Kind::preamp ? 9 : 4;
                a[(int)kind].push_back(spec);
            }
        }
        auto next = [&](Kind kind, Spec spec)
        {
            spec.version = 5;
            a[(int)kind].push_back(spec);
        };
        for (int b = 0; b < 6; ++b)
            next(Kind::eq, c(("b" + juce::String(b) + "_shelf").toRawUTF8(), "Shelf shape",
                             {"Use Q (legacy)", "Gentle", "Standard", "Resonant"}));
        next(Kind::eq, c("analyzer", "Spectrum", {"Off", "Input", "Output", "Input + output"}, 2));
        next(Kind::eq, f("analyzer_floor", "Spectrum floor", -120, -30, -96, "dBFS"));
        next(Kind::eq, f("analyzer_average", "Spectrum averaging", 0, 2000, 100, "ms"));
        next(Kind::eq, c("graph_range", "EQ graph range", {"+/- 12 dB", "+/- 24 dB", "+/- 48 dB"}, 1));
        for (auto kind : {Kind::compressor, Kind::gate})
        {
            next(kind,
                 c("attack_curve", "Attack curve", {"Exponential gain", "Linear gain", "Exponential dB"}));
            next(kind,
                 c("release_curve", "Release curve", {"Exponential gain", "Linear gain", "Exponential dB"}));
        }
        next(Kind::ir, f("fade_in", "Start fade", 0, 100, 0, "ms"));
        next(Kind::ir, c("mapping", "IR channels",
                         {"Stereo", "Mono sum", "Left to both", "Right to both", "Swap L / R"}));
        next(Kind::ir, c("engine", "Convolution", {"Uniform / zero latency", "Non-uniform / efficient"}));
        next(Kind::delay, c("mode", "Routing", {"Stereo", "Mono", "Ping-pong", "Multi-tap"}));
        next(Kind::delay, c("independent", "Right time", {"Offset from left", "Independent"}));
        next(Kind::delay, f("right_time", "Right time", 1, 3900, 450, "ms", true));
        next(Kind::delay, c("time_mode", "Time changes", {"Pitch glide", "Crossfade"}));
        next(Kind::delay,
             c("sat_shape", "Repeat saturation curve", {"Tanh", "Atan", "Hard clip", "Foldback"}));
        next(Kind::delay, f("duck_threshold", "Duck threshold", -60, 0, -24, "dB"));
        next(Kind::delay, f("duck_attack", "Duck attack", .1f, 200, 5, "ms", true));
        next(Kind::delay, f("duck_release", "Duck release", 5, 2000, 250, "ms", true));
        next(Kind::delay, c("duck_mode", "Ducking detector", {"Legacy instantaneous", "Envelope"}));
        next(Kind::delay, i("taps", "Active taps", 1, 4, 4));
        for (int tap = 0; tap < 4; ++tap)
        {
            auto prefix = "tap" + juce::String(tap) + "_";
            next(Kind::delay,
                 f((prefix + "time").toRawUTF8(), "Tap time", 1, 3900, (tap + 1) * 125.f, "ms", true));
            next(Kind::delay, f((prefix + "level").toRawUTF8(), "Tap level", -60, 0, 0, "dB"));
            next(Kind::delay, f((prefix + "pan").toRawUTF8(), "Tap pan", -1, 1, tap % 2 ? .7f : -.7f));
        }
        next(Kind::chorus, c("sync", "Tempo sync", {"Off", "On"}));
        next(Kind::chorus, c("division", "LFO cycle",
                             {"1/4 beat", "1/2 beat", "1 beat", "2 beats", "4 beats", "8 beats"}, 4));
        next(Kind::chorus, f("rate_spread", "Voice rate spread", 0, 1, 0));
        next(Kind::chorus, f("depth_spread", "Voice depth spread", 0, 1, 0));
        for (int voice = 0; voice < 4; ++voice)
        {
            auto prefix = "v" + juce::String(voice) + "_";
            next(Kind::chorus, f((prefix + "phase").toRawUTF8(), "Voice phase", 0, 360, 0, "deg"));
            next(Kind::chorus, f((prefix + "delay").toRawUTF8(), "Voice delay offset", -20, 20, 0, "ms"));
            next(Kind::chorus, f((prefix + "level").toRawUTF8(), "Voice level", -60, 0, 0, "dB"));
            next(Kind::chorus, f((prefix + "pan").toRawUTF8(), "Voice balance", -1, 1, 0));
        }
        next(Kind::reverb, c("algorithm", "Algorithm", {"Legacy", "Chamber network", "Diffuse plate"}));
        next(Kind::reverb, f("decay", "Decay / nominal RT60", .1f, 20, 2.5f, "s", true));
        next(Kind::reverb, f("diffusion", "Diffusion", 0, 1, .7f));
        next(Kind::reverb, f("density", "Reflection density", 0, 1, .8f));
        next(Kind::reverb, f("build_up", "Build-up", 0, 150, 30, "ms"));
        next(Kind::reverb, f("early_level", "Early reflection level", -60, 6, 0, "dB"));
        next(Kind::reverb, c("early_pattern", "Early reflection pattern", {"Compact", "Wide", "Slap"}));
        next(Kind::reverb, f("early_spread", "Early reflection spread", 0, 1, .7f));
        next(Kind::reverb, f("late_blend", "Early to late blend", 0, 1, .8f));
        next(Kind::reverb, f("input_hp", "Input low cut", 20, 2000, 20, "Hz", true));
        next(Kind::reverb, f("input_lp", "Input high cut", 500, 20000, 20000, "Hz", true));
        next(Kind::reverb, f("low_decay", "Low decay ratio", .25f, 2, 1));
        next(Kind::reverb, f("high_decay", "High decay ratio", .1f, 2, .7f));
        next(Kind::reverb, f("low_cross", "Low crossover", 80, 1500, 300, "Hz", true));
        next(Kind::reverb, f("high_cross", "High crossover", 1600, 12000, 4000, "Hz", true));
        next(Kind::reverb, f("duck_threshold", "Duck threshold", -60, 0, -24, "dB"));
        next(Kind::reverb, f("duck_attack", "Duck attack", .1f, 200, 5, "ms", true));
        next(Kind::reverb, f("duck_release", "Duck release", 5, 2000, 250, "ms", true));
        next(Kind::reverb, c("duck_mode", "Ducking detector", {"Legacy instantaneous", "Envelope"}));
        auto cab = [&](Spec spec)
        {
            spec.version = 6;
            a[(int)Kind::cabinet].push_back(spec);
        };
        jassert(a[(int)Kind::cabinet].size() == cabinet::speakers);
        cab(c("speakers", "Speakers", {"1 x 12", "2 x 12"}));
        cab(c("mic_enabled", "Microphone pickup", {"Off", "On"}));
        cab(c("mic_count", "Microphones", {"1 mic", "2 mics"}));
        for (int mic = 0; mic < 2; ++mic)
        {
            auto prefix = "mic" + juce::String(mic) + "_";
            auto addMic = [&](Spec spec)
            {
                spec.key = prefix + spec.key;
                spec.name = juce::String(mic == 0 ? "Mic A / " : "Mic B / ") + spec.name;
                cab(spec);
            };
            addMic(c("type", "Microphone type", cabinetMicNames(), mic == 0 ? 0 : 2));
            addMic(f("angle", "Off-axis angle", 0, 90, mic == 0 ? 0 : 20, "deg"));
            addMic(f("distance", "Distance", 1, 200, mic == 0 ? 5 : 20, "cm", true));
            addMic(f("position", "Cone position", 0, 1, mic == 0 ? .25f : .65f));
            addMic(f("level", "Mic level", -60, 12, 0, "dB"));
            addMic(f("pan", "Stereo balance", -1, 1, 0));
            addMic(c("polarity", "Polarity", {"Normal", "Invert"}));
        }
        jassert(a[(int)Kind::cabinet].size() == cabinet::geometryBase);
        for (int mic = 0; mic < 2; ++mic)
        {
            auto prefix = "mic" + juce::String(mic) + "_";
            for (auto spec :
                 {f((prefix + "azimuth").toRawUTF8(),
                    mic == 0 ? "Mic A / Cone azimuth" : "Mic B / Cone azimuth", -180, 180, 0, "deg"),
                  c((prefix + "speaker").toRawUTF8(),
                    mic == 0 ? "Mic A / Target speaker" : "Mic B / Target speaker",
                    {"Speaker 1", "Speaker 2"})})
            {
                spec.version = 7;
                a[(int)Kind::cabinet].push_back(spec);
            }
        }
        jassert(a[(int)Kind::cabinet].size() == cabinet::response);
        auto response = c("mic_response", "Mic response", {"Legacy", "Reference"}, 1);
        response.version = 8;
        a[(int)Kind::cabinet].push_back(response);
        for (int mic = 0; mic < 2; ++mic)
            for (auto suffix : {"proximity", "offaxis"})
            {
                auto key = "mic" + juce::String(mic) + "_" + suffix;
                auto label = juce::String(mic == 0 ? "Mic A / " : "Mic B / ") +
                             (juce::String(suffix) == "proximity" ? "Proximity amount" : "Off-axis colour");
                auto spec = f(key.toRawUTF8(), label.toRawUTF8(), 0, 2, 1, "x");
                spec.version = 8;
                a[(int)Kind::cabinet].push_back(spec);
            }
        jassert(a[(int)Kind::cabinet].size() == cabinet::edgeLoss);
        for (auto spec : {f("edge_loss", "Cone edge treble loss", 0, 16, 5, "dB"),
                          f("edge_roll", "Cone edge roll-off", 0, 2, .35f)})
        {
            spec.version = 11;
            a[(int)Kind::cabinet].push_back(spec);
        }
        jassert(a[(int)Kind::amp].size() == ampGain::profileIndex);
        juce::StringArray ampNames;
        for (const auto &profile : ampGain::profiles)
            ampNames.add(profile.name);
        for (auto spec : {c("amp_link", "Amp Gain profile", ampNames), f("amp_gain", "Amp Gain", 0, 10, 5)})
        {
            spec.version = 11;
            a[(int)Kind::amp].push_back(spec);
        }
        jassert(a[(int)Kind::drive].size() == pedalDrive::profileIndex);
        juce::StringArray profiles;
        for (const auto &profile : pedalDrive::profiles)
            profiles.add(profile.name);
        auto link = c("drive_link", "Pedal Drive profile", profiles);
        auto knob = f("pedal_drive", "Pedal Drive", 0, 10, 5);
        link.version = knob.version = 10;
        a[(int)Kind::drive].push_back(link);
        a[(int)Kind::drive].push_back(knob);
        jassert(a[(int)Kind::delay].size() == delay::path);
        for (auto spec : {c("echo_path", "Echo colour path", {"Legacy", "Independent"}, 1),
                          f("first_hp", "First echo low cut", 20, 2000, 100, "Hz", true),
                          f("first_lp", "First echo high cut", 500, 20000, 6000, "Hz", true),
                          f("first_drive", "First echo saturation", 0, 18, 0, "dB"),
                          c("first_shape", "First echo curve", {"Tanh", "Atan", "Hard clip", "Foldback"}),
                          f("wow_depth", "Wow depth", 0, 6, 0, "ms"),
                          f("wow_rate", "Wow rate", .1f, 2, .55f, "Hz", true),
                          f("flutter_depth", "Flutter depth", 0, .8f, 0, "ms"),
                          f("flutter_rate", "Flutter rate", 3, 15, 6.7f, "Hz", true)})
        {
            spec.version = 12;
            a[(int)Kind::delay].push_back(spec);
        }
        jassert(a[(int)Kind::delay].size() == delay::levelMode);
        for (auto spec : {c("level_mode", "Delay levels", {"Linked Mix", "Separate Dry/Wet"}, 1),
                          f("dry", "Dry", 0, 1, 0)})
        {
            spec.version = 13;
            a[(int)Kind::delay].push_back(spec);
        }
        jassert(a[(int)Kind::delay].size() == delay::linkedLevel);
        auto linkedLevel = f("linked_level", "Linked level", 0, 2, 1, "x");
        linkedLevel.version = 14;
        a[(int)Kind::delay].push_back(linkedLevel);
        auto addDelayControl = [&](Spec spec)
        {
            spec.version = 15;
            a[(int)Kind::delay].push_back(std::move(spec));
        };
        jassert(a[(int)Kind::delay].size() == delay::feedbackLimit);
        addDelayControl(f("feedback_limit", "Feedback limit", 0, 99.95f, 99.95f, "%"));
        addDelayControl(c("triplet_division", "Triplet division", triplets));
        for (int tap = 0; tap < 4; ++tap)
        {
            auto key = "tap" + juce::String(tap) + "_division";
            auto label = "Tap " + juce::String(tap + 1) + " division";
            addDelayControl(c(key.toRawUTF8(), label.toRawUTF8(), tapNotes));
        }
        jassert(a[(int)Kind::chorus].size() == modulation::mode);
        for (auto spec : {c("mod_mode", "Effect", {"Chorus", "Phaser", "Flanger"}),
                          f("phaser_centre", "Centre frequency", 100, 4000, 850, "Hz", true),
                          f("phaser_sweep", "Phase sweep", 0, 3, 1.5f, "oct"),
                          f("flanger_delay", "Comb delay", .2f, 8, 2, "ms", true),
                          f("flanger_sweep", "Flange sweep", 0, 95, 65, "%")})
        {
            spec.version = 16;
            a[(int)Kind::chorus].push_back(spec);
        }
        auto &rv = a[(int)Kind::reverb];
        jassert(rv.size() == space::type);
        // Zero routes all pre-0.17 sessions through the original three-position Algorithm.
        for (auto spec : {c("reverb_type", "Type", {"Classic", "Room", "Chamber", "Hall", "Ambient", "Plate", "Spring"}),
                          f("mod_rate", "Mod rate", .03f, 4.f, .37f, "Hz", true),
                          f("mod_depth", "Mod depth", 0, 1, .25f),
                          f("tank_diffusion", "Tank diffusion", 0, 1, .65f),
                          f("dwell", "Dwell", 0, 1, .45f),
                          f("dispersion", "Dispersion", 0, 1, .65f),
                          f("drip", "Drip", 0, 1, .5f),
                          i("springs", "Springs", 1, 3, 3),
                          f("rise_shape", "Rise shape", 0, 1, .5f),
                          f("wet_trim", "Wet trim", -24, 12, 0, "dB"),
                          c("level_mode", "Reverb levels", {"Linked Mix", "Separate Dry/Wet"}),
                          f("dry", "Dry", 0, 1, .78f), f("linked_level", "Linked level", 0, 2, 1, "x")})
        {
            spec.version = 17;
            rv.push_back(spec);
        }
        jassert(rv.size() == space::linkedLevel + 1);
        juce::StringArray beats;
        for (const auto &note : delay::notes)
            beats.add(note.name);
        auto &fx = a[(int)Kind::reverbPlus];
        fx = {
            c("mode", "Effect", {"Cloud", "Shimmer", "Reverse"}),
            f("cloud_decay", "Cloud decay", .2f, 20, 5.4f, "s", true),
            f("predelay", "Pre-delay", 0, 250, 18, "ms"),
            f("diffusion", "Input diffusion", 0, 1, .78f),
            f("tank", "Tank diffusion", 0, 1, .81f),
            f("low_end", "Low end", -15, 6, -2, "dB"),
            f("tone", "Tone", 0, 1, .63f),
            f("mod", "Mod depth", 0, 1, .36f),
            f("rate", "Rate", .03f, 4, .28f, "Hz", true),
            f("phase", "Stereo phase", 0, 360, 95, "deg"),
            f("shimmer_decay", "Shimmer decay", .2f, 20, 4.8f, "s", true),
            i("pitch1", "Pitch 1", -12, 24, 12), i("pitch2", "Pitch 2", -12, 24, 7),
            f("amount", "Amount", 0, 1, .54f),
            c("voice1", "Voice 1", {"Off", "On"}, 1), c("voice2", "Voice 2", {"Off", "On"}),
            f("cents1", "Detune 1", -50, 50, 0, "ct"), f("cents2", "Detune 2", -50, 50, 0, "ct"),
            f("balance", "Balance", 0, 1, .4f),
            c("routing", "Pitch routing", {"Input", "Regen", "Input + Regen"}, 2),
            f("feedback", "Pitch feedback", 0, 1, .32f),
            f("pitch_hp", "Pitch low cut", 20, 1500, 150, "Hz", true),
            f("pitch_lp", "Pitch high cut", 500, 16000, 6500, "Hz", true),
            f("time", "Reverse time", 50, 2000, 500, "ms", true),
            c("sync", "Tempo sync", {"Free", "Sync"}), c("division", "Division", beats, 3),
            f("shape", "Envelope shape", 0, 1, .48f),
            f("forward", "Forward blend", 0, 1, .1f),
            f("attack", "Attack", 0, 100, 65, "%"), f("release", "Release", 0, 100, 6, "%"),
            f("crossfade", "Crossfade", 1, 100, 15, "ms"),
            f("reverse_decay", "Reverse decay", .1f, 8, 1.25f, "s", true),
            f("width", "Width", 0, 1, 1), f("hp", "Wet low cut", 20, 1800, 120, "Hz", true),
            f("lp", "Wet high cut", 500, 20000, 10500, "Hz", true),
            f("wet_trim", "Wet trim", -24, 12, 0, "dB"), f("duck", "Ducking", 0, 1, 0),
            f("threshold", "Duck threshold", -60, 0, -24, "dB"),
            f("duck_attack", "Duck attack", .1f, 200, 5, "ms", true),
            f("duck_release", "Duck release", 5, 2000, 260, "ms", true),
            c("trails", "Bypass trails", {"Off", "On"}, 1),
            c("level_mode", "Levels", {"Linked Mix", "Separate Dry/Wet"}),
            f("dry", "Dry", 0, 1, .72f), f("linked_level", "Linked level", 0, 2, 1, "x")};
        for (auto &spec : fx)
            spec.version = 18;
        jassert(fx.size() == plus::parameterCount);
        auto &compressor = a[(int)Kind::compressor];
        jassert(compressor.size() == comp::topology);
        for (auto spec : {
                 c("topology", "Detection", {"Feed-forward", "Feedback"}),
                 c("recovery", "Recovery", {"Single", "Dual"}),
                 f("slow_time", "Slow release", 100, 5000, 900, "ms", true),
                 f("memory", "Slow blend", 0, 1, .55f),
                 f("preserve", "Pick preserve", 0, 1, 0),
                 f("sustain", "Sustain", 0, 12, 0, "dB"),
                 f("contour", "Curve bend", -1, 1, 0),
                 f("colour", "Saturation", 0, 1, 0),
                 f("headroom", "Headroom", -24, 18, 0, "dB"),
                 f("harmonics", "Harmonic bias", -1, 1, 0),
                 f("tone", "Tone", -9, 9, 0, "dB"),
                 c("compensation", "Makeup mode", {"Legacy", "Tracked"}, 1),
                 f("auto_depth", "Auto depth", 0, 1, .65f)})
        {
            spec.version = 19;
            compressor.push_back(spec);
        }
        jassert(compressor.size() == comp::count);
        jassert(eq.size() == graphic::mode);
        auto mode = c("layout", "EQ layout", {"Legacy 6-band", "Five-band"}, 1);
        mode.version = 20;
        eq.push_back(mode);
        for (const auto &band : graphic::bands)
        {
            auto gain = f(band.key, band.label, -12, 12, 0, "dB");
            gain.version = 20;
            eq.push_back(gain);
        }
        auto &g = a[(int)Kind::gate];
        jassert(g.size() == gate::response);
        for (auto spec : {
                 c("response", "Response", {"Legacy", "Guitar"}, 1),
                 f("pick", "Pick sensitivity", 0, 1, .4f),
                 f("preserve", "Sustain preserve", 0, 1, .45f),
                 f("adaptive", "Adaptive release", 0, 1, .55f),
                 f("focus_freq", "Focus frequency", 100, 6000, 1250, "Hz", true),
                 f("emphasis", "Emphasis", -12, 12, 0, "dB"),
                 c("tracking", "Noise tracking", {"Off", "On"})})
        {
            spec.version = 21;
            g.push_back(spec);
        }
        jassert(g.size() == gate::count);
        return a;
    }();
    return all[(int)k];
}
float restoredDefault(Kind kind, const Spec &spec)
{
    if (kind == Kind::gate && spec.key == "response")
        return 0;
    if (kind == Kind::eq && spec.key == "layout")
        return 0; // Sessions through 0.19 used the parametric EQ.
    if (kind == Kind::compressor && spec.key == "compensation")
        return 0; // saved automatic gain used the original threshold formula
    if (kind == Kind::delay && (spec.key == "echo_path" || spec.key == "level_mode"))
        return 0.f;
    // Fresh cabinets use Reference; a missing field means a pre-0.8 saved tone.
    return kind == Kind::cabinet && spec.key == "mic_response" ? 0.f : spec.def;
}
const juce::StringArray &cabinetMicNames()
{
    // Keep all four choice indices: automation and saved projects use the same voices.
    static const juce::StringArray names{"Shure SM57", "Sennheiser MD 421-II", "Royer R-121",
                                         "AKG C414 XLII"};
    return names;
}
juce::String cabinetMicCharacter(int type)
{
    const char *voices[] = {"Dynamic / focused presence and bite", "Dynamic / full body and rounded presence",
                            "Ribbon / warm lows and smooth highs",
                            "Condenser / open highs and gentle presence"};
    return voices[std::clamp(type, 0, 3)];
}
const juce::StringArray &preampPresets()
{
    static const juce::StringArray names{"Neve 1073 / Transformer Body", "API 512c / Forward Punch",
                                         "Universal Audio SOLO/610 / Tube Bloom",
                                         "Grace Design m101 / Clean Headroom"};
    return names;
}
const juce::StringArray &ampPresets()
{
    static const juce::StringArray names{
        "Fender '65 Deluxe Reverb / Glass Clean", "Fender '57 Custom Deluxe / Tweed Breakup",
        "Marshall JCM800 2203 / British Crunch",  "VOX AC30 Top Boost / Chime",
        "Soldano SLO-100 / Overdrive Lead",       "MESA Dual Rectifier / Modern High Gain"};
    return names;
}
const juce::StringArray &cabinetPresets()
{
    static const juce::StringArray names{"Fender '65 Deluxe Reverb 1x12 / Jensen C12K",
                                         "Fender '57 Custom Deluxe 1x12 / Eminence Alnico",
                                         "Orange PPC112 1x12 / Vintage 30",
                                         "VOX V212C 2x12 / G12M Greenback",
                                         "Marshall 1936 2x12 / G12T-75",
                                         "MESA Rectifier Horizontal 2x12 / Vintage 30"};
    return names;
}
juce::String id(int s, Kind k, const juce::String &key)
{
    return "slot" + juce::String(s + 1) + "_" + juce::String((int)k) + "_" + key;
}
juce::String commonId(int s, const juce::String &key)
{
    return "slot" + juce::String(s + 1) + "_" + key;
}
juce::String noteName(int midi)
{
    static const char *names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return juce::String(names[(midi % 12 + 12) % 12]) + juce::String(midi / 12 - 1);
}
const std::vector<Spec> &globalExtras()
{
    static const auto parameters = []
    {
        std::vector<Spec> result = {
            c("tuner_mode", "Tuner mode", {"Chromatic", "Guitar"}),
            c("tuning", "Guitar tuning",
              {"Standard", "Drop D", "Eb standard", "Drop C", "DADGAD", "Open G", "Custom"}),
            i("strings", "Strings", 4, 8, 6)};
        juce::StringArray notes;
        for (int n = 0; n < 128; ++n)
            notes.add(noteName(n));
        const int standard[] = {64, 59, 55, 50, 45, 40, 35, 30};
        for (int s = 0; s < 8; ++s)
            result.push_back(c(("tuner_s" + juce::String(s + 1)).toRawUTF8(),
                               ("String " + juce::String(s + 1) + " target").toRawUTF8(), notes,
                               standard[s]));
        for (auto spec :
             {f("tuner_min", "Lowest frequency", 25, 200, 35, "Hz", true),
              f("tuner_max", "Highest frequency", 200, 2000, 1400, "Hz", true),
              f("tuner_sensitivity", "Detection floor", -90, -20, -70, "dBFS"),
              f("tuner_response", "Display response", 10, 1000, 100, "ms", true),
              c("tuner_hz", "Frequency display", {"Off", "Hz"}, 1),
              c("channel_mode", "Input routing",
                {"Stereo", "Left mono", "Right mono", "Summed mono", "Swap L / R"}),
              f("io_reference", "0 VU reference", -36, -6, -18, "dBFS"),
              c("io_polarity", "Input polarity", {"Normal", "Invert left", "Invert right", "Invert both"}),
              c("dc_block", "Input DC filter", {"Off", "On"}),
              f("dc_frequency", "DC filter cutoff", 5, 40, 10, "Hz", true),
              f("io_balance", "Output balance", -1, 1, 0),
              c("mono_check", "Output mono check", {"Off", "On"}),
              f("peak_hold", "Peak hold", 0, 10000, 1000, "ms"),
              f("clip_hold", "Clip hold", 100, 10000, 2000, "ms")})
            result.push_back(spec);
        for (auto &spec : result)
            spec.version = 5;
        return result;
    }();
    return parameters;
}
juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&](juce::String pid, juce::String label, const Spec &s)
    {
        juce::NormalisableRange<float> r(s.lo, s.hi, s.step);
        if (s.logarithmic)
            r.setSkewForCentre(std::sqrt(s.lo * s.hi));
        if (!s.choices.isEmpty())
            l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(pid, s.version), label,
                                                               s.choices, (int)s.def));
        else
            l.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID(pid, s.version), label, r, s.def,
                juce::AudioParameterFloatAttributes().withLabel(s.unit).withStringFromValueFunction(
                    [](float value, int)
                    {
                        if (std::abs(value) < 0.0005f)
                            value = 0;
                        return juce::String(value, 2);
                    })));
    };
    for (auto s : {f("input", "Input", -36, 24, 0, "dB"), f("output", "Output", -60, 12, -6, "dB"),
                   f("bpm", "Internal BPM", 30, 300, 120), f("reference", "Tuner A4", 400, 480, 440, "Hz"),
                   c("mute", "Tuner mute", {"Off", "On"})})
        add(s.key, s.name, s);
    for (int s = 0; s < slots; ++s)
    {
        juce::String prefix = "S" + juce::String(s + 1) + " ";
        for (auto p : {c("enabled", "Enabled", {"Off", "On"}, 1), f("input", "Input", -24, 24, 0, "dB"),
                       f("output", "Output", -36, 24, 0, "dB"), f("mix", "Mix", 0, 1, 1),
                       c("polarity", "Polarity", {"Normal", "Invert"})})
            add(commonId(s, p.key), prefix + p.name, p);
        for (int k = 1; k < (int)Kind::reverbPlus; ++k)
            for (auto &p : specs((Kind)k))
                if (p.version < 19)
                    add(id(s, (Kind)k, p.key), prefix + name((Kind)k) + " " + p.name, p);
    }
    l.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("quality", 3), "Oversampling", juce::StringArray{"1x", "2x", "4x", "8x"}, 1,
        juce::AudioParameterChoiceAttributes().withAutomatable(false)));
    l.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("smoothing", 3), "Parameter smoothing", juce::NormalisableRange<float>(0, 100, 1),
        20, juce::AudioParameterFloatAttributes().withLabel("ms").withAutomatable(false)));
    for (const auto &s : globalExtras())
        add(s.key, s.name, s);
    // Keep all previous host parameter indices as well as their IDs and version hints.
    for (int slot = 0; slot < slots; ++slot)
        for (const auto &sp : specs(Kind::reverbPlus))
            add(id(slot, Kind::reverbPlus, sp.key), "S" + juce::String(slot + 1) + " Reverb+ " + sp.name, sp);
    for (int slot = 0; slot < slots; ++slot)
        for (const auto &sp : specs(Kind::compressor))
            if (sp.version == 19)
                add(id(slot, Kind::compressor, sp.key), "S" + juce::String(slot + 1) + " Compressor " + sp.name, sp);
    for (int slot = 0; slot < slots; ++slot)
        for (const auto &sp : specs(Kind::eq))
            if (sp.version == 20)
                add(id(slot, Kind::eq, sp.key), "S" + juce::String(slot + 1) + " EQ " + sp.name, sp);
    for (int slot = 0; slot < slots; ++slot)
        for (const auto &sp : specs(Kind::gate))
            if (sp.version == 21)
                add(id(slot, Kind::gate, sp.key), "S" + juce::String(slot + 1) + " Gate " + sp.name, sp);
    return l;
}
} // namespace ugc
