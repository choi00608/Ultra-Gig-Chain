#pragma once
#include <iterator>

namespace ugc::rigs
{
struct Entry
{
    int number, group;
    const char *name, *description, *gear;
};
inline constexpr const char *groups[] = {
    "Clean", "Edge of Breakup", "Crunch & Rock", "High Gain & Metal", "Lead", "Ambient"
};
// Display order is independent of the four original recall numbers.
inline constexpr Entry library[] = {
    {0, 0, "Clean Studio", "Neutral studio clean", "Classic clean / Chamber"},
    {4, 0, "California Glass", "Bright open chords", "Keeley / Fender '65 / C12K / Grace m101"},
    {5, 0, "Nashville Twang", "Country snap", "Dyna Comp / Fender '65 / API / Slapback"},
    {6, 0, "Velvet Jazz", "Warm neck pickup", "LA-2A / Fender '65 / R-121 / Neve"},
    {7, 0, "Funk Machine", "Percussive rhythm", "Cali76 / Fender '65 / API / EQ"},
    {8, 0, "City Lights", "Chorus and plate", "Keeley / VOX AC30 / Greenback / Plate"},
    {9, 0, "Neo Soul", "Soft Klon chords", "Ego / Klon / Fender '65 / Neve / Chamber"},
    {10, 1, "Golden Touch", "Pick-sensitive Klon", "Klon / Fender '65 / Grace m101"},
    {11, 1, "Texas Blues", "TS808 and spring", "TS808 / Fender '65 / API / Spring"},
    {12, 1, "Tweed Soul", "Warm tweed breakup", "Fender '57 / Alnico / UA 610"},
    {13, 1, "British Chime", "AC30 jangle", "VOX AC30 / Greenback / Grace m101"},
    {14, 1, "Open Road", "Open OCD LP", "OCD LP / Fender '65 / Neve"},
    {1, 2, "Open Crunch", "Classic open rhythm", "Classic crunch / Chamber"},
    {15, 2, "British Stack", "JCM800 rhythm", "Marshall JCM800 / 1936 / Neve"},
    {16, 2, "Punk Riot", "RAT power chords", "RAT / Marshall JCM800 / 1936 / API"},
    {17, 2, "Indie Garage", "RAT and spring", "RAT / VOX AC30 / UA 610 / Spring"},
    {18, 2, "J-Rock Rhythm", "OCD HP articulation", "OCD HP / Marshall JCM800 / API / EQ"},
    {19, 2, "Modern Rock", "Super Badass crunch", "MXR Super Badass / JCM800 / PPC112"},
    {2, 3, "Cascade High Gain", "Cascaded saturation", "Cascaded amp / Chamber"},
    {20, 3, "Tight Metal", "TS808 and Rectifier", "TS808 / MESA Rectifier / V30 / API"},
    {21, 3, "Thrash Attack", "Fast British riffing", "TS808 / Marshall JCM800 / 1936 / API"},
    {22, 3, "Modern Chug", "Dual gate palm mutes", "TS808 / MESA Rectifier / EQ / Gate"},
    {23, 3, "Swedish Chainsaw", "Metal Zone grind", "Metal Zone / JCM800 / PPC112 / EQ"},
    {24, 4, "Singing Lead", "SLO and analog echo", "Klon / Soldano SLO-100 / Analog delay"},
    {25, 4, "Sunset Strip", "Stereo delay and plate", "TS808 / JCM800 / Digital delay / Plate"},
    {26, 4, "Fusion Drive", "Smooth tweed sustain", "Ross / Klon / Fender '57 / Analog delay"},
    {27, 4, "J-Rock Lead", "OCD HP and digital echo", "OCD HP / Soldano SLO-100 / Digital delay"},
    {3, 5, "Wide Space", "Wide classic wash", "Chorus / Ping-pong / Diffuse plate"},
    {28, 5, "Dream Pop", "Chorus and tape echo", "VOX AC30 / Chorus / Tape delay / Hall"},
    {29, 5, "Celestial", "Cloud into Shimmer", "LA-2A / Fender '65 / Cloud / Shimmer"},
    {30, 5, "Shoegaze Wall", "Reverse into RAT", "Reverse / RAT / VOX AC30 / Hall"}
};
inline constexpr int count = (int)std::size(library);
constexpr int position(int number)
{
    for (int i = 0; i < count; ++i)
        if (library[i].number == number)
            return i;
    return -1;
}
constexpr int step(int number, int delta)
{
    int i = position(number);
    if (i < 0)
        i = delta > 0 ? -1 : 0;
    return library[(i + delta + count) % count].number;
}
}
