#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
namespace ugc
{
constexpr int slots = 16;
constexpr int chunkSize = 256;
constexpr int maxParams = 128;
namespace gate
{
enum Parameter
{
    threshold, ratio, knee, attack, release, hold, range, rms, hp, lp, source, link, makeup,
    hysteresis, mode, listen, rmsWindow, attackCurve, releaseCurve,
    response, sensitivity, sustain, adaptive, focusHz, emphasis, tracking, count
};
enum Phase { idle, closed, closing, holding, opened };
inline constexpr const char *presets[]{"Transparent Clean", "Vintage Single Coil", "Blues Sustain",
                                       "Classic Rock", "High Gain", "Tight Metal", "Extreme Staccato"};
struct Reading
{
    float level = -120, openDb = -55, closeDb = -59;
    Phase phase = idle;
};
}
namespace graphic
{
// The six-band EQ keeps its original indices, ranges and automation IDs.
constexpr int mode = 54, firstGain = mode + 1;
struct Band
{
    const char *key, *label, *frequency;
    int shape;
    double hz, q;
};
inline constexpr Band bands[] = {
    {"bass", "Bass", "100 Hz", 1, 100, .707},
    {"low_mid", "Low Mid", "250 Hz", 0, 250, 1.0},
    {"mid", "Mid", "800 Hz", 0, 800, 1.0},
    {"high_mid", "High Mid", "2.5 kHz", 0, 2500, 1.0},
    {"treble", "Treble", "6.4 kHz", 2, 6400, .707}};
constexpr int count = (int)std::size(bands);
struct Preset { const char *name; float gain[count]; };
inline constexpr Preset presets[] = {
    {"Flat", {}}, {"Clarity", {-1, -2, 0, 1.5f, .5f}},
    {"Warmth", {1, 1.5f, 0, -.5f, -2}}, {"Mid Lift", {-1, 0, 2, 1, -.5f}}};
}
namespace space
{
enum Type { classic, room, chamber, hall, ambient, plate, spring };
enum Parameter
{
    size, damping, preDelay, width, hp, lp, duck, freeze, trails, algorithm, decay, diffusion, density,
    buildUp, earlyLevel, pattern, spread, blend, inputHP, inputLP, lowRatio, highRatio, lowCross, highCross,
    duckThreshold, duckAttack, duckRelease, duckMode,
    type, rate, depth, tank, dwell, dispersion, drip, springs, shape, trim, levelMode, dry, linkedLevel
};
inline constexpr const char *presetNames[] = {
    "Room / Sound City Studios", "Chamber / Capitol Chambers", "Hall / Lexicon 480L",
    "Ambient / Eventide Blackhole", "Plate / EMT 140", "Spring / Fender '63 Reverb"};
}
namespace modulation
{
enum Mode { chorus, phaser, flanger };
enum Parameter
{
    rate = 0, stereoPhase = 4, feedback = 6, waveform, lowCut, highCut, width, sync, division,
    mode = 31, phaserCentre, phaserSweep, flangerDelay, flangerSweep
};
}
namespace delay
{
enum Colour { path = 35, firstHP, firstLP, firstDrive, firstShape, wowDepth, wowRate, flutterDepth, flutterRate };
constexpr int levelMode = flutterRate + 1, dry = levelMode + 1, linkedLevel = dry + 1;
constexpr int feedbackLimit = linkedLevel + 1, tripletDivision = feedbackLimit + 1, tapDivisionBase = tripletDivision + 1;
struct Note
{
    const char *name;
    float beats;
};
inline constexpr Note notes[]{
    {"1/16", .25f}, {"1/8", .5f}, {"1/8 dotted", .75f}, {"1/4", 1}, {"1/4 dotted", 1.5f}, {"1/2", 2},
    {"1/16 T", 1.f / 6}, {"1/8 T", 1.f / 3}, {"1/4 T", 2.f / 3}, {"1/2 T", 4.f / 3}
};
// Keep the six legacy Division choices and their host-normalised automation positions.
constexpr int straightAndDotted = 6;
inline int mainNote(int division, int triplet)
{
    return triplet == 0 ? division : straightAndDotted + triplet - 1;
}
inline float feedbackGain(float requested, bool freeze, float limitPercent)
{
    return std::min(freeze ? .9995f : requested, limitPercent * .01f);
}
struct Levels
{
    float dry, wet;
};
inline Levels linkedLevels(float mix, float total)
{
    // A fully panned return must still fit back into either 0–100% split knob.
    if (total > 1.f)
        total = std::min(total, 1.f / std::max(mix, 1.f - mix));
    return {(1.f - mix) * total, mix * total};
}
inline constexpr const char *characterNames[]{"Clean Digital", "Analog Echo", "Tape Echo"};
}
namespace character
{
enum Index
{
    amount,
    drive,
    even,
    odd,
    grain,
    hp,
    lp,
    focusFreq,
    focusGain,
    focusQ,
    recover,
    edge,
    edgeTime,
    touch,
    sag,
    attack,
    release,
    reference,
    headroom,
    clipBlend,
    count
};
} // namespace character
namespace cabinet
{
constexpr int speakers = 24, micEnabled = 25, micCount = 26, micBase = 27, micStride = 7;
constexpr int geometryBase = 41, geometryStride = 2; // azimuth, target speaker
constexpr int response = 45, voicingBase = 46, voicingStride = 2, edgeLoss = 50, edgeRoll = 51, parameterCount = 52;
enum Mic
{
    type,
    angle,
    distance,
    position,
    level,
    pan,
    polarity
};
} // namespace cabinet
namespace comp
{
enum Parameter
{
    threshold, ratio, knee, attack, release, hold, range, rms, hp, lp, source, link, makeup,
    autoMakeup, adaptive, listen, integration, attackCurve, releaseCurve,
    topology, recovery, slowTime, memory, preserve, sustain, contour, colour, headroom, harmonics,
    tone, compensation, autoDepth, count
};
inline constexpr const char *presets[] = {
    "MXR Dyna Comp / Country Snap", "Ross Compressor / Warm Squeeze",
    "BOSS CS-3 / Bright Sustain", "Keeley Compressor Plus / Clean Blend",
    "Wampler Ego / Open Pick", "Cali76 FET / Studio Punch",
    "UA 1176 / Fast Clamp", "Teletronix LA-2A / Smooth Level"};
// Positive dB of target reduction. The same law drives the panel curve.
float reduction(float detectorDb, const float *p);
float staticReduction(float inputDb, const float *p);
}
namespace plus
{
enum Mode { cloud, shimmer, reverse };
enum Param
{
    mode, cloudDecay, preDelay, diffusion, tank, lowEnd, tone, mod, rate, phase,
    shimmerDecay, pitch1, pitch2, amount, voice1, voice2, cents1, cents2, balance, routing,
    feedback, pitchHP, pitchLP, time, sync, division, shape, forward, attack, release,
    crossfade, reverseDecay, width, hp, lp, trim, duck, threshold, duckAttack, duckRelease,
    trails, levelMode, dry, linkedLevel, parameterCount
};
inline constexpr const char *presets[] = {
    "Cloud / Soft Horizon", "Cloud / Broken Glass", "Shimmer / Octave Halo",
    "Shimmer / Fifths Below", "Reverse / Quarter Swell", "Reverse / Triplet Wash"};
inline double windowMs(bool synced, float ms, int note, double bpm)
{
    if (!synced) return ms;
    return std::min(2000., 60000. * delay::notes[note].beats / std::clamp(bpm, 30., 300.));
}
}
enum class Kind
{
    empty,
    eq,
    compressor,
    drive,
    amp,
    cabinet,
    preamp,
    ir,
    delay,
    chorus,
    reverb,
    gate,
    reverbPlus,
    nam,
    count
};
inline bool usesAsset(Kind k) { return k == Kind::ir || k == Kind::nam; }
inline bool hasSplitLevels(Kind k) { return k == Kind::delay || k == Kind::reverb || k == Kind::reverbPlus; }
inline int levelIndex(Kind k)
{
    return k == Kind::delay ? delay::levelMode : k == Kind::reverbPlus ? int(plus::levelMode) : int(space::levelMode);
}
inline delay::Levels mixLevels(Kind k, const float *p, float mix)
{
    if (!hasSplitLevels(k))
        return {1.f - mix, mix};
    const int i = levelIndex(k);
    return p[i] > .5f ? delay::Levels{p[i + 1], mix} : delay::linkedLevels(mix, p[i + 2]);
}
struct Spec
{
    juce::String key, name, unit;
    float lo, hi, def, step = 0;
    bool logarithmic = false;
    juce::StringArray choices;
    int version = 1;
};
inline int characterBase(Kind kind)
{
    return kind == Kind::amp ? 100 : 82;
}
inline bool hasCharacter(Kind kind)
{
    return kind == Kind::amp || kind == Kind::drive || kind == Kind::preamp;
}
const std::vector<Spec> &specs(Kind);
float restoredDefault(Kind, const Spec &);
const juce::StringArray &ampPresets();
const juce::StringArray &preampPresets();
const juce::StringArray &cabinetPresets();
const juce::StringArray &cabinetMicNames();
juce::String cabinetMicCharacter(int type);
inline bool structuralParameter(Kind kind, size_t index)
{
    return ((kind == Kind::eq && (index < 50 || index == graphic::mode)) || kind == Kind::drive || kind == Kind::amp ||
            kind == Kind::preamp ||
            (kind == Kind::cabinet && (index < cabinet::geometryBase || index == cabinet::response)) ||
            (kind == Kind::reverbPlus && index == plus::mode) ||
            (kind == Kind::chorus && index == modulation::mode) || (kind == Kind::reverb &&
             (index == space::algorithm || index == space::type || index == space::springs))) &&
           specs(kind)[index].step > 0;
}
const std::vector<Spec> &globalExtras();
namespace global
{
enum Index
{
    tunerMode,
    tuning,
    strings,
    firstNote,
    minimum = 11,
    maximum,
    sensitivity,
    response,
    showHz,
    channels,
    reference,
    polarity,
    dc,
    dcFrequency,
    balance,
    mono,
    peakHold,
    clipHold,
    count
};
}
juce::String noteName(int midi);
juce::String name(Kind);
juce::String id(int slot, Kind, const juce::String &key);
juce::String commonId(int slot, const juce::String &key);
juce::AudioProcessorValueTreeState::ParameterLayout layout();
} // namespace ugc
