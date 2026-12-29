#pragma once
#include "Parameters.h"
#include <juce_gui_extra/juce_gui_extra.h>
namespace ugc::ui
{
juce::Colour accent(Kind);
juce::String deviceName(Kind);
struct CabinetView
{
    int speakers = 1, microphones = 0;
    std::array<int, 2> types{};
    std::array<float, 2> angles{}, distances{5, 20}, positions{.25f, .65f};
};
void logo(juce::Graphics &, juce::Rectangle<float>);
void chassis(juce::Graphics &, juce::Rectangle<float>);
juce::Point<int> hardwareSize(Kind);
void hardware(juce::Graphics &, juce::Rectangle<float>, Kind, bool selected, bool enabled,
              const juce::String &, const CabinetView &, const std::array<float,6> &, int);
class Theme : public juce::LookAndFeel_V4
{
  public:
    Theme();
    void drawRotarySlider(juce::Graphics &, int, int, int, int, float, float, float, juce::Slider &) override;
    void drawLinearSlider(juce::Graphics &, int, int, int, int, float, float, float,
                          juce::Slider::SliderStyle, juce::Slider &) override;
    void drawScrollbar(juce::Graphics &, juce::ScrollBar &, int, int, int, int, bool, int, int, bool, bool) override;
    void drawButtonText(juce::Graphics &, juce::TextButton &, bool, bool) override;
    void drawButtonBackground(juce::Graphics &, juce::Button &, const juce::Colour &, bool, bool) override;
};
} // namespace ugc::ui
