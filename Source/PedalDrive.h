#pragma once
#include "DrivePresets.h"
#include "Parameters.h"
#include <array>

// DSP parameter indices in the append-only Drive layout. Mix is a slot-level parameter.
namespace ugc::pedalDrive
{
constexpr int mix = -1, stage1 = 10, level1 = 17, stage1LP = 19, stage2 = 20, stage2HP = 28, stage3 = 30,
              outputLP = 9, preBass = 71, preMid = 72, preTreble = 73, preFreq = 74, postBass = 76,
              postMid = 77, headroom = 82 + character::headroom;
constexpr int profileIndex = 82 + character::count, driveIndex = profileIndex + 1;
struct Track
{
    int target;
    // Offsets from the manually editable base at knob positions 0, 2.5, 7.5, 10.
    // At 5 every offset is exactly zero.
    float low, lowerMid, upperMid, high;
    float offset(float knob) const
    {
        const float points[]{low, lowerMid, 0, upperMid, high};
        const float position = std::clamp(knob, 0.f, 10.f) * .4f;
        const int i = std::min(3, static_cast<int>(position));
        return points[i] + (position - i) * (points[i + 1] - points[i]);
    }
    float applied(float base, float knob, Kind kind = Kind::drive) const
    {
        const float change = offset(knob);
        if (change == 0)
            return base;
        if (target == mix)
        {
            // Scale the wet:dry ratio around the calibrated Klon mix. Fully dry
            // and fully wet remain available at every pedal position.
            constexpr float centre = pedalPresets[0].mix;
            const float wet = (centre + change) * (1 - centre) * base;
            const float dry = (1 - centre - change) * centre * (1 - base);
            return wet / (wet + dry);
        }
        const auto &range = specs(kind)[target];
        return std::clamp(base + change, range.lo, range.hi);
    }
};
struct Profile
{
    const char *name;
    std::initializer_list<Track> tracks;
};
// Factory slots 3..11 map to profile choices 1..9. These are effective parameter changes;
// the automation and preset values of the component controls remain their editable bases.
inline constexpr std::initializer_list<Track> ojd{{stage1, -9.02f, -5, 5.11f, 5.48f},
                                                  {headroom, 0, 0, 0, -5.47f},
                                                  {level1, 0, 0, 0, 5.47f},
                                                  {preMid, -6.9f, -2.89f, 2.89f, 5.26f},
                                                  {preFreq, 157, 204, -355, -791},
                                                  {preBass, 4.35f, 1.45f, 1.43f, 4.59f},
                                                  {preTreble, 3.19f, 1.7f, -2.18f, -7.12f},
                                                  {postBass, -3.69f, -1.845f, 1.845f, 3.69f}};
inline constexpr Profile profiles[]{
    {"Manual", {}},
    {"Klon Centaur",
     {{stage1, -18.52f, -3.48f, 3.50f, 9.59f},
      {mix, -.108f, -.052f, .037f, .115f},
      {preMid, 2.47f, .41f, -.28f, -.41f},
      {outputLP, 2444, 181, -82, -1818},
      {postMid, .09f, -.05f, -.39f, -.72f},
      {level1, 5.19f, .03f, .35f, -.23f}}},
    {"Ibanez TS808",
     {{stage1, -5.46f, -1.46f, 6.81f, 8.84f},
      {preBass, .57f, -1.08f, 1.57f, 2.14f},
      {preMid, 1.01f, -.34f, -1.31f, -1.76f},
      {outputLP, 126, -38, -93, -146}}},
    {"Pro Co RAT",
     {{stage1, -29, -12, 2, 3},
      {preBass, 8, 4, -2, -4},
      {preMid, -4, -2, 1.5f, 3},
      {stage1LP, 7000, 3600, -3400, -6000}}},
    {"MXR Super Badass", {{stage1, -17, -8, 5, 10}, {stage2, -9, -5, 3, 6}, {preBass, 3, 1, -1, -2}}},
    {"Soldano SLO",
     {{stage1, -17, -8, 5, 9}, {stage2, -8, -4, 3, 5}, {stage3, -5, -2, 2, 3}, {stage2HP, -30, -15, 12, 24}}},
    {"BOSS MT-2", {{stage1, -10, -5, 3, 5}, {stage2, -18, -9, 5, 9}, {preMid, -3, -1.5f, 1, 2}}},
    {"Open Crunch (OCD)",
     {{stage1, -16, -8, 6, 11}, {preMid, -3, -1.5f, 2, 4}, {postBass, -3, -1.5f, 1.5f, 3}}},
    {"Schrammel OJD LP", ojd},
    {"Schrammel OJD HP", ojd}};
inline const Profile &profile(float index)
{
    return profiles[std::clamp(static_cast<int>(index), 0, static_cast<int>(std::size(profiles)) - 1)];
}
} // namespace ugc::pedalDrive
