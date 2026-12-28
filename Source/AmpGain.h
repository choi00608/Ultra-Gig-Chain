#pragma once
#include "PedalDrive.h"

namespace ugc::ampGain
{
constexpr int profileIndex = 100 + character::count, gainIndex = profileIndex + 1;
constexpr int first = 10, second = 20, third = 30, fourth = 40, master = 60, bright = 89, tight = 87;
constexpr int harmonics = 100 + character::amount, sag = 100 + character::sag;
// Effective offsets at Gain 0, 2.5, 7.5 and 10, relative to the editable centre tone.
inline constexpr pedalDrive::Profile profiles[]{
    {"Manual", {}},
    {"Fender '65 Deluxe Reverb",
     {{harmonics, -.08f, -.064f, 0, 0},
      {first, -13, -6, 6, 13},
      {bright, 3, 1, -1, -2},
      {master, 0, 0, 2, 5},
      {sag, -.7f, -.4f, .8f, 2}}},
    {"Fender '57 Custom Deluxe",
     {{harmonics, -.22f, -.18f, 0, 0},
      {first, -18, -8, 5, 9},
      {second, -4, -2, 2, 4},
      {master, -4, -2, 3, 6},
      {sag, -4, -2, 2, 4}}},
    {"Marshall JCM800 2203",
     {{harmonics, -.22f, -.18f, 0, 0},
      {first, -22, -9, 6, 12},
      {second, -6, -3, 2, 3},
      {bright, 5, 2, -1, -2},
      {tight, 2, 1, -1, -2}}},
    {"VOX AC30 Top Boost",
     {{harmonics, -.22f, -.18f, 0, 0},
      {first, -16, -7, 6, 11},
      {bright, 3, 1, -1, -3},
      {master, -3, -1, 2, 5},
      {sag, -1, -.5f, 1, 2}}},
    {"Soldano SLO-100",
     {{harmonics, -.22f, -.18f, 0, 0},
      {first, -22, -9, 5, 10},
      {second, -7, -3, 3, 5},
      {third, -4, -2, 1, 3},
      {tight, 3, 1, -1, -3}}},
    {"MESA Dual Rectifier",
     {{harmonics, -.22f, -.18f, 0, 0},
      {first, -23, -10, 5, 10},
      {second, -8, -3, 2, 4},
      {third, -6, -2, 2, 4},
      {fourth, -3, -1, 1, 2},
      {tight, 4, 2, -2, -4}}}
};
inline const pedalDrive::Profile &profile(float index)
{
    return profiles[std::clamp(static_cast<int>(index), 0, static_cast<int>(std::size(profiles)) - 1)];
}
} // namespace ugc::ampGain
