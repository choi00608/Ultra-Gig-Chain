#include "Processor.h"
using namespace ugc;
#include "FactoryRigs.h"

namespace
{
void legacyRig(UGCProcessor &rig, int index)
{
    auto set = [&](int slot, Kind kind, const char *key, float value)
    { rig.setValue(id(slot, kind, key), value); };
    rig.factoryModule(0, 0);
    rig.factoryModule(1, 0);
    set(1, Kind::compressor, "threshold", -18);
    set(1, Kind::compressor, "makeup", 1);
    if (index == 0 || index == 3)
    {
        rig.factoryModule(3, 0);
        set(3, Kind::amp, "s0_level", 0);
        set(3, Kind::amp, "master", 0);
        set(3, Kind::amp, "harm_amount", .05f);
        set(3, Kind::amp, "touch", 2);
        rig.setValue(commonId(3, "output"), 0);
    }
    else
        rig.factoryModule(3, index == 1 ? 9 : 7);
    set(4, Kind::cabinet, "lp", index == 0 || index == 3 ? 8500 : 6500);
    set(4, Kind::cabinet, "resgain", 1);
    rig.setValue(commonId(7, "enabled"), 1);
    set(7, Kind::reverb, "reverb_type", space::classic);
    set(7, Kind::reverb, "algorithm", index == 3 ? 2 : 1);
    set(7, Kind::reverb, "decay", index == 3 ? 5.f : 1.2f);
    rig.setValue(commonId(7, "mix"), index == 3 ? .3f : .1f);
    if (index == 3)
    {
        rig.setValue(commonId(5, "enabled"), 1);
        rig.setValue(commonId(5, "mix"), .2f);
        set(5, Kind::chorus, "rate", .3f);
        set(5, Kind::chorus, "depth", 3);
        set(5, Kind::chorus, "rate_spread", .15f);
        rig.setValue(commonId(6, "enabled"), 1);
        rig.setValue(commonId(6, "mix"), .25f);
        set(6, Kind::delay, "dry", .75f);
        set(6, Kind::delay, "mode", 2);
        set(6, Kind::delay, "time", 450);
        set(6, Kind::delay, "feedback", .45f);
        set(6, Kind::delay, "duck_mode", 1);
        set(6, Kind::delay, "duck", .35f);
    }
}

// Keep every pedal in its usual automation slot. New gear is inserted in signal order.
struct Builder
{
    UGCProcessor &p;
    enum Amp { deluxe = 10, tweed, jcm, ac30, slo, rectifier };
    enum Cabinet { c12k = 3, alnico, orange, greenback, marshall, mesa };
    enum Pre { neve = 3, api, tube, grace };
    enum Drive { klon = 3, ts, rat, mxr, metalZone = 8, ocdLP = 10, ocdHP };
    enum Echo { digital = 3, analog, tape };

    void set(int s, const char *key, float value)
    {
        p.setValue(id(s, p.kind(s), key), value);
    }
    void voice(int s, int preset)
    {
        if (preset >= 0)
            p.factoryModule(s, preset);
        p.setValue(commonId(s, "enabled"), preset >= 0 ? 1 : 0);
    }
    void mix(int s, float amount) { p.setValue(commonId(s, "mix"), amount); }
    int insert(Kind k, int before, int preset)
    {
        const int s = p.add(k);
        jassert(s >= 0);
        p.placeBefore(s, before);
        voice(s, preset);
        return s;
    }
    void stack(Amp amp, float gain, Cabinet cab, Pre pre, int gate = 3, int comp = -1)
    {
        voice(0, gate);
        voice(1, comp);
        voice(3, amp);
        set(3, "amp_gain", gain);
        voice(4, cab);
        insert(Kind::preamp, 5, pre);
    }
    void mic(int type, float position, float angle, float distance)
    {
        set(4, "mic0_type", type);
        set(4, "mic0_position", position);
        set(4, "mic0_angle", angle);
        set(4, "mic0_distance", distance);
    }
    void drive(Drive pedal, float gain)
    {
        voice(2, pedal);
        set(2, "pedal_drive", gain);
    }
    void chorus(float rate, float depth, float wet)
    {
        p.setValue(commonId(5, "enabled"), 1);
        set(5, "rate", rate);
        set(5, "depth", depth);
        set(5, "rate_spread", .13f);
        mix(5, wet);
    }
    void echo(Echo colour, float ms, float feedback, float wet, float offset)
    {
        voice(6, colour);
        set(6, "time", ms);
        set(6, "offset", offset);
        set(6, "feedback", feedback);
        set(6, "duck_mode", 1);
        set(6, "duck", .25f);
        set(6, "level_mode", 0);
        mix(6, wet);
    }
    void room(space::Type type, float seconds, float wet)
    {
        voice(7, 2 + (int)type);
        set(7, "decay", seconds);
        mix(7, wet);
    }
    void build(int number)
    {
        switch (number)
        {
            case 4:
                stack(deluxe, 4, c12k, grace, 3, 6);
                set(1, "attack", .45f);
                set(1, "preserve", .16f);
                mix(1, .9f);
                mic(3, .22f, 12, 12);
                set(8, "headroom", -6);
                room(space::spring, 1.6f, .12f);
                break;
            case 5:
                stack(deluxe, 4.4f, c12k, api, 4, 3);
                set(1, "attack", .9f);
                mic(0, .35f, 16, 6);
                set(8, "headroom", 4);
                echo(analog, 93, .08f, .12f, 0);
                break;
            case 6:
                stack(deluxe, 2.8f, c12k, neve, 3, 10);
                mic(2, .63f, 32, 9);
                set(3, "treble", -3);
                set(4, "lp", 3850);
                room(space::room, .8f, .09f);
                break;
            case 7:
                stack(deluxe, 4, c12k, api, 4, 8);
                set(1, "attack", .55f);
                set(1, "preserve", .25f);
                mix(1, .91f);
                mic(1, .23f, 8, 8);
                set(8, "headroom", 2);
                insert(Kind::eq, 5, 1);
                break;
            case 8:
                stack(ac30, 3.3f, greenback, grace, 3, 6);
                set(1, "attack", 2);
                chorus(.42f, 3, .27f);
                room(space::plate, 2, .16f);
                break;
            case 9:
                stack(deluxe, 4, c12k, neve, 3, 7);
                set(1, "attack", 2.5f);
                set(1, "preserve", .35f);
                drive(klon, 1.2f);
                mic(2, .42f, 15, 11);
                room(space::chamber, 1.45f, .15f);
                break;
            case 10:
                stack(deluxe, 5.4f, c12k, grace, 5);
                drive(klon, 3.4f);
                room(space::room, .9f, .08f);
                break;
            case 11:
                stack(deluxe, 5, c12k, api, 5);
                drive(ts, 3.8f);
                mic(1, .38f, 15, 8);
                room(space::spring, 1.85f, .16f);
                break;
            case 12:
                stack(tweed, 4.3f, alnico, tube, 5);
                room(space::room, .85f, .1f);
                break;
            case 13:
                stack(ac30, 4.1f, greenback, grace, 4);
                room(space::chamber, 1.3f, .12f);
                break;
            case 14:
                stack(deluxe, 4.7f, c12k, neve, 5);
                drive(ocdLP, 2);
                p.setValue(commonId(2, "input"), -6);
                p.setValue(commonId(8, "output"), 4);
                mic(3, .5f, 21, 9);
                break;
            case 15:
                stack(jcm, 5.3f, marshall, neve, 6);
                room(space::room, .75f, .08f);
                break;
            case 16:
                stack(jcm, 4.1f, marshall, api, 6);
                drive(rat, 5.7f);
                set(4, "mic1_level", -7);
                break;
            case 17:
                stack(ac30, 3.8f, greenback, tube, 6);
                drive(rat, 4.3f);
                mic(0, .48f, 20, 6);
                room(space::spring, 1.5f, .2f);
                break;
            case 18:
                stack(jcm, 4.5f, marshall, api, 6);
                drive(ocdHP, 3.6f);
                set(3, "bass", -3);
                insert(Kind::eq, 5, 1);
                break;
            case 19:
                stack(jcm, 4.7f, orange, neve, 7);
                drive(mxr, 4.8f);
                set(4, "mic0_position", .43f);
                break;
            case 20:
                stack(rectifier, 4.3f, mesa, api, 8);
                drive(ts, 1.5f);
                set(4, "mic1_level", -5);
                break;
            case 21:
                stack(jcm, 6.4f, marshall, api, 8);
                drive(ts, 2.7f);
                set(3, "mid", 0);
                set(4, "mic1_level", -6);
                break;
            case 22:
                stack(rectifier, 5, mesa, api, 7);
                drive(ts, 1);
                insert(Kind::eq, 5, 1);
                set(insert(Kind::gate, 5, 8), "source", 1);
                break;
            case 23:
                stack(jcm, 4.2f, orange, neve, 7);
                drive(metalZone, 6.7f);
                set(insert(Kind::eq, 5, 3), "high_mid", 3.5f);
                break;
            case 24:
                stack(slo, 4.6f, mesa, neve, 5);
                drive(klon, 3);
                echo(analog, 365, .3f, .19f, 12);
                room(space::chamber, 1.8f, .1f);
                break;
            case 25:
                stack(jcm, 5.8f, marshall, api, 6);
                drive(ts, 4.1f);
                echo(digital, 320, .29f, .2f, 53);
                room(space::plate, 2.15f, .16f);
                break;
            case 26:
                stack(tweed, 4.8f, alnico, neve, 5, 4);
                drive(klon, 4.4f);
                echo(analog, 278, .24f, .15f, 17);
                break;
            case 27:
                stack(slo, 4.2f, mesa, api, 6);
                drive(ocdHP, 4);
                echo(digital, 415, .35f, .22f, 32);
                room(space::hall, 2.35f, .12f);
                break;
            case 28:
                stack(ac30, 2.1f, greenback, grace, 3, 6);
                chorus(.28f, 4.6f, .36f);
                echo(tape, 485, .44f, .27f, 65);
                room(space::hall, 5.6f, .33f);
                p.setValue(commonId(7, "output"), 4);
                break;
            case 29:
                stack(deluxe, 3, c12k, grace, 3, 10);
                set(8, "headroom", -6);
                echo(digital, 530, .39f, .25f, 78);
                mix(insert(Kind::reverbPlus, -1, 0), .39f);
                mix(insert(Kind::reverbPlus, -1, 2), .24f);
                break;
            case 30:
                stack(ac30, 3.6f, greenback, neve, 3, 6);
                mix(insert(Kind::reverbPlus, 2, 4), .43f);
                drive(rat, 5.1f);
                room(space::hall, 4.6f, .32f);
                break;
        }
    }
};

// Fixed output in dB by recall number. Measured with scripts/rig_di.py, no runtime matching.
constexpr float trim[] = {
    -1.25f, .71f, -.09f, 4.97f,                        // original four
    2.88f, 3.25f, 3.75f, 1.86f, 6.8f, 1.17f,           // clean
    -5.73f, -2.22f, 6.56f, 1.30f, 8.4f,                 // edge
    1.11f, 2.23f, 2.57f, 7.76f, -3.21f,                 // crunch
    2.76f, -.85f, 1.59f, -6.72f,                        // high gain
    3.38f, 1.82f, 5.95f, 7.66f,                         // lead
    9.46f, 10.5f, 4.4f};                                 // ambient
static_assert(std::size(trim) == rigs::count);
}

void UGCProcessor::factoryRig(int number)
{
    const int index = rigs::position(number);
    if (index < 0)
        return;
    UGCProcessor rig;
    rig.setValue("quality", 1);
    if (number < 4)
        legacyRig(rig, number);
    else
        Builder{rig}.build(number);
    rig.setValue("output", trim[number]);
    juce::MemoryBlock data;
    rig.getStateInformation(data);
    if (restoreState(data.getData(), (int)data.getSize()).wasOk())
    {
        juce::ScopedLock lock(metadata);
        rigOrigin = number;
        message = juce::String("Factory rig: ") + rigs::library[index].name;
    }
}
