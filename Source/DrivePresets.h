#pragma once
#include <array>
#include <initializer_list>

namespace ugc
{
struct DrivePreset
{
    struct Setting
    {
        const char *key;
        float value;
    };
    const char *name;
    std::array<float, 9> curve;
    float mix, outputDb;
    std::initializer_list<Setting> settings;
};

// Factory IDs 3–8. Each recipe starts from Reset controls. The curve is shared
// by stages set to Custom; later stages can use their own built-in shapes.
inline constexpr int firstPedalPreset = 3;
inline constexpr DrivePreset pedalPresets[] = {
    {"Gold Parallel (Klon Centaur)",
     {-0.52195f, -0.5005f, -0.45086f, -0.28513f, 0, 0.28513f, 0.45086f, 0.5005f, 0.52195f},
     0.5385f,
     2.109f,
     {{"s0_drive", 8.529f},
      {"pre_bass", -1.5f},
      {"headroom", 2},
      {"touch", 2},
      {"s0_positive", 1.03249f},
      {"s0_negative", 0.96751f},
      {"s0_level", -10.2385f},
      {"pre_mid", 11.632f},
      {"pre_midfreq", 1044.3133f},
      {"pre_midq", 0.3522f},
      {"post_mid", 2.7691f},
      {"post_midfreq", 856.4128f},
      {"post_midq", 2.7896f},
      {"postlp", 4560.0174f},
      {"harm_amount", 0.16f},
      {"harm_even", 0.07687f},
      {"harm_odd", 0.98306f},
      {"harm_grain", 0},
      {"harm_drive", 0}}},
    {"Mid Focus (Ibanez TS808)",
     {-0.26874f, -0.25521f, -0.23376f, -0.18497f, 0, 0.18497f, 0.23376f, 0.25521f, 0.26874f},
     0.6105f,
     -0.44f,
     {{"s0_drive", 17.0998f},
      {"s0_level", -11.9524f},
      {"pre_bass", -5},
      {"bassfreq", 243.7499f},
      {"pre_mid", 7.4521f},
      {"pre_midfreq", 1286.3369f},
      {"pre_midq", 0.4858f},
      {"postlp", 3905.2224f},
      {"clean_lp", 14999.7795f},
      {"post_mid", 8.5583f},
      {"post_midfreq", 250},
      {"post_midq", 0.2f}}},
    {"Filter Grain (Pro Co RAT)",
     {-0.48f, -0.476f, -0.448f, -0.249f, 0, 0.249f, 0.448f, 0.476f, 0.48f},
     1,
     -7.81f,
     {{"s0_drive", 33},
      {"s0_level", -8},
      {"s0_lp", 11500},
      {"pre_bass", -13},
      {"bassfreq", 340},
      {"pre_mid", 5},
      {"pre_midfreq", 1850},
      {"pre_midq", 0.56f},
      {"edge_smooth", 0.22f},
      {"edge_time", 0.055f},
      {"postlp", 3000}}},
    {"Wide Crunch (MXR Super Badass Distortion)",
     {-0.547f, -0.531f, -0.444f, -0.244f, 0, 0.246f, 0.455f, 0.548f, 0.577f},
     1,
     -6.81f,
     {{"stages", 2},
      {"s0_drive", 19},
      {"s0_level", -7},
      {"s0_hp", 62},
      {"s1_drive", 12},
      {"s1_shape", 1},
      {"s1_level", -7},
      {"pre_bass", -4},
      {"bassfreq", 160},
      {"midfreq", 780},
      {"treblefreq", 3100},
      {"postlp", 7600}}},
    {"Cascade Lead (Soldano SLO Pedal)",
     {-0.498f, -0.484f, -0.402f, -0.23f, 0, 0.251f, 0.466f, 0.617f, 0.689f},
     1,
     -9.51f,
     {{"stages", 3},
      {"s0_drive", 19},
      {"s0_level", -8},
      {"s0_hp", 100},
      {"s1_drive", 17},
      {"s1_shape", 0},
      {"s1_bias", 0.028f},
      {"s1_level", -7},
      {"s1_hp", 78},
      {"s1_lp", 7100},
      {"s2_drive", 11},
      {"s2_shape", 1},
      {"s2_level", -6},
      {"pre_bass", -7},
      {"bassfreq", 195},
      {"mid", 2.2f},
      {"midfreq", 900},
      {"treblefreq", 3250},
      {"postlp", 6800}}},
    {"Sculpt Metal (BOSS MT-2 Metal Zone)",
     {-0.39f, -0.386f, -0.361f, -0.234f, 0, 0.234f, 0.361f, 0.386f, 0.39f},
     1,
     -12.58f,
     {{"stages", 2},     {"s0_drive", 22}, {"s0_level", -8},      {"s0_hp", 75},       {"s0_lp", 6200},
      {"s1_drive", 22},  {"s1_shape", 3},  {"s1_hard", 1.3f},     {"s1_level", -8},    {"pre_bass", -11},
      {"bassfreq", 145}, {"pre_mid", 9},   {"pre_midfreq", 1050}, {"pre_midq", 0.95f}, {"mid", -3},
      {"midfreq", 830},  {"midq", 1.25f},  {"treblefreq", 3600},  {"treble", 1.8f},    {"postlp", 7200}}},
};
} // namespace ugc
