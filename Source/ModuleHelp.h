#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

#include "Parameters.h"

namespace ugc::ui
{
// Owned by the plug-in editor. Non-modal: the pedal remains usable while reading.
class ModuleHelpWindow final : public juce::DocumentWindow
{
  public:
    explicit ModuleHelpWindow(Kind);
    void setModule(Kind);
    void showFor(juce::Component &);
    void closeButtonPressed() override;
    bool keyPressed(const juce::KeyPress &) override;
};
} // namespace ugc::ui
