#include "Processor.h"
using namespace ugc;
juce::String UGCProcessor::tunerText(double elapsed)
{
    const double hz = tunerHz.load(), reference = state.getRawParameterValue("reference")->load();
    if (hz <= 0)
    {
        displayedNote = -1000;
        return "TUNER / --";
    }
    const double note = 69 + 12 * std::log2(hz / reference);
    if (displayedNote < -100 || std::abs(displayedNote - note) > 1)
        displayedNote = note;
    else
        displayedNote =
            note + (displayedNote - note) * std::exp(-elapsed / (extra[global::response]->load() * .001));
    int target = (int)std::round(displayedNote), string = -1;
    if (extra[global::tunerMode]->load() > .5f)
    {
        static const int tunings[6][8] = {{64, 59, 55, 50, 45, 40, 35, 30}, {64, 59, 55, 50, 45, 38, 33, 28},
                                          {63, 58, 54, 49, 44, 39, 34, 29}, {62, 57, 53, 48, 43, 36, 31, 26},
                                          {62, 57, 55, 50, 45, 38, 35, 30}, {62, 59, 55, 50, 43, 38, 35, 30}};
        int preset = std::clamp((int)extra[global::tuning]->load(), 0, 6);
        double nearest = 10000;
        for (int s = 0; s < (int)extra[global::strings]->load(); ++s)
        {
            int n = preset == 6 ? (int)extra[global::firstNote + s]->load() : tunings[preset][s];
            double distance = std::abs(displayedNote - n);
            if (distance < nearest)
            {
                nearest = distance;
                target = n;
                string = s;
            }
        }
    }
    return (string >= 0 ? "S" + juce::String(string + 1) + " " : "") + noteName(target) + " " +
           juce::String((displayedNote - target) * 100, 1) + " c" +
           (extra[global::showHz]->load() > .5f ? " / " + juce::String(hz, 1) + " Hz" : "");
}
