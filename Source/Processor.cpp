#include "Processor.h"
#include "PedalDrive.h"
#include "Editor.h"
#include "DrivePresets.h"
#include "OjdPresets.h"
using namespace ugc;
UGCProcessor::UGCProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      Thread("UGC assets and tuner"), state(*this, nullptr, "UGC_STATE", layout())
{
    for (auto &bin : spectrum)
        bin = -96;
    uint64_t ord = 0;
    for (int s = 0; s < slots; ++s)
    {
        ord |= (uint64_t)s << (4 * s);
        types[s] = 0;
        visible[s] = false;
        for (int k = 1; k < (int)Kind::count; ++k)
            for (auto &p : specs((Kind)k))
                runtimes[s].params[k].push_back(state.getRawParameterValue(id(s, (Kind)k, p.key)));
        int z = 0;
        for (auto key : {"input", "output", "mix", "enabled", "polarity"})
            runtimes[s].common[z++] = state.getRawParameterValue(commonId(s, key));
    }
    permutation = ord;
    inputParam = state.getRawParameterValue("input");
    outputParam = state.getRawParameterValue("output");
    bpmParam = state.getRawParameterValue("bpm");
    muteParam = state.getRawParameterValue("mute");
    qualityParam = state.getRawParameterValue("quality");
    smoothingParam = state.getRawParameterValue("smoothing");
    for (size_t z = 0; z < globalExtras().size(); ++z)
        extra[z] = state.getRawParameterValue(globalExtras()[z].key);
    for (auto k : {Kind::gate, Kind::compressor, Kind::drive, Kind::amp, Kind::cabinet, Kind::chorus,
                   Kind::delay, Kind::reverb})
    {
        int s = add(k);
        if (k == Kind::drive || k == Kind::chorus || k == Kind::delay || k == Kind::reverb)
            setValue(commonId(s, "enabled"), 0);
    }
}
UGCProcessor::~UGCProcessor()
{
    cancelPendingUpdate();
    stopThread(-1);
    cleanup();
}
void UGCProcessor::cleanup()
{
    for (auto &rt : runtimes)
    {
        delete rt.spare.exchange(nullptr);
        rt.modelLatency = 0;
        for (int lane = 0; lane < 2; ++lane)
        {
            delete rt.pending[lane].exchange(nullptr);
            delete rt.active[lane];
            rt.active[lane] = nullptr;
        }
    }
    int a, b, c, d;
    garbageFifo.prepareToRead(128, a, b, c, d);
    for (int i = 0; i < b; ++i)
        delete garbage[a + i];
    for (int i = 0; i < d; ++i)
        delete garbage[c + i];
    garbageFifo.finishedRead(b + d);
}
void UGCProcessor::prepareToPlay(double rate, int)
{
    stopThread(-1);
    cleanup();
    sampleRate = rate;
    int initialQuality = std::clamp((int)qualityParam->load(), 0, 3);
    appliedQuality = initialQuality;
    quietSamples = 0;
    hasRendered = false;
    for (auto &s : signatures)
        s.clear();
    for (auto &rt : runtimes)
    {
        for (auto &dsp : rt.dsp)
            dsp.prepare(rate, initialQuality);
        rt.lane = 0;
        rt.rendered.fill(false);
    }
    for (int q = 0; q < 4; ++q)
        qualityLatencies[q] = runtimes[0].dsp[0].latencyForQuality(q);
    inputGain.reset(rate, .02);
    outputGain.reset(rate, .02);
    inputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(inputParam->load()));
    outputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(outputParam->load()));
    tunerFifo.reset();
    spectrumFifo.reset();
    for (auto &bin : spectrum)
        bin = -96;
    for (auto &meter : moduleRms)
        meter = 0;
    for (auto &meter : modulePeak)
        meter = 0;
    for (int s = 0; s < slots; ++s)
    {
        moduleReduction[s] = 0;
        reductionPeak[s] = 0;
        dynamicsInput[s] = 0;
        dynamicsOutput[s] = 0;
        gateMeters[s].publish({});
    }
    inputRms = outputRms = 0;
    inputClip = outputClip = false;
    inputPeakRemaining = outputPeakRemaining = inputClipRemaining = outputClipRemaining = 0;
    dcFilter.reset();
    for (int z = 0; z < 4; ++z)
    {
        inputMatrix[z].reset(rate, .02);
        inputMatrix[z].setCurrentAndTargetValue(z == 0 || z == 3 ? 1.f : 0.f);
    }
    dcMix.reset(rate, .02);
    dcMix.setCurrentAndTargetValue(0);
    monoMix.reset(rate, .02);
    monoMix.setCurrentAndTargetValue(0);
    leftBalance.reset(rate, .02);
    rightBalance.reset(rate, .02);
    leftBalance.setCurrentAndTargetValue(1);
    rightBalance.setCurrentAndTargetValue(1);
    decimate = 0;
    hostBypassed = false;
    resumeFromHostBypass = false;
    bypassWrite = 0;
    for (auto &channel : bypassHistory)
        std::fill(std::begin(channel), std::end(channel), 0.f);
    detectorWrite = 0;
    for (auto &channel : detectorHistory)
        std::fill(std::begin(channel), std::end(channel), 0.f);
    for (auto &bin : inputSpectrum)
        bin = -96;
    tunerHz = 0;
    // A restored session must be ready at sample zero, including offline bounces.
    for (int s = 0; s < slots; ++s)
        if (kind(s) == Kind::nam)
            buildNAM(s);
    serviceIRs();
    appliedGraph = requestedGraph();
    graphFade.active = false;
    graphFade.mix.reset(rate, .02);
    graphGain.reset(rate, .005);
    graphGain.setCurrentAndTargetValue(1);
    renderedLatency = graphLatency(appliedGraph, initialQuality);
    configurationPending = false;
    transitionActive = false;
    prepared = true;
    handleAsyncUpdate();
    // Asset preparation and visual analysis must yield to host audio work.
    startThread(juce::Thread::Priority::low);
}
void UGCProcessor::releaseResources()
{
    prepared = false;
    stopThread(-1);
}
bool UGCProcessor::isBusesLayoutSupported(const BusesLayout &l) const
{
    int i = l.getMainInputChannels(), o = l.getMainOutputChannels();
    return (i == 1 && (o == 1 || o == 2)) || (i == 2 && o == 2);
}
std::array<int, slots> UGCProcessor::order() const
{
    std::array<int, slots> a{};
    auto p = permutation.load();
    for (int i = 0; i < slots; ++i)
        a[i] = (int)((p >> (i * 4)) & 15);
    return a;
}
void UGCProcessor::setValue(const juce::String &key, float v)
{
    if (auto *p = state.getParameter(key))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
}
int UGCProcessor::add(Kind k)
{
    for (int s = 0; s < slots; ++s)
        if (kind(s) == Kind::empty)
        {
            types[s] = (int)k;
            visible[s] = true;
            if (k == Kind::gate)
                setValue(id(s, k, "response"), 1);
            if (k == Kind::eq)
                setValue(id(s, k, "layout"), 1);
            // A genuinely new cabinet adopts Reference even in an older rig's unused slot.
            if (k == Kind::cabinet)
                setValue(id(s, k, "mic_response"), 1);
            if (k == Kind::compressor)
                setValue(id(s, k, "compensation"), 1);
            if (k == Kind::reverb)
                setValue(id(s, k, "reverb_type"), space::chamber);
            if (k == Kind::delay)
            {
                setValue(id(s, k, "echo_path"), 1);
                setValue(id(s, k, "level_mode"), 1);
                setValue(id(s, k, "dry"), .78f);
            }
            setValue(commonId(s, "enabled"), 1);
            setValue(commonId(s, "mix"), k == Kind::reverbPlus ? .28f
                                         : k == Kind::delay || k == Kind::reverb ? .22f
                                         : k == Kind::chorus                   ? .35f
                                                                               : 1.f);
            stateChanged = true;
            triggerAsyncUpdate();
            return s;
        }
    return -1;
}
void UGCProcessor::remove(int s)
{
    visible[s] = false;
    stateChanged = true;
    triggerAsyncUpdate();
}
void UGCProcessor::restore(int s)
{
    if (kind(s) != Kind::empty)
        visible[s] = true;
    stateChanged = true;
    triggerAsyncUpdate();
}
void UGCProcessor::move(int s, int delta)
{
    auto a = order();
    int pos = 0;
    while (pos < slots && a[pos] != s)
        ++pos;
    int dest = pos + delta;
    while (dest >= 0 && dest < slots && !present(a[dest]))
        dest += delta;
    if (pos < slots && dest >= 0 && dest < slots)
    {
        std::swap(a[pos], a[dest]);
        uint64_t v = 0;
        for (int j = 0; j < slots; ++j)
            v |= (uint64_t)a[j] << (4 * j);
        permutation = v;
        stateChanged = true;
    }
}
void UGCProcessor::placeBefore(int slot, int destination)
{
    if (slot < 0 || slot >= slots || slot == destination || !present(slot))
        return;
    auto a = order();
    std::vector<int> sequence(a.begin(), a.end());
    sequence.erase(std::find(sequence.begin(), sequence.end(), slot));
    auto target = destination < 0 ? sequence.end() : std::find(sequence.begin(), sequence.end(), destination);
    sequence.insert(target, slot);
    uint64_t packed = 0;
    for (int i = 0; i < slots; ++i)
        packed |= (uint64_t)sequence[(size_t)i] << (i * 4);
    permutation = packed;
    stateChanged = true;
}
void UGCProcessor::resetModule(int slot)
{
    auto k = kind(slot);
    for (auto &p : specs(k))
        if (k != Kind::eq || p.key != "layout")
            setValue(id(slot, k, p.key), p.def);
    for (auto key : {"input", "output", "mix", "enabled", "polarity"})
    {
        auto *p = state.getParameter(commonId(slot, key));
        setValue(commonId(slot, key), p->convertFrom0to1(p->getDefaultValue()));
    }
    stateChanged = true;
}
namespace
{
struct EchoSetting
{
    const char *key;
    float values[std::size(delay::characterNames)]; // Digital, Analog, Tape
};
constexpr EchoSetting echoColours[]{
    {"echo_path", {1, 1, 1}}, {"first_hp", {20, 100, 55}}, {"first_lp", {20000, 3600, 8500}},
    {"first_drive", {0, 6, 3}}, {"first_shape", {0, 0, 0}}, {"hp", {20, 170, 95}},
    {"lp", {20000, 2400, 5200}}, {"drive", {0, 8, 4}}, {"sat_shape", {0, 0, 0}},
    {"wow_depth", {0, 0, 1.35f}}, {"wow_rate", {.55f, .55f, .55f}},
    {"flutter_depth", {0, 0, .12f}}, {"flutter_rate", {6.7f, 6.7f, 6.7f}}};
}
void UGCProcessor::setLevelsSeparate(int slot, bool separate)
{
    if (!juce::isPositiveAndBelow(slot, slots) || !hasSplitLevels(kind(slot)))
        return;
    const auto k = kind(slot);
    const int level = levelIndex(k);
    auto &rt = runtimes[slot];
    const auto &params = rt.params[(int)k];
    const bool wasSeparate = params[level]->load() > .5f;
    if (separate == wasSeparate)
        return;

    const float mix = rt.common[2]->load();
    const auto levels = wasSeparate ? delay::Levels{params[level + 1]->load(), mix}
                                    : delay::linkedLevels(mix, params[level + 2]->load());
    rt.heldLevels.store(levels);
    ++rt.levelEditRevision;
    if (separate)
    {
        setValue(id(slot, k, "dry"), levels.dry);
        setValue(commonId(slot, "mix"), levels.wet);
    }
    else
    {
        const float total = levels.dry + levels.wet;
        setValue(id(slot, k, "linked_level"), total);
        setValue(commonId(slot, "mix"), total > 0 ? levels.wet / total : .5f);
    }
    setValue(id(slot, k, "level_mode"), separate ? 1.f : 0.f);
    ++rt.levelEditRevision;
    stateChanged = true;
}
int UGCProcessor::matchingDelayCharacter(int slot) const
{
    for (int i = 0; i < (int)std::size(delay::characterNames); ++i)
        if (std::all_of(std::begin(echoColours), std::end(echoColours), [&](const EchoSetting &control)
            {
                const float value = state.getRawParameterValue(id(slot, Kind::delay, control.key))->load();
                return std::abs(value - control.values[i]) <= .00001f * std::max(1.f, control.values[i]);
            }))
            return i;
    return -1;
}
void UGCProcessor::factoryModule(int s, int preset)
{
    auto k = kind(s);
    if (k == Kind::drive && (preset == ojdLpPreset || preset == ojdHpPreset))
    {
        const bool hp = preset == ojdHpPreset;
        const auto tree = juce::ValueTree::readFromData(
            hp ? OjdPresets::OJD_HP__Drive_5_Tone_5_ugcp : OjdPresets::OJD_LP__Drive_5_Tone_5_ugcp,
            hp ? OjdPresets::OJD_HP__Drive_5_Tone_5_ugcpSize : OjdPresets::OJD_LP__Drive_5_Tone_5_ugcpSize);
        jassert(tree.hasType("UGC_MODULE") && (int)tree["kind"] == (int)k);
        applyModuleParameters(s, tree);
        setValue(id(s, k, "drive_link"), static_cast<float>(preset - 2));
        return;
    }
    auto set = [&](const char *key, float value) { setValue(id(s, k, key), value); };
    if (k == Kind::gate && preset >= 3 && preset < 3 + (int)std::size(gate::presets))
    {
        struct Voice
        {
            float threshold, ratio, knee, attack, hold, release, range, hysteresis;
            float rms, window, hp, lp, hz, emphasis, pick, preserve, adaptive;
            int hard, curve;
        };
        static constexpr Voice voices[] = {
            {-61, 2, 9, .6f, 45, 245, 22, 6, .78f, 8, 65,  8800,  940, 1, .72f, .65f, .55f, 0, 0},
            {-54, 3, 7, 1.3f, 36, 210, 38, 5, .68f, 6, 125, 7000, 1100, 3, .50f, .60f, .65f, 0, 0},
            {-59, 2.8f, 10, .8f, 85, 350, 32, 11, .72f, 8, 90, 8000, 800, 2, .72f, .95f, .50f, 0, 0},
            {-50, 5, 5, 1, 32, 160, 45, 5, .52f, 4, 75, 8200, 1350, 2, .50f, .48f, .65f, 0, 0},
            {-46, 9, 4, .7f, 25, 115, 66, 6, .55f, 3, 85, 6600, 1600, 3, .35f, .42f, .74f, 0, 2},
            {-48, 10, 3, .22f, 17, 61, 72, 5, .36f, 2, 98, 7200, 1800, 2, .82f, .20f, .8f, 1, 2},
            {-39, 12, 2, .25f, 7, 40, 80, 4, .28f, 1.5f, 105, 7800, 2100, 2, .36f, .05f, .85f, 1, 2}};
        static_assert(std::size(voices) == std::size(gate::presets));
        const auto &v = voices[preset - 3];
        // Preserve the chosen detector source, channel link and chain gain staging.
        set("response", 1); set("mode", v.hard); set("listen", 0);
        set("threshold", v.threshold); set("ratio", v.ratio); set("knee", v.knee);
        set("attack", v.attack); set("hold", v.hold); set("release", v.release);
        set("range", v.range); set("hysteresis", v.hysteresis);
        set("rms", v.rms); set("rms_window", v.window); set("sc_hp", v.hp); set("sc_lp", v.lp);
        set("focus_freq", v.hz); set("emphasis", v.emphasis); set("pick", v.pick);
        set("preserve", v.preserve); set("adaptive", v.adaptive); set("tracking", 0);
        set("attack_curve", 0); set("release_curve", v.curve);
        return;
    }
    if (k == Kind::reverbPlus)
    {
        if (preset < 0 || preset >= (int)std::size(plus::presets))
            return;
        const int mode = preset / 2;
        const bool alternate = (preset % 2) != 0;
        // Recall just this voice plus common controls, preserving the other two edits.
        const auto &all = specs(k);
        for (size_t j = 1; j < all.size(); ++j)
        {
            const int bank = j < plus::shimmerDecay ? plus::cloud : j < plus::time ? plus::shimmer : plus::reverse;
            if (bank == mode || j >= plus::width)
                setValue(id(s,k,all[j].key), all[j].def);
        }
        if (mode == plus::cloud)
        {
            set("diffusion", alternate ? .15f : .89f);
            set("tank", alternate ? .31f : .87f);
            set("cloud_decay", alternate ? 2.7f : 7.f);
            set("mod", alternate ? .18f : .52f);
            set("tone", alternate ? .88f : .56f);
        }
        else if (mode == plus::shimmer)
        {
            set("pitch1", alternate ? -12 : 12);
            set("pitch2", alternate ? -5 : 7);
            set("voice2", alternate ? 1 : 0);
            set("balance", .54f);
            set("routing", alternate ? 0 : 2);
            set("amount", alternate ? .4f : .64f);
        }
        else
        {
            set("sync", 1);
            set("division", alternate ? 8 : 3);
            set("attack", alternate ? 35 : 85);
            set("forward", alternate ? .24f : .05f);
            set("reverse_decay", alternate ? 2.3f : .95f);
        }
        setValue(commonId(s,"mix"), mode == plus::reverse ? .58f : .32f);
        setValue(commonId(s,"enabled"), 1);
        set("mode", (float)mode);
        stateChanged = true;
        return;
    }
    if (k == Kind::reverb && preset >= 3 && preset < 3 + (int)std::size(space::presetNames))
    {
        struct Voice
        {
            float size, decay, pre, damp, diffusion, density, build, shape, early, blend,
                  low, high, modRate, modDepth, hp, lp, mix;
        };
        constexpr Voice voices[] = {
            {.35f,.64f, 5,.42f,.56f,.78f, 8,.20f, 0,.52f,.78f,.64f,.46f,.08f,120, 8300,.19f},
            {.56f,1.65f,14,.41f,.78f,.94f,19,.42f,-1,.70f,.88f,.77f,.32f,.19f,145, 7900,.22f},
            {.84f,3.45f,32,.50f,.74f,.76f,48,.72f,-3,.84f,1.1f,.62f,.21f,.31f,155, 7400,.24f},
            {.92f,7.40f,40,.46f,.84f,.89f,84,.90f,-6,.94f,.82f,.75f,.15f,.66f,185, 8100,.34f},
            {.59f,2.35f,18,.30f,.83f,.80f,12,.50f, 0,.80f,.70f,.94f,.42f,.29f,180,10500,.22f},
            {.51f,1.85f, 3,.34f,.70f,.80f,30,.50f, 0,.80f,.81f,.75f,.37f,.25f,160, 6200,.21f}};
        static_assert(std::size(voices) == std::size(space::presetNames));
        const int type = preset - 2;
        const auto &v = voices[preset - 3];
        resetModule(s);
        set("size", v.size);
        set("decay", v.decay);
        set("predelay", v.pre);
        set("damping", v.damp);
        set("diffusion", v.diffusion);
        set("density", v.density);
        set("build_up", v.build);
        set("rise_shape", v.shape);
        set("early_level", v.early);
        set("early_pattern", type == space::hall || type == space::ambient ? 1 : 0);
        set("late_blend", v.blend);
        set("low_decay", v.low);
        set("high_decay", v.high);
        set("mod_rate", v.modRate);
        set("mod_depth", v.modDepth);
        set("hp", v.hp);
        set("lp", v.lp);
        set("duck_mode", 1);
        set("tank_diffusion", .78f);
        set("dwell", .54f);
        set("drip", .64f);
        set("dispersion", .71f);
        setValue(commonId(s, "mix"), v.mix);
        set("reverb_type", (float)type);
        return;
    }
    if (k == Kind::delay && preset >= 3 && preset < 3 + (int)std::size(delay::characterNames))
    {
        // Colour-only presets: retain the user's timing, tap pattern, mix, level and bypass.
        for (const auto &control : echoColours)
            set(control.key, control.values[preset - 3]);
        stateChanged = true;
        return;
    }
    if (k == Kind::chorus)
    {
        const auto mode = (int)state.getRawParameterValue(id(s, k, "mod_mode"))->load();
        if (mode != modulation::chorus)
        {
            const int intensity = std::clamp(preset, 0, 2);
            constexpr float phaseSweep[] = {.75f, 1.5f, 2.5f}, flangeSweep[] = {35, 65, 90};
            constexpr float feedback[] = {.1f, .35f, .65f};
            if (mode == modulation::phaser)
                set("phaser_sweep", phaseSweep[intensity]);
            else
                set("flanger_sweep", flangeSweep[intensity]);
            set("feedback", feedback[intensity]);
            setValue(commonId(s, "mix"), intensity == 0 ? .3f : .5f);
            return;
        }
    }
    if (k == Kind::eq && state.getRawParameterValue(id(s, k, "layout"))->load() > .5f)
    {
        // Tone presets leave the slot level, mix, polarity and power alone.
        const auto &voice = graphic::presets[std::clamp(preset, 0, (int)std::size(graphic::presets) - 1)];
        for (int i = 0; i < graphic::count; ++i)
            set(graphic::bands[i].key, voice.gain[i]);
        return;
    }
    resetModule(s);
    if (k == Kind::compressor && preset >= 3 && preset < 3 + (int)std::size(comp::presets))
    {
        // Musical starting points, not calibrated hardware measurements.
        struct Voice
        {
            float threshold, ratio, knee, attack, release, rms, hp, blend;
            float pick, sustain, bend, saturation, headroom, bias, tone;
            float feedback, slow, memory, depth;
        };
        static constexpr Voice voices[] = {
            {-27, 6, 4, 4, 125, .22f,  65, .92f, .27f, 3,  .20f, .28f, -9,  .22f, -.8f, 1,  540, .24f, .70f},
            {-26, 5, 8, 7, 205, .38f,  55, .90f, .14f, 4, -.18f, .35f, -8,  .35f,-1.5f, 1,  720, .38f, .66f},
            {-30, 6, 5, 9, 215, .46f,  78, .98f, .38f, 6,  .12f, .15f, -4,  .12f, 2.0f, 0,  900, .38f, .72f},
            {-24, 4, 9,12, 105, .38f,  85, .62f, .44f, 2, -.20f, .09f, -3,  .14f, 1.3f, 0,    0,    0, .70f},
            {-26, 4, 6,15, 100, .25f,  95, .78f, .88f,.7f, -.08f, .12f, -6, -.13f, .45f, 0,    0,    0, .98f},
            {-22, 4, 3, 2,  95, .17f,  55, .78f, .43f, 1,  .10f, .18f,  3,  .12f,  .6f, 1,    0,    0, .62f},
            {-23, 8, 2,.5f, 75, .10f,  45,  1.f, .08f, 0,  .12f, .32f, -6,  .35f,  .5f, 1,    0,    0, .66f},
            {-25, 2.5f,12,.7f,105,.65f, 45,  1.f, .04f, 4, -.32f, .24f, -5,  .48f, -.7f, 1, 2200, .72f, .82f}};
        static_assert(std::size(voices) == std::size(comp::presets));
        const auto &v = voices[preset - 3];
        set("threshold", v.threshold);
        set("ratio", v.ratio);
        set("knee", v.knee);
        set("attack", v.attack);
        set("release", v.release);
        set("rms", v.rms);
        set("rms_window", preset == 10 ? 4 : 3);
        set("sc_hp", v.hp);
        set("topology", v.feedback);
        set("preserve", v.pick);
        set("sustain", v.sustain);
        set("contour", v.bend);
        set("colour", v.saturation);
        set("headroom", v.headroom);
        set("harmonics", v.bias);
        set("tone", v.tone);
        set("attack_curve", 2);
        set("release_curve", 2);
        if (v.slow > 0)
        {
            set("recovery", 1);
            set("slow_time", v.slow);
            set("memory", v.memory);
        }
        set("auto_makeup", 1);
        set("auto_depth", v.depth);
        setValue(commonId(s, "mix"), v.blend);
        return;
    }
    if (k == Kind::drive && preset >= firstPedalPreset &&
        preset < firstPedalPreset + static_cast<int>(std::size(pedalPresets)))
    {
        set("drive_link", static_cast<float>(preset - 2));
        const auto &voice = pedalPresets[preset - firstPedalPreset];
        set("s0_shape", 5); // Custom
        for (size_t i = 0; i < voice.curve.size(); ++i)
            setValue(id(s, k, "curve" + juce::String(static_cast<int>(i))), voice.curve[i]);
        for (const auto &setting : voice.settings)
            set(setting.key, setting.value);
        setValue(commonId(s, "mix"), voice.mix);
        setValue(commonId(s, "output"), voice.outputDb);
        setValue(commonId(s, "enabled"), 1);
        stateChanged = true;
        return;
    }
    if (k == Kind::amp && preset >= 10 && preset < 10 + ampPresets().size())
    {
        const int v = preset - 10;
        const float stages[] = {1, 2, 2, 2, 3, 4}, drive[] = {1, 10, 14, 9, 20, 25};
        const float bass[] = {1, 2, -2, -1, -3, 2}, mid[] = {-2, 3, 4, -2, 2, -3};
        const float treble[] = {2, -2, 2, 4, 1, 3}, master[] = {0, 5, 6, 3, 7, 5};
        set("amp_link", v + 1);
        set("stages", stages[v]);
        set("hp", v == 5 ? 130 : v == 4 ? 100 : 55);
        set("bass", bass[v]);
        set("mid", mid[v]);
        set("treble", treble[v]);
        set("midfreq", v == 2 ? 850 : v == 5 ? 1100 : v == 0 ? 550 : 650);
        set("tonepos", 1);
        set("master", master[v]);
        set("presence", v == 5 ? 4 : v == 4 ? 3 : 1);
        set("depth", v >= 4 ? 3 : 0);
        set("postlp", v == 1 ? 9000 : 15000);
        set("pre_bass", v == 5 ? -8 : v == 4 ? -6 : v == 2 ? -3 : 0);
        set("harm_amount", v == 0 ? .08f : .22f);
        set("harm_even", v == 1 ? .8f : .4f);
        set("harm_odd", v >= 4 ? .8f : .4f);
        set("harm_grain", v == 5 ? .6f : v == 2 ? .3f : .1f);
        set("focus_freq", v == 2 ? 1200 : 850);
        set("focus_gain", v >= 4 ? 3 : v == 2 ? 2 : 0);
        set("headroom", v == 0 ? 6 : v == 2 ? 2.5f : v == 3 ? 3 : 0);
        set("touch", v < 4 ? 3 : v == 4 ? 2 : 1);
        set("sag", v == 1 ? 5 : v == 4 ? 3 : v == 5 ? 1 : v == 0 ? .8f : 2);
        set("sag_attack", v == 1 ? 45 : 30);
        set("sag_release", v == 1 ? 240 : v == 4 ? 200 : 180);
        set("bright_freq", v == 3 ? 2200 : 3000);
        set("harm_drive", v == 4 ? 14 : 12);
        set("edge_smooth", v == 1 ? .25f : .1f);
        for (int stage = 0; stage < 4; ++stage)
        {
            auto prefix = "s" + juce::String(stage) + "_";
            setValue(id(s, k, prefix + "drive"), stage == 0 ? drive[v] : stage == 1 ? drive[v] * .6f : 9);
            setValue(id(s, k, prefix + "level"), v == 0 ? -1 : v >= 4 ? -8 : -4);
            setValue(id(s, k, prefix + "shape"), v == 1 ? 1 : v == 5 && stage == 1 ? 2 : 0);
        }
        // Stage bandwidth, tone-stack placement and power-stage knee distinguish the centre tones.
        struct AmpVoice
        {
            float interstageHP, interstageLP, toneStage, bright, tight, masterHard, masterAsym;
        };
        static constexpr AmpVoice voices[]{
            {30, 15500, 0, 2.5f, -.75f, .78f, .02f},  // Deluxe Reverb
            {45, 7800, 1, 0, 0, 1.25f, .16f},     // Tweed
            {100, 10000, 0, 2, -3.5f, 1.1f, .05f}, // JCM800
            {55, 11500, 1, 4, -1, 1.18f, .09f},  // AC30
            {105, 9800, 0, 1, -3, .95f, .05f},   // SLO
            {125, 9000, 0, 0, -4, .86f, .02f}};  // Rectifier
        const auto &voice = voices[v];
        set("s0_lp", voice.interstageLP);
        set("s1_hp", voice.interstageHP);
        set("tone_stage", voice.toneStage);
        set("bright", voice.bright);
        set("tight", voice.tight);
        set("master_hard", voice.masterHard);
        set("master_asym", voice.masterAsym);
        // Fixed trims for the 110/165/247 Hz reference; no runtime automatic gain control.
        const float trim[] = {.844f, -3.797f, -13.699f, -6.726f, -13.344f, -14.845f};
        setValue(commonId(s, "output"), trim[v]);
        stateChanged = true;
        return;
    }
    if (k == Kind::cabinet && preset >= 3 && preset < 3 + cabinetPresets().size())
    {
        const int v = preset - 3;
        const float hp[] = {60, 65, 80, 65, 75, 90};
        const float resonance[] = {100, 130, 115, 90, 100, 85}, body[] = {.5f, 4, 3, 2, 2.5f, 4};
        const float mids[] = {-2, 2, 3, 3, -2, 2}, centre[] = {1200, 900, 1700, 1800, 800, 1700};
        set("hp", hp[v]);
        set("resfreq", resonance[v]);
        set("resgain", body[v]);
        set("midfreq", centre[v]);
        set("midgain", mids[v]);
        set("speakers", v >= 3 ? 1 : 0);
        set("mic_enabled", 1);
        set("mic_count", v == 4 || v == 5 ? 1 : 0);
        set("mic0_type", v == 0 || v == 3 ? 3 : v == 1 ? 2 : 0);
        set("mic0_angle", v == 1 ? 30 : v == 2 ? 20 : 10);
        set("mic0_distance", v == 0 ? 10 : v == 3 ? 15 : 5);
        set("mic0_position", v == 1 ? .7f : .3f);
        set("mic1_type", v == 5 ? 1 : 2);
        // Narrow the arrival gap of the 1936 pair to reduce cancellation in the pick band.
        set("mic1_distance", v == 4 ? 7.5f : v == 5 ? 8 : 15);
        if (v == 4)
            set("mic0_proximity", .8f);
        set("mic1_angle", 25);
        set("mic1_position", .6f);
        set("mic1_level", -3);
        set("mic1_speaker", v >= 3 ? 1 : 0);
        // Centre-to-edge response follows the speaker. The two Vintage 30 cabinets
        // share that contour and differ in enclosure resonance and mic placement.
        struct CabVoice
        {
            float resQ, midQ, peakHz, peakDb, notchHz, notchDb, highCut, slope, edgeDb, roll;
        };
        static constexpr CabVoice voices[]{
            {.80f, .72f, 2800, 2.4f, 3900, -2.5f, 6300, 0, 4.5f, .30f}, // C12K
            {.88f, .75f, 1950, 1.6f, 3400, -3.5f, 4600, 0, 3.5f, .26f}, // Tweed alnico
            {1.25f, .85f, 3000, 4.2f, 4400, -4, 5600, 1, 8, .6f},       // PPC112 V30
            {.90f, .65f, 2350, 2, 3700, -3, 5000, 1, 5.5f, .42f},        // Greenback
            {1.10f, .90f, 2550, 2.8f, 3950, -3.8f, 5100, 1, 6.5f, .48f}, // G12T-75
            {1.40f, .85f, 3000, 4.2f, 4400, -4, 5600, 1, 8, .6f}};       // Rectifier V30
        const auto &voice = voices[v];
        set("resq", voice.resQ);
        set("midq", voice.midQ);
        set("highfreq", voice.peakHz);
        set("highgain", voice.peakDb);
        set("notchfreq", voice.notchHz);
        set("notchgain", voice.notchDb);
        set("lp", voice.highCut);
        set("lp_slope", voice.slope);
        set("edge_loss", voice.edgeDb);
        set("edge_roll", voice.roll);
        const float trim[] = {1.636f, -9.008f, -.481f, -.031f, -1.998f, -.031f};
        setValue(commonId(s, "output"), trim[v]);
        stateChanged = true;
        return;
    }
    if (k == Kind::preamp && preset >= 3 && preset < 3 + preampPresets().size())
    {
        // Manufacturer-informed starting points, not measured hardware/circuit models.
        // All tone, gain and harmonic controls remain editable. See PREAMP_CHARACTER.md.
        const int voice = preset - 3;
        const float drive[] = {8, 9, 10, 0}, level[] = {-8, -9, -6, 0};
        const float bass[] = {.9f, -.3f, 1.5f, 0}, treble[] = {-.4f, .6f, -1.f, 0};
        const float amount[] = {.025f, .02f, .035f, 0}, even[] = {.65f, .15f, .9f, 0};
        const float odd[] = {.35f, .85f, .1f, 0}, headroom[] = {6, 8, 4, 12};
        set("stages", voice == 2 ? 2 : 1);
        set("hp", voice == 1 ? 35 : 20);
        set("postlp", voice == 2 ? 16000 : 20000);
        set("bass", bass[voice]);
        set("bassfreq", voice == 0 ? 180 : 120);
        set("mid", voice == 1 ? .8f : 0);
        set("midfreq", 1800);
        set("midq", .7f);
        set("treble", treble[voice]);
        set("treblefreq", 4500);
        set("s0_drive", drive[voice]);
        set("s0_level", level[voice]);
        set("s0_shape", voice == 2 ? 1 : 0);
        set("s0_hard", voice == 1 ? 1.2f : 1);
        set("s0_asym", voice == 2 ? .16f : voice == 0 ? .04f : 0);
        set("s0_negative", voice == 2 ? 1.1f : 1);
        set("s1_drive", 6);
        set("s1_level", -4);
        set("s1_asym", voice == 2 ? .14f : 0);
        set("harm_amount", amount[voice]);
        set("harm_drive", voice == 3 ? 0 : 9);
        set("harm_even", even[voice]);
        set("harm_odd", odd[voice]);
        set("harm_grain", voice == 1 ? .18f : voice == 2 ? .05f : 0);
        set("harm_hp", 35);
        set("harm_lp", voice == 2 ? 9000 : 15000);
        set("focus_freq", voice == 0 ? 220 : voice == 1 ? 1800 : 300);
        set("focus_gain", voice == 0 ? 1.5f : voice == 1 ? 1 : voice == 2 ? .8f : 0);
        set("focus_recover", .75f);
        set("headroom", headroom[voice]);
        set("clip_blend", voice == 0 ? .92f : voice == 2 ? .88f : 1);
        set("touch", voice == 0 ? 1.2f : voice == 1 ? 1.5f : 0);
        set("sag", voice == 0 ? .65f : voice == 1 ? .1f : voice == 2 ? 1.3f : 0);
        set("sag_attack", voice == 1 ? 8 : 22);
        set("sag_release", voice == 2 ? 160 : 100);
        set("edge_smooth", voice == 2 ? .1f : 0);
        set("edge_time", .04f);
        const float trim[] = {-.281f, .604f, -1.562f, .409f}; // Fixed reference-signal trims.
        setValue(commonId(s, "output"), trim[voice]);
        stateChanged = true;
        return;
    }
    if ((k == Kind::drive || k == Kind::amp) && preset >= 3 && preset <= 9)
    {
        // User-reference voicings, not captures or component models. Existing preset indices stay intact.
        const int voice = preset - 3;
        const float stages[] = {1, 1, 1, 2, 3, 2, 1};
        const float drive[] = {18, 20, 30, 18, 20, 28, 22};
        const float clip[] = {.45f, .82f, 1, .95f, 1, 1, .95f};
        const float even[] = {.65f, .1f, .3f, .35f, .5f, .2f, .35f};
        const float odd[] = {.25f, .8f, .8f, .7f, .6f, .9f, .75f};
        const float grain[] = {.1f, .1f, .8f, .4f, .25f, .7f, .2f};
        const float focus[] = {1000, 750, 1400, 1100, 900, 1700, 1500};
        const float boost[] = {3, 8, 5, 2, 3, 8, 3};
        const float recovery[] = {.4f, .4f, .8f, .3f, .5f, .75f, .75f};
        const float cut[] = {11000, 6500, 3200, 8000, 7000, 8500, 9500};
        set("stages", stages[voice]);
        set("s0_drive", drive[voice]);
        set("s0_level", -12);
        set("s0_shape", voice == 2 ? 3 : voice == 3 ? 2 : 0);
        set("clip_blend", clip[voice]);
        set("harm_amount", .25f);
        set("harm_even", even[voice]);
        set("harm_odd", odd[voice]);
        set("harm_grain", grain[voice]);
        set("focus_freq", focus[voice]);
        set("focus_gain", boost[voice]);
        set("focus_recover", recovery[voice]);
        set("postlp", cut[voice]);
        set("harm_lp", cut[voice]);
        set("touch", voice == 0 || voice == 4 ? 2 : 1);
        set("sag", voice == 4 ? 4 : voice == 0 ? 1 : 2);
        set("edge_smooth", voice == 2 ? .55f : .15f);
        set("edge_time", voice == 2 ? .1f : .04f);
        set("headroom", voice == 0 ? 3 : voice == 2 || voice == 5 ? -2 : 0);
        if (voice == 1)
        {
            set("pre_bass", -8);
            set("pre_mid", 3);
            set("pre_midfreq", 750);
        }
        if (voice >= 3 && voice <= 5)
        {
            set("s0_level", voice == 3 ? -8 : -9);
            set("s1_drive", voice == 5 ? 18 : 12);
            set("s1_level", voice == 5 ? -10 : -6);
            set("post_bass", voice == 5 ? 5 : 1);
            set("post_mid", voice == 5 ? -7 : 3);
            set("post_midfreq", 800);
            set("post_treble", voice == 5 ? 3 : 1);
        }
        if (voice == 4)
        {
            set("s2_drive", 8);
            set("s2_level", -6);
            set("pre_bass", -5);
        }
        if (voice == 5)
        {
            set("s1_shape", 3);
            set("pre_bass", -10);
            set("pre_mid", 7);
            set("pre_midfreq", 900);
            set("pre_midq", 1.3f);
        }
        if (k == Kind::amp)
        {
            set("presence", voice >= 3 ? 3 : 0);
            set("depth", voice == 4 ? 2 : 0);
        }
        if (voice == 6)
        {
            if (k == Kind::drive)
                set("drive_link", static_cast<float>(preset - 2));
            // OCD reference: an open, responsive HP-leaning crunch, using the existing engine.
            set("hp", 35);
            const bool pedal = k == Kind::drive;
            if (pedal)
                setValue(commonId(s, "mix"), .90f);
            set("pre_bass", pedal ? -2.5f : -1);
            set("s0_shape", 3);
            set("s0_negative", .92f);
            set("headroom", pedal ? 4 : 3);
            set("harm_amount", .15f);
            set("harm_drive", pedal ? 12 : 10);
            set("touch", pedal ? 4 : 3);
            set("sag", .6f);
            set("sag_attack", 40);
            set("sag_release", 100);
            set("edge_smooth", .08f);
            set("edge_time", .025f);
            set("post_mid", 1.5f);
            set("post_midfreq", 1400);
            set("post_midq", .7f);
            if (k == Kind::amp)
            {
                set("master", 2);
                set("presence", 1.5f);
                set("depth", 1);
            }
        }
        setValue(commonId(s, "enabled"), 1);
        // Fixed trims measured with the documented 110/165/247 Hz reference input; no runtime AGC.
        const float driveTrim[] = {-2.16f, -2.22f, -9.24f, -12.87f, -12.34f, -12.72f, -7.548f};
        const float ampTrim[] = {-3.32f, -4.46f, -11.79f, -14.81f, -15.09f, -15.00f, -11.05f};
        setValue(commonId(s, "output"), k == Kind::amp ? ampTrim[voice] : driveTrim[voice]);
        stateChanged = true;
        return;
    }
    if (SlotDSP::nonlinear(k))
    {
        set("stages", preset == 0 ? 1 : preset == 1 ? 2 : 3);
        for (int n = 0; n < 4; ++n)
            setValue(id(s, k, "s" + juce::String(n) + "_drive"), preset == 0   ? 0.f
                                                                 : preset == 1 ? 10.f
                                                                               : 20.f);
    }
    else if (k == Kind::eq)
    {
        float values[3][6] = {{0, 0, 0, 0, 0, 0}, {-3, -2, 1, 3, 2, -2}, {3, 1, -4, -2, 2, 1}};
        for (int b = 0; b < 6; ++b)
        {
            setValue(id(s, k, "b" + juce::String(b) + "_on"), 1);
            setValue(id(s, k, "b" + juce::String(b) + "_gain"), values[preset % 3][b]);
        }
    }
    else if (k == Kind::delay)
    {
        set("time", preset == 0 ? 110 : preset == 1 ? 350 : 700);
        set("feedback", preset == 0 ? .12f : preset == 1 ? .35f : .65f);
        set("dry", .75f);
        setValue(commonId(s, "mix"), .25f);
    }
    else if (k == Kind::reverb)
    {
        set("size", preset == 0 ? .3f : preset == 1 ? .6f : .85f);
        setValue(commonId(s, "mix"), preset == 2 ? .4f : .2f);
    }
    else if (k == Kind::chorus)
    {
        set("depth", preset == 0 ? 2 : preset == 1 ? 5 : 9);
        set("voices", preset == 2 ? 4 : 2);
        setValue(commonId(s, "mix"), .35f);
    }
    else if (k == Kind::compressor)
    {
        set("threshold", preset == 0 ? -18 : preset == 1 ? -24 : -32);
        set("ratio", preset == 0 ? 2 : preset == 1 ? 4 : 8);
    }
    else if (k == Kind::gate)
    {
        set("threshold", preset == 0 ? -65 : preset == 1 ? -50 : -35);
    }
    else if (k == Kind::cabinet)
    {
        set("lp", preset == 0 ? 9000 : preset == 1 ? 6500 : 4200);
    }
    stateChanged = true;
}
void UGCProcessor::applyModuleParameters(int s, const juce::ValueTree &tree)
{
    const auto k = kind(s);
    for (auto &p : specs(k))
        if (tree.hasProperty(p.key))
            setValue(id(s, k, p.key), (float)tree[p.key]);
        else if (p.version > 1)
            setValue(id(s, k, p.key), restoredDefault(k, p));
    for (auto key : {"input", "output", "mix", "enabled", "polarity"})
        if (tree.hasProperty("common_" + juce::String(key)))
            setValue(commonId(s, key), (float)tree["common_" + juce::String(key)]);
    stateChanged = true;
}
int UGCProcessor::duplicate(int s)
{
    {
        juce::ScopedLock lock(metadata);
        size_t total = 0;
        for (auto &pair : assets)
            for (auto &a : pair)
                total += a.bytes.getSize();
        for (auto &a : assets[s])
            total += a.bytes.getSize();
        if (total > 64 * 1024 * 1024)
            return -1;
    }
    auto k = kind(s);
    int d = add(k);
    if (d < 0)
        return d;
    for (auto &p : specs(k))
        setValue(id(d, k, p.key), state.getRawParameterValue(id(s, k, p.key))->load());
    for (auto key : {"input", "output", "mix", "enabled", "polarity"})
        setValue(commonId(d, key), state.getRawParameterValue(commonId(s, key))->load());
    {
        juce::ScopedLock lock(metadata);
        assets[d] = assets[s];
        modelStatus[d].clear();
        ++revision[d];
    }
    return d;
}
UGCProcessor::Graph UGCProcessor::requestedGraph() const
{
    Graph graph;
    graph.ordering = order();
    for (int s = 0; s < slots; ++s)
        if (present(s))
        {
            graph.mask |= (uint16_t)(1u << s);
            graph.kinds[s] = kind(s);
        }
    return graph;
}
int UGCProcessor::graphLatency(const Graph &graph, int quality) const
{
    int result = 0;
    for (int s = 0; s < slots; ++s)
        if ((graph.mask & (1u << s)) && SlotDSP::nonlinear(graph.kinds[s]))
            result += qualityLatencies[(size_t)quality].load();
        else if ((graph.mask & (1u << s)) && graph.kinds[s] == Kind::nam)
            result += runtimes[s].modelLatency.load();
    return result;
}
void UGCProcessor::applyGraph(const Graph &graph, int quality)
{
    if (!graphFade.active)
        for (int s = 0; s < slots; ++s)
            if ((graph.mask & (1u << s)) &&
                (!(appliedGraph.mask & (1u << s)) || appliedGraph.kinds[s] != graph.kinds[s]))
            {
                auto &rt = runtimes[s];
                rt.dsp[rt.lane].reset();
                rt.rendered[rt.lane] = false;
            }
    appliedGraph = graph;
    if (quality != appliedQuality.load())
        for (auto &rt : runtimes)
            for (auto &dsp : rt.dsp)
                dsp.setQuality(quality);
    appliedQuality = quality;
    // The worker posts the host notification; the audio callback only publishes the value.
    renderedLatency = graphLatency(graph, quality);
}
void UGCProcessor::handleAsyncUpdate()
{
    if (!prepared.load())
        renderedLatency = graphLatency(requestedGraph(), appliedQuality.load());
    const int latency = renderedLatency.load();
    setLatencySamples(latency);
    reportedLatency = latency;
}
double UGCProcessor::getTailLengthSeconds() const
{
    double total = 0;
    for (int s = 0; s < slots; ++s)
    {
        const auto &rt = runtimes[s];
        if (!present(s))
            continue;
        auto k = kind(s);
        const auto &v = rt.params[(int)k];
        bool trails = (k == Kind::reverbPlus && v[plus::trails]->load() > .5f) ||
                      (k == Kind::delay && v[12]->load() > .5f) ||
                      (k == Kind::reverb && v[8]->load() > .5f) || (k == Kind::ir && v[19]->load() > .5f);
        if (rt.common[3]->load() < .5f && !trails)
            continue;
        if (k == Kind::reverb && v[7]->load() > .5f)
            return std::numeric_limits<double>::infinity();
        if (k == Kind::delay)
        {
            const bool freeze = v[11]->load() > .5f;
            const float limit = v[delay::feedbackLimit]->load();
            if (freeze && limit >= 99.95f)
                return std::numeric_limits<double>::infinity();
            const double feedback = delay::feedbackGain(v[4]->load(), freeze, limit);
            total += 4.0 * (feedback > 0.001 ? 1 + std::log(0.0001) / std::log(feedback) : 1);
        }
        if (k == Kind::reverb)
        {
            // A short low AND high ratio must not truncate the unscaled mid band.
            const bool network = v[space::type]->load() > .5f || v[space::algorithm]->load() > .5f;
            const auto ratio = std::max({1.f, v[space::lowRatio]->load(), v[space::highRatio]->load()});
            total += network ? v[space::decay]->load() * ratio * 1.5 + .5 +
                                   (v[space::preDelay]->load() + v[space::buildUp]->load()) * .001
                             : 30.2;
        }
        if (k == Kind::reverbPlus)
        {
            const int mode = (int)v[plus::mode]->load();
            if (mode == plus::reverse)
                total += 4.25 + 1.6 * v[plus::reverseDecay]->load(); // up to two buffered windows
            else if (mode == plus::cloud)
                total += .8 + 1.6 * v[plus::cloudDecay]->load() + v[plus::preDelay]->load() * .001;
            else
                total += 1. + 2. * v[plus::shimmerDecay]->load();
        }
        if (k == Kind::ir)
            total += 10.1;
        if (k == Kind::chorus)
        {
            const double feedback = std::abs(v[6]->load());
            const double tail = (int)v[modulation::mode]->load() == modulation::phaser ? .25 : .08;
            total += tail * (feedback > .001 ? 1 + std::log(.0001) / std::log(feedback) : 1);
        }
    }
    return total;
}
void UGCProcessor::processBlockBypassed(juce::AudioBuffer<float> &b, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    if (!hostBypassed)
        for (int s = 0; s < slots; ++s)
        {
            moduleReduction[s] = 0;
            reductionPeak[s] = 0;
            dynamicsInput[s] = 0;
            dynamicsOutput[s] = 0;
            gateMeters[s].publish({});
        }
    hostBypassed = true;
    const int inputs = getTotalNumInputChannels();
    const int delay = std::clamp(getLatencySamples(), 0, bypassHistorySize - 1);
    float peak = 0;
    double energy = 0;
    for (int j = 0; j < b.getNumSamples(); ++j)
    {
        // Read both inputs before writing a mono-to-stereo or in-place host buffer.
        const float source[2] = {b.getSample(0, j), b.getSample(inputs > 1 ? 1 : 0, j)};
        for (int c = 0; c < 2; ++c)
            bypassHistory[c][bypassWrite] = withinAudioNumericalRange(source[c]) ? source[c] : 0.f;
        const int read = (bypassWrite - delay + bypassHistorySize) % bypassHistorySize;
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            const float x = bypassHistory[c][read];
            b.setSample(c, j, x);
            peak = std::max(peak, std::abs(x));
            energy += (double)x * x;
        }
        bypassWrite = (bypassWrite + 1) % bypassHistorySize;
    }
    inputPeak = outputPeak = peak;
    inputRms = outputRms = (float)std::sqrt(energy / std::max(1, b.getNumSamples() * b.getNumChannels()));
    inputClip = outputClip = peak >= 1;
    cpuPercent = 0;
}
void UGCProcessor::processBlock(juce::AudioBuffer<float> &b, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    if (hostBypassed)
    {
        // VST3 hosts need not call reset at a bypass transition. Discard stale effect
        // memories on resume using the existing allocation-free reset/fade path.
        ++resetCounter;
        hostBypassed = false;
        resumeFromHostBypass = true;
    }
    auto start = juce::Time::getHighResolutionTicks();
    int count = b.getNumSamples(), inputs = getTotalNumInputChannels();
    double bpm = bpmParam->load();
    bool transportKnown = false, playing = false;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            transportKnown = true;
            playing = pos->getIsPlaying();
            if (auto v = pos->getBpm())
                bpm = *v;
        }
    bpm = std::isfinite(bpm) ? std::clamp(bpm, 30., 300.) : 120.;
    displayBpm.store((float)bpm);
    inputGain.setTargetValue(juce::Decibels::decibelsToGain(inputParam->load()));
    outputGain.setTargetValue(muteParam->load() > .5f ? 0
                                                      : juce::Decibels::decibelsToGain(outputParam->load()));
    if (b.getMagnitude(0, count) < .00003f)
        quietSamples = std::min(quietSamples + count, (int)sampleRate.load());
    else
        quietSamples = 0;
    const bool allowLatencyChange =
        !hasRendered || (transportKnown ? !playing : quietSamples >= (int)(sampleRate.load() * .1));
    hasRendered = true;
    auto desiredGraph = requestedGraph();
    int requestedQuality = std::clamp((int)qualityParam->load(), 0, 3);
    int desiredQuality = allowLatencyChange ? requestedQuality : appliedQuality.load();
    bool graphAllowed =
        allowLatencyChange || graphLatency(desiredGraph, appliedQuality.load()) == renderedLatency.load();
    Graph desired = graphAllowed ? desiredGraph : appliedGraph;
    configurationPending = desiredGraph != appliedGraph || requestedQuality != appliedQuality.load();
    bool changing = !graphFade.active && (desired != appliedGraph || desiredQuality != appliedQuality.load());
    uint16_t structuralMask = 0;
    if (!graphFade.active)
        for (int s = 0; s < slots; ++s)
            if (appliedGraph.mask & (1u << s))
            {
                auto &rt = runtimes[s];
                auto kind = appliedGraph.kinds[s];
                const auto &definition = specs(kind);
                if (!rt.rendered[rt.lane])
                    continue;
                for (size_t z = 0; z < definition.size(); ++z)
                    if (structuralParameter(kind, z) &&
                        rt.lastValues[rt.lane][z] != rt.params[(int)kind][z]->load())
                        structuralMask |= (uint16_t)(1u << s);
            }
    if ((changing || structuralMask) && !graphFade.active && desiredQuality == appliedQuality.load() &&
        graphLatency(desired, desiredQuality) == renderedLatency.load())
    {
        beginGraphFade(desired, structuralMask);
        changing = false;
    }
    graphGain.setTargetValue(changing ? 0 : 1);
    static const float matrices[5][4] = {
        {1, 0, 0, 1}, {1, 0, 1, 0}, {0, 1, 0, 1}, {.5f, .5f, .5f, .5f}, {0, 1, 1, 0}};
    const int routing = std::clamp((int)extra[global::channels]->load(), 0, 4);
    const int polarity = (int)extra[global::polarity]->load();
    for (int z = 0; z < 4; ++z)
        inputMatrix[z].setTargetValue(matrices[routing][z] *
                                      (z < 2 ? (polarity == 1 || polarity == 3 ? -1.f : 1.f)
                                             : (polarity == 2 || polarity == 3 ? -1.f : 1.f)));
    dcMix.setTargetValue(extra[global::dc]->load());
    dcFilter.set(3, extra[global::dcFrequency]->load(), .707, 0, sampleRate.load());
    monoMix.setTargetValue(extra[global::mono]->load());
    float balance = extra[global::balance]->load();
    leftBalance.setTargetValue(1 - std::max(0.f, balance));
    rightBalance.setTargetValue(1 + std::min(0.f, balance));
    float peakIn = 0, peakOut = 0;
    double energyIn = 0, energyOut = 0;
    auto epoch = resetCounter.load();
    if (epoch != processedReset)
    {
        for (auto &rt : runtimes)
        {
            for (auto &dsp : rt.dsp)
                dsp.reset();
            for (auto *bank : rt.active)
                if (bank)
                {
                    bank->reset();
                    bank->fadeRemaining = 0;
                }
        }
        for (auto &channel : detectorHistory)
            std::fill(std::begin(channel), std::end(channel), 0.f);
        dcFilter.reset();
        graphFade.active = false;
        processedReset = epoch;
        applyGraph(desired, desiredQuality);
        changing = false;
        graphGain.setCurrentAndTargetValue(0);
        graphGain.setTargetValue(1);
    }
    for (int offset = 0; offset < count; offset += chunkSize)
    {
        if (changing && graphGain.getCurrentValue() <= 0)
        {
            applyGraph(desired, desiredQuality);
            changing = false;
            graphGain.setTargetValue(1);
            configurationPending = desiredGraph != appliedGraph || requestedQuality != appliedQuality.load();
        }
        int n = std::min(chunkSize, count - offset);
        scratch.setSize(2, n, false, false, true);
        detector.setSize(2, n, false, false, true);
        for (int j = 0; j < n; ++j)
        {
            float g = inputGain.getNextValue(), dcAmount = dcMix.getNextValue();
            float left = b.getSample(0, offset + j), right = b.getSample(inputs > 1 ? 1 : 0, offset + j);
            if (!withinAudioNumericalRange(left))
                left = 0;
            if (!withinAudioNumericalRange(right))
                right = 0;
            bypassHistory[0][bypassWrite] = left;
            bypassHistory[1][bypassWrite] = right;
            if (resumeFromHostBypass)
            {
                const int delay = std::clamp(getLatencySamples(), 0, bypassHistorySize - 1);
                const int read = (bypassWrite - delay + bypassHistorySize) % bypassHistorySize;
                for (int c = 0; c < 2; ++c)
                    bypassDry.setSample(c, j, bypassHistory[c][read]);
            }
            bypassWrite = (bypassWrite + 1) % bypassHistorySize;
            float mapped[2] = {left * inputMatrix[0].getNextValue() + right * inputMatrix[1].getNextValue(),
                               left * inputMatrix[2].getNextValue() + right * inputMatrix[3].getNextValue()};
            for (int c = 0; c < 2; ++c)
            {
                float x = mapped[c] * g;
                if (!withinAudioNumericalRange(x))
                    x = 0;
                x += dcAmount * (dcFilter.tick(x, c) - x);
                if (!withinAudioNumericalRange(x))
                {
                    dcFilter.reset();
                    x = 0;
                }
                scratch.setSample(c, j, x);
                detector.setSample(c, j, x);
                detectorHistory[c][detectorWrite] = x;
                peakIn = std::max(peakIn, std::abs(x));
                energyIn += x * x;
            }
            detectorWrite = (detectorWrite + 1) % detectorHistorySize;
            if (++decimate >= 4)
            {
                decimate = 0;
                int a, bn, c, d;
                tunerFifo.prepareToWrite(1, a, bn, c, d);
                if (bn)
                {
                    tunerData[a] = (scratch.getSample(0, j) + scratch.getSample(1, j)) * .5f;
                    tunerFifo.finishedWrite(1);
                }
            }
        }
        serviceIRs();
        renderGraph(n, bpm);
        configurationPending =
            graphFade.active || requestedGraph() != appliedGraph || requestedQuality != appliedQuality.load();
        for (int j = 0; j < n; ++j)
        {
            const float transitionGain = graphGain.getNextValue();
            float g = outputGain.getNextValue() * transitionGain;
            float mono = monoMix.getNextValue(),
                  mid = (scratch.getSample(0, j) + scratch.getSample(1, j)) * .5f;
            float balances[2] = {leftBalance.getNextValue(), rightBalance.getNextValue()};
            for (int c = 0; c < b.getNumChannels(); ++c)
            {
                float x = (scratch.getSample(c, j) * (1 - mono) + mid * mono) * g * balances[c];
                if (resumeFromHostBypass)
                    x += bypassDry.getSample(c, j) * (1 - transitionGain);
                if (!withinAudioNumericalRange(x))
                    x = 0;
                b.setSample(c, offset + j, x);
                peakOut = std::max(peakOut, std::abs(x));
                energyOut += x * x;
            }
            if (transitionGain == 1)
                resumeFromHostBypass = false;
        }
    }
    transitionActive = graphFade.active;
    float rmsDecay = (float)std::exp(-count / (sampleRate.load() * .3));
    inputRms =
        inputRms.load() * rmsDecay + (float)std::sqrt(energyIn / std::max(1, count * 2)) * (1 - rmsDecay);
    outputRms = outputRms.load() * rmsDecay +
                (float)std::sqrt(energyOut / std::max(1, count * b.getNumChannels())) * (1 - rmsDecay);
    if (clearMeters.exchange(false))
    {
        inputPeak = outputPeak = 0;
        inputPeakRemaining = outputPeakRemaining = inputClipRemaining = outputClipRemaining = 0;
    }
    const int peakDuration = (int)(extra[global::peakHold]->load() * .001 * sampleRate.load());
    const int clipDuration = (int)(extra[global::clipHold]->load() * .001 * sampleRate.load());
    auto updatePeak = [&](std::atomic<float> &meter, float peak, int &remaining)
    {
        if (peak >= meter.load())
        {
            meter = peak;
            remaining = peakDuration;
        }
        else if (remaining > 0)
            remaining = std::max(0, remaining - count);
        else
            meter = std::max(peak, meter.load() * (float)std::exp(-count / (sampleRate.load() * .3)));
    };
    updatePeak(inputPeak, peakIn, inputPeakRemaining);
    updatePeak(outputPeak, peakOut, outputPeakRemaining);
    inputClipRemaining = peakIn >= 1 ? clipDuration : std::max(0, inputClipRemaining - count);
    outputClipRemaining = peakOut >= 1 ? clipDuration : std::max(0, outputClipRemaining - count);
    inputClip = inputClipRemaining > 0;
    outputClip = outputClipRemaining > 0;
    double elapsed = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
    cpuPercent = (float)(elapsed * sampleRate.load() / std::max(1, count) * 100);
}
juce::String UGCProcessor::loadIR(int s, int which, const juce::File &file)
{
    if (!juce::isPositiveAndBelow(s, slots) || kind(s) != Kind::ir || !juce::isPositiveAndBelow(which, 2))
        return "Select an IR slot first.";
    if (file.getSize() > 32 * 1024 * 1024)
        return "WAV exceeds 32 MB.";
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader(
        format.createReaderFor(file.createInputStream().release(), true));
    if (!reader)
        return "Cannot read this WAV file.";
    if (reader->lengthInSamples <= 0 || reader->numChannels > 2 || reader->sampleRate <= 0 ||
        reader->lengthInSamples / reader->sampleRate > 10.0)
        return "Use a mono/stereo WAV up to 10 seconds.";
    juce::MemoryBlock data;
    if (!file.loadFileAsData(data))
        return "Could not read WAV.";
    {
        juce::ScopedLock lock(metadata);
        size_t total = data.getSize();
        for (int slot = 0; slot < slots; ++slot)
            for (int w = 0; w < 2; ++w)
                if (slot != s || w != which)
                    total += assets[slot][w].bytes.getSize();
        if (total > 64 * 1024 * 1024)
            return "Embedded IR and NAM budget is 64 MB per chain.";
        if (kind(s) != Kind::ir)
            return "The rig changed. Select the IR pedal again.";
        assets[s][which] = {std::move(data), file.getFileName(), {}};
        ++revision[s];
        message = "Preparing IR...";
    }
    notify();
    return {};
}
juce::String UGCProcessor::irDetails(int s, int w) const
{
    juce::MemoryBlock data;
    juce::String filename;
    {
        juce::ScopedLock lock(metadata);
        data = assets[s][w].bytes;
        filename = assets[s][w].filename;
    }
    if (data.isEmpty())
        return "No IR loaded";
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatReader> reader(
        format.createReaderFor(new juce::MemoryInputStream(data, false), true));
    if (!reader)
        return filename;
    return filename + " / " + juce::String(reader->sampleRate / 1000, 1) + " kHz / " +
           juce::String(reader->numChannels) + " ch / " +
           juce::String(reader->lengthInSamples / reader->sampleRate, 3) + " s / effective " +
           juce::String(irEffective[s][w].load(), 1) + " ms / " +
           (irEfficient[s].load() ? "Non-uniform, 0 latency" : "Uniform, 0 latency");
}
void UGCProcessor::clearIR(int s, int w)
{
    juce::ScopedLock lock(metadata);
    if (kind(s) != Kind::ir) return;
    assets[s][w] = {};
    ++revision[s];
    notify();
}
juce::String UGCProcessor::irName(int s, int w) const
{
    juce::ScopedLock lock(metadata);
    return assets[s][w].filename;
}
juce::String UGCProcessor::status() const
{
    juce::ScopedLock lock(metadata);
    return message;
}
void UGCProcessor::buildIRs()
{
    for (int s = 0; s < slots && !threadShouldExit(); ++s)
    {
        if (kind(s) == Kind::nam)
        {
            buildNAM(s);
            continue;
        }
        if (runtimes[s].spare.load())
            delete runtimes[s].spare.exchange(nullptr);
        if (kind(s) != Kind::ir)
            continue;
        std::array<float, 23> p{};
        for (size_t z = 0; z < p.size(); ++z)
            p[z] = runtimes[s].params[(int)Kind::ir][z]->load();
        juce::String signature;
        {
            juce::ScopedLock lock(metadata);
            signature = juce::String(revision[s]);
        }
        for (int z = 5; z <= 10; ++z)
            signature += "/" + juce::String(p[z], 4);
        for (int z = 20; z <= 22; ++z)
            signature += "/" + juce::String(p[z], 4);
        if (signature == signatures[s])
            continue;
        std::array<Asset, 2> copy;
        {
            juce::ScopedLock lock(metadata);
            copy = assets[s];
        }
        std::array<std::unique_ptr<IRBank>, 2> ready;
        bool failed = false;
        for (int lane = 0; lane < 2 && !failed; ++lane)
        {
            auto bank = std::make_unique<IRBank>(p[22] > .5f, s * 64);
            double rate = sampleRate.load();
            bank->sampleRate = rate;
            for (int w = 0; w < 2; ++w)
            {
                if (copy[w].bytes.isEmpty())
                    continue;
                juce::WavAudioFormat format;
                std::unique_ptr<juce::AudioFormatReader> r(
                    format.createReaderFor(new juce::MemoryInputStream(copy[w].bytes, false), true));
                if (!r)
                {
                    failed = true;
                    break;
                }
                int64_t begin = (int64_t)(p[7] * r->sampleRate * .001),
                        len = std::min(r->lengthInSamples - begin, (int64_t)(p[8] * r->sampleRate * .001));
                if (len <= 0)
                {
                    failed = true;
                    break;
                }
                int delay = (int)(p[5 + w] * r->sampleRate * .001);
                juce::AudioBuffer<float> buffer((int)r->numChannels, (int)len + delay);
                buffer.clear();
                r->read(&buffer, delay, (int)len, begin, true, true);
                if (p[21] > .5f && buffer.getNumChannels() == 2)
                {
                    for (int j = 0; j < buffer.getNumSamples(); ++j)
                    {
                        const float l = buffer.getSample(0, j), r = buffer.getSample(1, j);
                        switch ((int)p[21])
                        {
                        case 1:
                            buffer.setSample(0, j, (l + r) * .5f);
                            buffer.setSample(1, j, (l + r) * .5f);
                            break;
                        case 2:
                            buffer.setSample(1, j, l);
                            break;
                        case 3:
                            buffer.setSample(0, j, r);
                            break;
                        case 4:
                            buffer.setSample(0, j, r);
                            buffer.setSample(1, j, l);
                            break;
                        }
                    }
                }
                if (p[10] > .5f)
                {
                    float peak = 0;
                    for (int c = 0; c < buffer.getNumChannels(); ++c)
                        peak = std::max(peak, buffer.getMagnitude(c, 0, buffer.getNumSamples()));
                    if (peak > 1.e-8f)
                        buffer.applyGain(1 / peak);
                }
                int fade = std::min((int)len, (int)(p[9] * r->sampleRate * .001));
                if (fade > 0)
                    for (int c = 0; c < buffer.getNumChannels(); ++c)
                        buffer.applyGainRamp(c, buffer.getNumSamples() - fade, fade, 1, 0);
                int fadeIn = std::min((int)len, (int)(p[20] * r->sampleRate * .001));
                if (fadeIn > 0)
                    for (int c = 0; c < buffer.getNumChannels(); ++c)
                        buffer.applyGainRamp(c, delay, fadeIn, 0, 1);
                bank->effectiveMs[w] = (float)(buffer.getNumSamples() / r->sampleRate * 1000);
                bank->efficient = p[22] > .5f;
                auto &conv = w == 0 ? bank->a : bank->b;
                conv.loadImpulseResponse(
                    std::move(buffer), r->sampleRate, juce::dsp::Convolution::Stereo::yes,
                    juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
                conv.prepare({rate, chunkSize, 2});
                if (w == 0)
                    bank->hasA = true;
                else
                    bank->hasB = true;
            }
            ready[lane] = std::move(bank);
        }
        juce::String latest;
        {
            juce::ScopedLock lock(metadata);
            latest = juce::String(revision[s]);
        }
        for (int z = 5; z <= 10; ++z)
            latest += "/" + juce::String(runtimes[s].params[(int)Kind::ir][z]->load(), 4);
        for (int z = 20; z <= 22; ++z)
            latest += "/" + juce::String(runtimes[s].params[(int)Kind::ir][z]->load(), 4);
        if (latest != signature || kind(s) != Kind::ir)
            continue;
        signatures[s] = signature;
        if (failed)
        {
            juce::ScopedLock lock(metadata);
            message = "IR trim is outside the file, or WAV is invalid. Previous IR retained.";
            continue;
        }
        // Publish complete pairs; replaced pending/retired banks are freed only on this worker.
        for (int lane = 0; lane < 2; ++lane)
            delete runtimes[s].pending[lane].exchange(ready[lane].release());
        {
            juce::ScopedLock lock(metadata);
            message = "IR ready";
        }
    }
}
void UGCProcessor::analysePitch(const float *x, int n, double rate)
{
    float power = 0;
    for (int i = 0; i < n; ++i)
        power += x[i] * x[i];
    if (power / n < std::pow(10.f, extra[global::sensitivity]->load() * .1f))
    {
        tunerHz = 0;
        return;
    }
    int maxLag = std::min(n / 2, (int)(rate / extra[global::minimum]->load())),
        minLag = std::max(2, (int)(rate / extra[global::maximum]->load()));
    std::vector<double> diff((size_t)maxLag + 2);
    double sum = 0;
    int picked = 0;
    for (int lag = 1; lag <= maxLag; ++lag)
    {
        double d = 0;
        for (int i = 0; i < n - maxLag; ++i)
        {
            double v = x[i] - x[i + lag];
            d += v * v;
        }
        sum += d;
        diff[(size_t)lag] = sum > 0 ? d * lag / sum : 1;
    }
    for (int lag = minLag; lag < maxLag - 1; ++lag)
        if (diff[(size_t)lag] < .15)
        {
            while (lag + 1 < maxLag && diff[(size_t)lag + 1] < diff[(size_t)lag])
                ++lag;
            picked = lag;
            break;
        }
    if (picked == 0)
    {
        tunerHz = 0;
        return;
    }
    double left = diff[(size_t)picked - 1], mid = diff[(size_t)picked], right = diff[(size_t)picked + 1],
           den = left - 2 * mid + right;
    double correction = std::abs(den) > 1.e-12 ? .5 * (left - right) / den : 0;
    tunerHz = (float)(rate / (picked + std::clamp(correction, -.5, .5)));
}
void UGCProcessor::run()
{
    std::array<float, 2048> samples{};
    int filled = 0, fftFilled = 0;
    std::array<float, 4096> fftData{}, fftInput{};
    juce::dsp::FFT fft(11);
    juce::dsp::WindowingFunction<float> window(2048, juce::dsp::WindowingFunction<float>::hann);
    while (!threadShouldExit())
    {
        int a, b, c, d;
        garbageFifo.prepareToRead(128, a, b, c, d);
        for (int i = 0; i < b; ++i)
            delete garbage[a + i];
        for (int i = 0; i < d; ++i)
            delete garbage[c + i];
        garbageFifo.finishedRead(b + d);
        tunerFifo.prepareToRead(2048 - filled, a, b, c, d);
        for (int i = 0; i < b; ++i)
            samples[(size_t)filled++] = tunerData[a + i];
        for (int i = 0; i < d; ++i)
            samples[(size_t)filled++] = tunerData[c + i];
        tunerFifo.finishedRead(b + d);
        if (filled == 2048)
        {
            analysePitch(samples.data(), 2048, sampleRate.load() / 4);
            filled = 0;
        }
        spectrumFifo.prepareToRead(2048 - fftFilled, a, b, c, d);
        for (int i = 0; i < b + d; ++i)
        {
            int index = i < b ? a + i : c + i - b;
            fftInput[(size_t)fftFilled] = inputSpectrumData[index];
            fftData[(size_t)fftFilled++] = spectrumData[index];
        }
        spectrumFifo.finishedRead(b + d);
        if (fftFilled == 2048)
        {
            window.multiplyWithWindowingTable(fftData.data(), 2048);
            fft.performFrequencyOnlyForwardTransform(fftData.data());
            window.multiplyWithWindowingTable(fftInput.data(), 2048);
            fft.performFrequencyOnlyForwardTransform(fftInput.data());
            int selected = analysedSlot.load();
            float average = selected >= 0 ? runtimes[selected].params[(int)Kind::eq][52]->load() : 100;
            float weight = average > 0 ? (float)std::exp(-2048 / (sampleRate.load() * average * .001)) : 0;
            for (int bin = 0; bin < 96; ++bin)
            {
                double hz = 20 * std::pow(1000., bin / 95.);
                int index = juce::jlimit(1, 1023, (int)std::round(hz * 2048 / sampleRate.load()));
                float db = juce::Decibels::gainToDecibels(fftData[(size_t)index] / 1024, -120.f);
                spectrum[bin] = weight * spectrum[bin].load() + (1 - weight) * db;
                float inputDb = juce::Decibels::gainToDecibels(fftInput[(size_t)index] / 1024, -120.f);
                inputSpectrum[bin] = weight * inputSpectrum[bin].load() + (1 - weight) * inputDb;
            }
            fftFilled = 0;
        }
        else if (analysedSlot.load() < 0)
        {
            for (auto &bin : spectrum)
                bin = -120;
            for (auto &bin : inputSpectrum)
                bin = -120;
        }
        if (reportedLatency.load() != renderedLatency.load())
            triggerAsyncUpdate();
        buildIRs();
        wait(20);
    }
}
juce::AudioProcessorEditor *UGCProcessor::createEditor()
{
    return new UGCEditor(*this);
}
juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter()
{
    return new UGCProcessor();
}
