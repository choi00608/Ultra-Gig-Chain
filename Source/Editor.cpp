#include "Editor.h"
#include "RigBrowser.h"
#include "PresetFiles.h"
#include "AmpGain.h"
#include "CabinetScene.h"
#include "ModuleHelp.h"
#include "HelpArticles.h"
#include "DrivePresets.h"
#include "GearUI.h"
#include "GateMonitor.h"
#include <complex>
using namespace ugc;
namespace
{
struct Dial : juce::Component
{
    juce::Label label, applied;
    std::atomic<float> *profile = nullptr, *pedal = nullptr, *base = nullptr;
    Kind linkedKind = Kind::empty;
    int target = -2;
    juce::String unit;
    juce::Slider slider;
    juce::ComboBox choice;
    juce::TextButton toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ba;
    bool vertical = false;
    Dial(UGCProcessor &p, const juce::String &pid, juce::String title, bool fader = false) : vertical(fader)
    {
        label.setText(title, juce::dontSendNotification);
        label.setFont(juce::FontOptions(13, juce::Font::bold));
        label.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(label);
        auto *param = p.state.getParameter(pid);
        setName(title);
        setTitle(title);
        if (auto *cp = dynamic_cast<juce::AudioParameterChoice *>(param))
        {
            if (cp->choices.size() == 2)
            {
                toggle.setButtonText(title);
                toggle.setClickingTogglesState(true);
                addAndMakeVisible(toggle);
                ba = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.state, pid,
                                                                                            toggle);
                toggle.setTooltip(cp->choices[0] + " / " + cp->choices[1]);
                toggle.onStateChange = [this, options = cp->choices]
                { toggle.setButtonText(options[toggle.getToggleState() ? 1 : 0]); };
                toggle.setButtonText(cp->choices[toggle.getToggleState() ? 1 : 0]);
            }
            else
            {
                choice.addItemList(cp->choices, 1);
                addAndMakeVisible(choice);
                ca = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, pid,
                                                                                              choice);
            }
        }
        else
        {
            slider.setColour(juce::Slider::textBoxTextColourId,juce::Colour(0xffffc368));
            slider.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
            slider.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
            slider.setVelocityModeParameters(1.0,1,0.0,true,juce::ModifierKeys::shiftModifier);
            slider.setSliderStyle(fader ? juce::Slider::LinearVertical
                                        : juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                       juce::MathConstants<float>::pi * 2.75f, true);
            slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 98, 21);
            slider.setPopupDisplayEnabled(false, false, this);
            slider.setDoubleClickReturnValue(true, param->convertFrom0to1(param->getDefaultValue()));
            slider.setTooltip(title + " / drag to adjust, double-click to reset, type a value below");
            addAndMakeVisible(slider);
            sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, pid, slider);
            const auto suffix=param->getLabel();
            if(suffix.isNotEmpty() && !title.contains("("+suffix+")") && !title.endsWith("/ "+suffix))
            {
                slider.textFromValueFunction=[suffix](double x)
                {
                    return juce::String(std::abs(x)<.0005?0.:x,suffix=="Hz" && x>=100?0:2)+" "+suffix;
                };
                slider.updateText();
            }
        }
    }
    void displayPercent()
    {
        slider.textFromValueFunction = [](double value) { return juce::String(value * 100., 1) + "%"; };
        slider.valueFromTextFunction = [](const juce::String &value) { return value.getDoubleValue() / 100.; };
        slider.updateText();
    }
    void watchLinkedControl(UGCProcessor &p, int slot, const juce::String &key)
    {
        linkedKind = p.kind(slot);
        const auto &defs = specs(linkedKind);
        if (key == "@mix")
            target = pedalDrive::mix;
        else
            for (size_t i = 0; i < defs.size(); ++i)
                if (defs[i].key == key)
                {
                    target = static_cast<int>(i);
                    unit = defs[i].unit;
                    break;
                }
        if (target == -2)
            return;
        base = p.state.getRawParameterValue(target == pedalDrive::mix ? commonId(slot, "mix") : id(slot, linkedKind, key));
        profile = p.state.getRawParameterValue(id(slot, linkedKind, linkedKind == Kind::amp ? "amp_link" : "drive_link"));
        pedal = p.state.getRawParameterValue(id(slot, linkedKind, linkedKind == Kind::amp ? "amp_gain" : "pedal_drive"));
        applied.setFont(juce::FontOptions(10.f));
        applied.setJustificationType(juce::Justification::centred);
        applied.setInterceptsMouseClicks(false, false);
        addChildComponent(applied);
        refreshApplied();
    }
    void refreshApplied()
    {
        if (!profile)
            return;
        bool show = false;
        const auto &voice = linkedKind == Kind::amp ? ampGain::profile(profile->load()) : pedalDrive::profile(profile->load());
        for (const auto &track : voice.tracks)
            if (track.target == target)
            {
                const float value = track.applied(base->load(), pedal->load(), linkedKind);
                auto text = target == pedalDrive::mix ? juce::String(value * 100, 1) + "%"
                            : juce::String(value, unit == "Hz" ? 0 : 1) + " " + unit;
                applied.setText("Applied " + text, juce::dontSendNotification);
                show = true;
                break;
            }
        if (applied.isVisible() != show)
        {
            applied.setVisible(show);
            resized();
        }
    }
    void resized() override
    {
        label.setBounds(0, 0, getWidth(), 20);
        const int top = applied.isVisible() ? 32 : 22;
        applied.setBounds(0, 18, getWidth(), 14);
        slider.setBounds(0, top, getWidth(), getHeight() - top);
        const int fieldY=std::max(20,(getHeight()-20)/2);
        choice.setBounds(4,fieldY,getWidth()-8,26);
        toggle.setBounds(4,fieldY,getWidth()-8,26);
    }
};
// Present one musical menu while leaving the original six-choice automation lane intact.
struct DelayDivisionDial final : Dial
{
    int division = 0, triplet = 0;
    juce::ParameterAttachment divisionAttachment, tripletAttachment;
    DelayDivisionDial(UGCProcessor &p, int slot)
        : Dial(p, id(slot, Kind::delay, "division"), "Division"),
          divisionAttachment(*p.state.getParameter(id(slot, Kind::delay, "division")),
                             [this](float v) { division = (int)v; refresh(); }),
          tripletAttachment(*p.state.getParameter(id(slot, Kind::delay, "triplet_division")),
                            [this](float v) { triplet = (int)v; refresh(); })
    {
        ca.reset();
        for (int i = delay::straightAndDotted; i < (int)std::size(delay::notes); ++i)
            choice.addItem(delay::notes[i].name, i + 1);
        choice.setTooltip("T = triplet (two thirds of the straight note)");
        choice.onChange = [this]
        {
            const int selected = choice.getSelectedId() - 1;
            if (selected >= delay::straightAndDotted)
                tripletAttachment.setValueAsCompleteGesture((float)(selected - delay::straightAndDotted + 1));
            else if (selected >= 0)
            {
                divisionAttachment.setValueAsCompleteGesture((float)selected);
                tripletAttachment.setValueAsCompleteGesture(0);
            }
        };
        divisionAttachment.sendInitialUpdate();
        tripletAttachment.sendInitialUpdate();
    }
    void refresh()
    {
        choice.setSelectedId(delay::mainNote(division, triplet) + 1, juce::dontSendNotification);
    }
};
struct CurveGraph : juce::Component
{
    UGCProcessor &p;
    int slot, dragging = -1;
    Kind kind;
    CurveGraph(UGCProcessor &proc, int s) : p(proc), slot(s), kind(proc.kind(s))
    {
        setMouseCursor(juce::MouseCursor::CrosshairCursor);
    }
    juce::Rectangle<float> area() const
    {
        return getLocalBounds().toFloat().reduced(30);
    }
    void paint(juce::Graphics &g) override
    {
        auto r = area();
        g.fillAll(juce::Colour(0xff161617));
        g.setColour(juce::Colour(0xff3a4749));
        for (int i = 0; i < 9; ++i)
        {
            float x = r.getX() + r.getWidth() * i / 8;
            g.drawVerticalLine((int)x, r.getY(), r.getBottom());
        }
        g.drawHorizontalLine((int)r.getCentreY(), r.getX(), r.getRight());
        juce::Path path;
        for (int i = 0; i < 9; ++i)
        {
            float v = p.state.getRawParameterValue(id(slot, kind, "curve" + juce::String(i)))->load();
            auto pt =
                juce::Point<float>(r.getX() + r.getWidth() * i / 8, r.getCentreY() - v * r.getHeight() * .5f);
            if (i == 0)
                path.startNewSubPath(pt);
            else
            {
                float previous =
                    p.state.getRawParameterValue(id(slot, kind, "curve" + juce::String(i - 1)))->load();
                float smooth = p.state.getRawParameterValue(id(slot, kind, "curve_smooth"))->load();
                for (int step = 1; step <= 16; ++step)
                {
                    float t = step / 16.f, u = t + smooth * (t * t * (3 - 2 * t) - t);
                    float value = previous + (v - previous) * u;
                    path.lineTo(r.getX() + r.getWidth() * (i - 1 + t) / 8,
                                r.getCentreY() - value * r.getHeight() * .5f);
                }
            }
            g.setColour(ugc::ui::accent(kind).brighter(.5f));
            g.fillEllipse(pt.x - 5, pt.y - 5, 10, 10);
        }
        g.setColour(juce::Colour(0xffdeb878));
        g.strokePath(path, juce::PathStrokeType(2));
        g.setFont(juce::FontOptions(11));
        g.drawText("INPUT  -1                                  0                                  +1",
                   getLocalBounds().removeFromBottom(22), juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        auto r = area();
        dragging = juce::jlimit(0, 8, (int)std::round((e.position.x - r.getX()) * 8 / r.getWidth()));
        p.state.getParameter(id(slot, kind, "curve" + juce::String(dragging)))->beginChangeGesture();
        mouseDrag(e);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragging < 0)
            return;
        auto r = area();
        auto *param = p.state.getParameter(id(slot, kind, "curve" + juce::String(dragging)));
        param->setValueNotifyingHost(param->convertTo0to1(
            juce::jlimit(-1.f, 1.f, (r.getCentreY() - e.position.y) * 2 / r.getHeight())));
        repaint();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (dragging >= 0)
            p.state.getParameter(id(slot, kind, "curve" + juce::String(dragging)))->endChangeGesture();
        dragging = -1;
    }
    ~CurveGraph() override
    {
        if (dragging >= 0)
            p.state.getParameter(id(slot, kind, "curve" + juce::String(dragging)))->endChangeGesture();
    }
};
// Repeated controls share a short name inside their own popups. The flat bank needs a channel number.
juce::String bankLabel(Kind k, const Spec &sp)
{
    if(k==Kind::cabinet && sp.key.startsWith("extra"))
        return (sp.key.startsWith("extra0")?"Resonance / ":"Notch / ")+sp.name;
    for(int n=0;n<4;++n)
    {
        if(k==Kind::chorus && sp.key.startsWith("v"+juce::String(n)+"_"))
            return "Voice "+juce::String(n+1)+" / "+sp.name.fromFirstOccurrenceOf(" ",false,false);
        if(k==Kind::delay && sp.key.startsWith("tap"+juce::String(n)+"_") && !sp.key.endsWith("division"))
            return "Tap "+juce::String(n+1)+" / "+sp.name.fromFirstOccurrenceOf(" ",false,false);
    }
    return sp.name;
}
struct PopupControls : juce::Component, private juce::Timer
{
    ugc::ui::Theme theme;
    juce::Label heading, hint;
    juce::TextButton clearIR{"REMOVE IR FROM THIS MIC"};
    std::vector<std::unique_ptr<Dial>> dials;
    std::vector<juce::String> keysUsed;
    UGCProcessor &processor;
    int slot, columns = 4;
    bool gateFilters = false;
    int layoutMode = 0;
    std::unique_ptr<CurveGraph> curve;
    std::unique_ptr<Dial> curveInterpolation;
    PopupControls(UGCProcessor &p, int s, const juce::String &title, const std::vector<juce::String> &keys, int layout=0)
        : processor(p), slot(s), layoutMode(layout)
    {
        setLookAndFeel(&theme);
        heading.setText(title, juce::dontSendNotification);
        heading.setFont(juce::FontOptions(20, juce::Font::bold));
        addAndMakeVisible(heading);
        hint.setText("Detailed controls / values are saved with this pedal", juce::dontSendNotification);
        hint.setFont(juce::FontOptions(11));
        addAndMakeVisible(hint);
        if (title == "Cone placement")
            hint.setText("Reference mics: treble loss and high-cut shift from cone centre to edge", juce::dontSendNotification);
        if (title == "Tape motion")
            hint.setText("Wow is slow pitch drift. Flutter is faster. Each depth at zero stops its movement.",
                         juce::dontSendNotification);
        if (title == "First echo")
            hint.setText("Independent colours new wet input once. Legacy uses the repeat EQ on every echo.",
                         juce::dontSendNotification);
        if (title == "Processing quality")
            hint.setText("Quality changes apply when stopped / standalone waits for quiet input",
                         juce::dontSendNotification);
        if (title == "Harmonic character")
            hint.setText("Add even / odd color independently of the clipped path",
                         juce::dontSendNotification);
        if (title == "Pedal Drive" || title == "Amp Gain")
            hint.setText("5 = base tone / edit base values on each control / Applied shows the linked result",
                         juce::dontSendNotification);
        if (title == "Drive focus")
            hint.setText("Drive a chosen band harder, then balance it after saturation",
                         juce::dontSendNotification);
        if (title == "Touch & texture")
            hint.setText("Shape pick response, sustained compression and edge speed",
                         juce::dontSendNotification);
        auto k = p.kind(s);
        if (k == Kind::ir && (title == "Mic A" || title == "Mic B"))
        {
            int which = title == "Mic A" ? 0 : 1;
            auto details = p.irDetails(s, which);
            hint.setText(details.contains(" / ") ? details.fromFirstOccurrenceOf(" / ", false, false)
                                                 : details,
                         juce::dontSendNotification);
            hint.setTooltip(details);
            clearIR.onClick = [this, which]
            {
                processor.clearIR(slot, which);
                hint.setText("No IR loaded", juce::dontSendNotification);
            };
            addAndMakeVisible(clearIR);
        }
        if (k == Kind::cabinet && (title == "Mic A" || title == "Mic B"))
            hint.setText("Position: 0 = centre, 1 = edge / distance includes arrival delay",
                         juce::dontSendNotification);
        if (title == "Global input / output")
        {
            clearIR.setButtonText("RESET CLIP / PEAK HOLD");
            clearIR.onClick = [this] { processor.clearMeters = true; };
            addAndMakeVisible(clearIR);
            hint.setText("Input routing / output monitor controls / 0 VU calibration",
                         juce::dontSendNotification);
        }
        if (!layout && !keys.empty() && keys.front() == "curve0")
        {
            curve = std::make_unique<CurveGraph>(p, s);
            addAndMakeVisible(*curve);
            hint.setText("Drag the nine transfer points / select Custom in a Stage or Master",
                         juce::dontSendNotification);
            curveInterpolation =
                std::make_unique<Dial>(p, id(s, k, "curve_smooth"), "Interpolation / linear to smooth");
            addAndMakeVisible(*curveInterpolation);
            setSize(540, 460);
            startTimerHz(15);
            return;
        }
        for (auto key : keys)
        {
            auto pid = key.startsWith("$")   ? key.substring(1)
                       : key.startsWith("@") ? commonId(s, key.substring(1))
                                             : id(s, k, key);
            auto *param = p.state.getParameter(pid);
            if (!param)
                continue;
            juce::String label = key.startsWith("@") ? key.substring(1) : key;
            for (auto &sp : specs(k))
                if (sp.key == key)
                    label = (layout?bankLabel(k,sp):sp.name) + (sp.unit.isEmpty() ? "" : " / " + sp.unit);
            if (!layout && k == Kind::cabinet && (key.startsWith("mic0_") || key.startsWith("mic1_")))
                label = label.fromFirstOccurrenceOf(" / ", false, false);
            for (auto &sp : globalExtras())
                if (key == "$" + sp.key)
                    label = sp.name + (sp.unit.isEmpty() ? "" : " / " + sp.unit);
            if(layout && key.startsWith("@"))
                label="Module / "+key.substring(1);
            if (key == "$input") label = "Input gain";
            if (key == "$output") label = "Output gain";
            if (key == "$bpm") label = "Internal BPM";
            if (key == "$reference")
                label = "A4 reference / Hz";
            if (key == "$quality")
                label = "Oversampling";
            if (key == "$smoothing")
                label = "Control smoothing / ms";
            if (key == "$mute")
                label = "Mute output";
            keysUsed.push_back(key);
            auto d = std::make_unique<Dial>(p, pid, label);
            if(layout && (key=="@mix" || (key=="dry" && hasSplitLevels(k)))) d->displayPercent();
            if (layout)
            {
                d->label.setFont(juce::FontOptions(14, juce::Font::bold));
                if (layout == 2 && d->sa)
                {
                    d->slider.setSliderStyle(juce::Slider::LinearHorizontal);
                    d->slider.setTextBoxStyle(juce::Slider::TextBoxRight,false,81,21);
                }
            }
            if (k == Kind::gate && key == "adaptive") d->displayPercent();
            if (k == Kind::drive || k == Kind::amp)
                d->watchLinkedControl(p, s, key);
            addAndMakeVisible(*d);
            dials.push_back(std::move(d));
        }
        const bool cabinetMic = k == Kind::cabinet && (title == "Mic A" || title == "Mic B");
        gateFilters = k == Kind::gate && title == "Detector filters";
        if (gateFilters)
            hint.setText("Detection only   /   20 Hz to 20 kHz   /   -36 to +12 dB", juce::dontSendNotification);
        heading.setVisible(!layout);
        hint.setVisible(!layout);
        columns = cabinetMic || layout == 2 ? 3 : 4;
        setSize(cabinetMic ? 740 : 540,
                80 + (gateFilters ? 105 : 0) + ((int)dials.size() + columns - 1) / columns * 112 + (clearIR.isVisible() ? 38 : 0));
        startTimerHz(15);
        timerCallback();
    }
    void timerCallback() override
    {
        if (curve)
        {
            curve->repaint();
            return;
        }
        if (gateFilters) repaint();
        auto k = processor.kind(slot);
        auto value = [&](juce::String key)
        {
            auto *v = processor.state.getRawParameterValue(id(slot, k, key));
            return v ? v->load() : 0.f;
        };
        if (k == Kind::cabinet && (heading.getText() == "Mic A" || heading.getText() == "Mic B"))
        {
            const int model =
                std::clamp((int)value(heading.getText() == "Mic A" ? "mic0_type" : "mic1_type"), 0, 3);
            auto voice = cabinetMicNames()[model] + " - " + cabinetMicCharacter(model);
            hint.setText(value("mic_response") < .5f
                             ? "Legacy tone retained / select Reference to use the new mic response"
                         : value("mic_enabled") < .5f ? "Enable Microphone pickup on the cabinet panel"
                         : heading.getText() == "Mic B" && value("mic_count") < .5f
                             ? "Select 2 mics on the cabinet panel to enable Mic B"
                             : voice,
                         juce::dontSendNotification);
        }
        for (size_t i = 0; i < keysUsed.size(); ++i)
        {
            auto key = keysUsed[i];
            bool enable = true;
            if (k == Kind::eq && key.endsWith("_slope"))
            {
                int type = (int)value(key.upToLastOccurrenceOf("_", true, false) + "shape");
                enable = type == 3 || type == 4;
            }
            if (k == Kind::eq && key.endsWith("_shelf"))
            {
                int type = (int)value(key.upToLastOccurrenceOf("_", true, false) + "shape");
                enable = type == 1 || type == 2;
            }
            if (k == Kind::eq && key.endsWith("_q"))
            {
                auto prefix = key.upToLastOccurrenceOf("_", true, false);
                int type = (int)value(prefix + "shape");
                enable =
                    (type != 1 && type != 2) || value(prefix + "shelf") < .5f || value(prefix + "solo") > .5f;
            }
            if (k == Kind::eq && (key.endsWith("_gain")))
            {
                int type = (int)value(key.upToLastOccurrenceOf("_", true, false) + "shape");
                enable = type < 3;
            }
            if (key == "rms_window")
                enable = value("rms") > 0;
            if (k == Kind::gate)
            {
                if (key == "ratio" || key == "knee") enable = value("mode") < .5f;
                if (key == "adaptive" || key == "tracking" || key == "emphasis")
                    enable = value("response") > .5f;
                if (key == "focus_freq") enable = value("response") > .5f && value("emphasis") != 0;
            }
            if (SlotDSP::nonlinear(k))
                for (int stage = 0; stage < 4; ++stage)
                {
                    auto prefix = "s" + juce::String(stage) + "_";
                    if (key.startsWith(prefix))
                        enable = stage < (int)value("stages") && (key == prefix+"enabled" || value(prefix+"enabled") > .5f);
                }
            if (k == Kind::amp && key == "tonepos")
                enable = value("tone_stage") < .5f;
            if (k == Kind::cabinet)
                for (int band = 0; band < 2; ++band)
                {
                    auto prefix = "extra" + juce::String(band) + "_";
                    if (key.startsWith(prefix) && key != prefix + "on")
                        enable = value(prefix + "on") > .5f;
                }
            if (k == Kind::cabinet && (key == "edge_loss" || key == "edge_roll"))
                enable = value("mic_enabled") > .5f && value("mic_response") > .5f;
            if (k == Kind::cabinet && (key.startsWith("mic0_") || key.startsWith("mic1_")))
                enable = value("mic_enabled") > .5f &&
                         (!key.startsWith("mic1_") || value("mic_count") > .5f) &&
                         (!key.endsWith("_speaker") || value("speakers") > .5f);
            if (k == Kind::cabinet && (key.endsWith("_proximity") || key.endsWith("_offaxis")))
                enable = enable && value("mic_response") > .5f;
            if (k == Kind::delay)
            {
                if (key.startsWith("first_"))
                    enable = value("echo_path") > .5f && (key != "first_shape" || value("first_drive") > 0);
                if (key == "right_time")
                    enable = value("mode") != 1 && value("mode") != 3 && value("independent") > .5f;
                if (key == "offset")
                    enable = value("mode") != 1 && value("mode") != 3 && value("independent") < .5f;
                if (key == "cross")
                    enable = value("mode") != 2;
                if (key == "taps")
                    enable = value("mode") == 3;
                for (int tap = 0; tap < 4; ++tap)
                    if (key.startsWith("tap" + juce::String(tap) + "_"))
                    {
                        const auto division = "tap" + juce::String(tap) + "_division";
                        enable = value("mode") == 3 && value("taps") > tap &&
                                 (!key.endsWith("_time") || value(division) == 0);
                    }
            }
            if (k == Kind::chorus)
            {
                if (key == "division")
                    enable = value("sync") > .5f;
                for (int voice = 0; voice < 4; ++voice)
                    if (key.startsWith("v" + juce::String(voice) + "_"))
                        enable = value("voices") > voice;
            }
            if (k == Kind::compressor)
            {
                if (key == "slow_time" || key == "memory") enable = value("recovery") > .5f;
                if (key == "headroom" || key == "harmonics") enable = value("colour") > 0;
                if (key == "compensation") enable = value("auto_makeup") > .5f;
                if (key == "auto_depth") enable = value("auto_makeup") > .5f && value("compensation") > .5f;
                if (key == "rms_window") enable = value("rms") > 0;
            }
            if (k == Kind::reverbPlus)
            {
                if (key == "cents1") enable = value("voice1") > .5f;
                if (key == "cents2") enable = value("voice2") > .5f;
                if (key == "balance") enable = value("voice1") > .5f && value("voice2") > .5f;
                if (key == "feedback") enable = value("routing") != 0;
                if (key == "threshold" || key.startsWith("duck_")) enable = value("duck") > 0;
            }
            if (k == Kind::reverb &&
                (key == "diffusion" || key == "density" || key == "build_up" || key.startsWith("early_") ||
                 key == "late_blend" || key == "low_decay" || key == "high_decay" || key == "low_cross" ||
                 key == "high_cross" || key.startsWith("input_")))
                enable = value("reverb_type") > .5f || value("algorithm") > .5f;
            if ((k == Kind::delay || k == Kind::reverb) && key.startsWith("duck_") && key != "duck_mode")
                enable = value("duck_mode") > .5f;
            if (key.startsWith("$tuner_s") && key != "$tuner_sensitivity")
            {
                int string = key.substring(8).getIntValue();
                enable = processor.state.getRawParameterValue("tuning")->load() == 6 &&
                         processor.state.getRawParameterValue("tuner_mode")->load() > .5f &&
                         processor.state.getRawParameterValue("strings")->load() >= string;
            }
            if (key == "$tuning" || key == "$strings")
                enable = processor.state.getRawParameterValue("tuner_mode")->load() > .5f;
            if (key == "$dc_frequency")
                enable = processor.state.getRawParameterValue("dc_block")->load() > .5f;
            if (layoutMode && k==Kind::delay)
            {
                if(key=="time") enable=value("mode")!=3 && value("sync")<.5f;
                if(key=="sync") enable=value("mode")!=3;
                if(key=="division" || key=="triplet_division") enable=value("mode")!=3 && value("sync")>.5f;
            }
            if (layoutMode && hasSplitLevels(k))
            {
                if(key=="dry") enable=value("level_mode")>.5f;
                if(key=="linked_level") enable=value("level_mode")<.5f;
            }
            if (layoutMode && k==Kind::chorus && key=="rate") enable=value("sync")<.5f;
            if (key == "amp_gain")
                enable = value("amp_link") > 0;
            if (key == "pedal_drive")
                enable = value("drive_link") > 0;
            dials[i]->refreshApplied();
            dials[i]->setEnabled(enable);
        }
    }
    ~PopupControls() override
    {
        stopTimer();
        setLookAndFeel(nullptr);
    }
    void paint(juce::Graphics &g) override
    {
        if (layoutMode) return;
        g.fillAll(juce::Colour(0xff242426));
        if (!gateFilters) return;
        auto value = [&](const char *key)
        { return processor.state.getRawParameterValue(id(slot,Kind::gate,key))->load(); };
        const auto sr = processor.getSampleRate() > 0 ? processor.getSampleRate() : 48000.;
        Biquad filters[3];
        filters[0].set(3,value("sc_hp"),.707,0,sr);
        filters[1].set(4,value("sc_lp"),.707,0,sr);
        filters[2].set(0,value("focus_freq"),.85,value("response")>.5f ? value("emphasis") : 0,sr);
        auto plot = getLocalBounds().removeFromBottom(106).reduced(18,6).toFloat();
        g.setColour(juce::Colour(0xff10191d));
        g.fillRoundedRectangle(plot, 5);
        plot.reduce(6,4);
        auto labels = plot.removeFromBottom(16);
        g.setFont(juce::FontOptions(11));
        for (int hz : {50,100,250,500,1000,2000,5000,10000})
        {
            const float x=plot.getX()+plot.getWidth()*std::log(hz/20.)/std::log(1000.);
            g.setColour(juce::Colour(0xff324149));
            g.drawVerticalLine((int)x,plot.getY(),plot.getBottom());
            g.setColour(juce::Colour(0xffb6bfc4));
            g.drawText(hz<1000 ? juce::String(hz) : juce::String(hz/1000)+"k",
                       (int)x-15,(int)labels.getY(),30,16,juce::Justification::centred);
        }
        auto y=[&](double db){return plot.getY()+plot.getHeight()*(12.f-std::clamp((float)db,-36.f,12.f))/48.f;};
        g.setColour(juce::Colour(0xff526066));
        g.drawHorizontalLine((int)y(0),plot.getX(),plot.getRight());
        juce::Path curvePath;
        for (int i=0;i<=256;++i)
        {
            double hz=20*std::pow(1000.,i/256.);
            auto z=std::polar(1.,-juce::MathConstants<double>::twoPi*hz/sr);
            double mag=1;
            for (const auto &b: filters)
                mag *= std::abs((b.b0+b.b1*z+b.b2*z*z)/(1.+b.a1*z+b.a2*z*z));
            const float x=plot.getX()+plot.getWidth()*i/256.f, py=y(20*std::log10(std::max(1.e-9,mag)));
            if (i) curvePath.lineTo(x,py); else curvePath.startNewSubPath(x,py);
        }
        g.setColour(juce::Colour(0xffffb879));
        g.strokePath(curvePath,juce::PathStrokeType(2));
    }
    void resized() override
    {
        if(layoutMode)
        {
            int cw=getWidth()/columns, ch=getHeight()/(layoutMode==1?2:4);
            for(int i=0;i<(int)dials.size();++i)
                dials[i]->setBounds(i%columns*cw+6,i/columns*ch,cw-12,ch-2);
            return;
        }
        if (clearIR.isVisible())
            clearIR.setBounds(16, getHeight() - 38, 240, 28);
        if (curve)
        {
            curve->setBounds(12, 74, getWidth() - 24, getHeight() - 200);
            curveInterpolation->setBounds(16, getHeight() - 114, 230, 104);
        }
        heading.setBounds(16, 10, getWidth() - 32, 26);
        hint.setBounds(16, 40, getWidth() - 32, 20);
        const int column = (getWidth() - 24) / columns;
        for (size_t n = 0; n < dials.size(); ++n)
            dials[n]->setBounds(12 + (int)(n % columns) * column, 74 + (int)(n / columns) * 112, column - 6,
                                104);
    }
};
// Both layouts reuse the same attachments and dependency checks as the detail windows.
struct ParameterBank final : juce::Component
{
    UGCProcessor &processor;
    juce::TextEditor search;
    juce::Label heading, position;
    juce::TextButton previous{"<"}, next{">"};
    std::unique_ptr<PopupControls> controls;
    int slot=-1, page=0, mode=0;
    Kind kind=Kind::empty;
    bool five=false;
    explicit ParameterBank(UGCProcessor &p) : processor(p)
    {
        setName("Parameter bank");
        addAndMakeVisible(heading);
        addAndMakeVisible(search);
        next.setName("Next parameter page");
        previous.setName("Previous parameter page");
        addAndMakeVisible(previous);
        addAndMakeVisible(next);
        addAndMakeVisible(position);
        heading.setFont(juce::FontOptions(19,juce::Font::bold));
        position.setJustificationType(juce::Justification::centred);
        position.setColour(juce::Label::textColourId,juce::Colour(0xffffc475));
        search.setName("Find parameter");
        search.setTextToShowWhenEmpty("Find parameter",juce::Colour(0xffbdb9b0));
        search.setColour(juce::TextEditor::backgroundColourId,juce::Colour(0xff121213));
        search.setColour(juce::TextEditor::focusedOutlineColourId,juce::Colour(0xffffb53e));
        search.onTextChange=[this]{page=0; populate();};
        search.onEscapeKey=[this]{search.clear();};
        previous.onClick=[this]{--page;populate();};
        next.onClick=[this]{++page;populate();};
    }
    void show(int s,int tab,bool graphicEq)
    {
        if(slot!=s || kind!=processor.kind(s) || five!=graphicEq)
        {
            search.setText({},false);
            page=0;
        }
        if(tab!=mode) page=0;
        slot=s;
        kind=processor.kind(s);
        mode=tab;
        five=graphicEq;
        setVisible(mode!=0);
        populate();
    }
    void populate()
    {
        controls.reset();
        if(!mode || kind==Kind::empty || processor.kind(slot)!=kind) return;
        std::vector<juce::String> keys;
        const auto terms=juce::StringArray::fromTokens(search.getText().trim()," \t","");
        auto collect=[&](const juce::String &key,const juce::String &label)
        {
            for(const auto &word:terms)
                if(!(key+" "+label).containsIgnoreCase(word)) return;
            keys.push_back(key);
        };
        for(const auto &spec:specs(kind))
        {
            if(kind==Kind::eq && (spec.key=="layout" || five!=(spec.version>=20))) continue;
            collect(spec.key,bankLabel(kind,spec)+" "+spec.unit);
        }
        for(auto key:{"input","output","mix","polarity"})
            collect("@"+juce::String(key),key);
        const int n=mode==1?8:12;
        const int pages=((int)keys.size()+n-1)/n;
        page=std::clamp(page,0,std::max(0,pages-1));
        previous.setEnabled(page>0);
        next.setEnabled(page+1<pages);
        position.setText(juce::String(pages?page+1:0)+"   /   "+juce::String(pages),juce::dontSendNotification);
        heading.setText(!pages?"No matching parameters":mode==1?"Parameter bank":"All parameters",juce::dontSendNotification);
        if(!pages) return;
        std::vector<juce::String> slice(keys.begin()+page*n,keys.begin()+std::min((int)keys.size(),(page+1)*n));
        controls=std::make_unique<PopupControls>(processor,slot,"",slice,mode);
        controls->setName("Parameter controls");
        addAndMakeVisible(*controls);
        resized();
    }
    void resized() override
    {
        auto r=getLocalBounds().reduced(32,18);
        auto row=r.removeFromTop(34);
        next.setBounds(row.removeFromRight(62));
        position.setBounds(row.removeFromRight(108));
        previous.setBounds(row.removeFromRight(62));
        row.removeFromRight(16);
        search.setBounds(row.removeFromRight(row.getWidth()/2));
        heading.setBounds(row);
        if(controls) controls->setBounds(r.withTrimmedTop(8));
    }
};
struct EqGraph : juce::Component
{
    UGCProcessor &p;
    int slot;
    std::function<void(int)> bandClicked;
    EqGraph(UGCProcessor &proc, int s) : p(proc), slot(s) {}
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(1);
        g.setColour(juce::Colour(0xff10191d));
        g.fillRoundedRectangle(r, 6);
        auto area = r.reduced(32, 16);
        auto val = [&](const juce::String &key)
        { return p.state.getRawParameterValue(id(slot, Kind::eq, key))->load(); };
        const float range = val("graph_range") < .5f ? 12.f : val("graph_range") < 1.5f ? 24.f : 48.f;
        g.setColour(juce::Colour(0xff324149));
        for (float f : {30.f, 100.f, 300.f, 1000.f, 3000.f, 10000.f})
        {
            float x = area.getX() + std::log(f / 20.f) / std::log(1000.f) * area.getWidth();
            g.drawLine(x, area.getY(), x, area.getBottom(), .7f);
            g.setColour(juce::Colour(0xff849391));
            g.setFont(juce::FontOptions(9));
            g.drawText(f >= 1000 ? juce::String(f / 1000, 0) + "k" : juce::String(f, 0),
                       juce::Rectangle<float>(x - 15, r.getBottom() - 15, 30, 14),
                       juce::Justification::centred);
            g.setColour(juce::Colour(0xff324149));
        }
        for (int db : {-12, 0, 12})
        {
            float y = area.getCentreY() - db * area.getHeight() / (range * 2);
            g.drawHorizontalLine((int)y, area.getX(), area.getRight());
        }
        const float floor = val("analyzer_floor");
        const int mode = (int)val("analyzer");
        auto drawSpectrum = [&](const auto &bins, juce::Colour color)
        {
            juce::Path path;
            for (int i = 0; i < 96; ++i)
            {
                float db = juce::jlimit(floor, 0.f, bins[i].load());
                float x = area.getX() + area.getWidth() * i / 95.f;
                float y = area.getBottom() - (db - floor) / (-floor) * area.getHeight();
                if (!i)
                    path.startNewSubPath(x, y);
                else
                    path.lineTo(x, y);
            }
            g.setColour(color);
            g.strokePath(path, juce::PathStrokeType(1.2f));
        };
        if (mode == 1 || mode == 3)
            drawSpectrum(p.inputSpectrum, juce::Colour(0xff97b6a2));
        if (mode == 2 || mode == 3)
            drawSpectrum(p.spectrum, juce::Colour(0xff6dbce8));
        g.setColour(juce::Colour(0xff9aadb3));
        g.setFont(juce::FontOptions(9));
        g.drawText((mode == 0   ? "SPECTRUM OFF"
                    : mode == 1 ? "INPUT"
                    : mode == 2 ? "OUTPUT"
                                : "IN green / OUT blue") +
                       juce::String(" / ") + juce::String(floor, 0) + "..0 dBFS / EQ +/-" +
                       juce::String(range, 0),
                   r.toNearestInt().removeFromTop(14).reduced(8, 0), juce::Justification::topRight);
        Biquad bands[6];
        bool on[6]{};
        float freqs[6]{}, gains[6]{};
        int slopes[6]{};
        bool solo[6]{}, anySolo = false;
        for (int b = 0; b < 6; ++b)
        {
            auto prefix = "b" + juce::String(b) + "_";
            on[b] = val(prefix + "on") > .5f;
            freqs[b] = val(prefix + "freq");
            gains[b] = val(prefix + "gain");
            solo[b] = val(prefix + "solo") > .5f;
            anySolo |= solo[b];
            int shape = (int)val(prefix + "shape");
            slopes[b] = (shape == 3 || shape == 4) ? 1 + (int)val(prefix + "slope") : 1;
            bands[b].set(shape, freqs[b], val(prefix + "q"), gains[b] * val("scale"),
                         p.getSampleRate() > 0 ? p.getSampleRate() : 48000, (int)val(prefix + "shelf"));
        }
        if (anySolo)
            for (int b = 0; b < 6; ++b)
                bands[b].set(6, freqs[b], val("b" + juce::String(b) + "_q"), 0,
                             p.getSampleRate() > 0 ? p.getSampleRate() : 48000);
        juce::Path path;
        for (int x = 0; x < (int)area.getWidth(); ++x)
        {
            double f = 20 * std::pow(1000., x / area.getWidth()),
                   sr = p.getSampleRate() > 0 ? p.getSampleRate() : 48000;
            auto z = std::polar(1., -2 * juce::MathConstants<double>::pi * f / sr);
            double mag = 1;
            std::complex<double> audition{};
            int count = 0;
            for (int b = 0; b < 6; ++b)
            {
                auto response = (bands[b].b0 + bands[b].b1 * z + bands[b].b2 * z * z) /
                                (1. + bands[b].a1 * z + bands[b].a2 * z * z);
                if (anySolo && solo[b])
                {
                    audition += response;
                    ++count;
                }
                else if (!anySolo && on[b])
                    mag *= std::pow(std::abs(response), slopes[b]);
            }
            if (anySolo)
                mag = std::abs(audition) / (double)std::max(1, count);
            float y = area.getCentreY() -
                      juce::jlimit(-range, range, (float)(20 * std::log10(std::max(1e-9, mag)))) *
                          area.getHeight() / (range * 2);
            if (x == 0)
                path.startNewSubPath(area.getX() + x, y);
            else
                path.lineTo(area.getX() + x, y);
        }
        g.setColour(juce::Colour(0xffdfbc75));
        g.strokePath(path, juce::PathStrokeType(2));
        for (int b = 0; b < 6; ++b)
        {
            float x = area.getX() + std::log(freqs[b] / 20) / std::log(1000.f) * area.getWidth(),
                  y = area.getCentreY() - gains[b] * area.getHeight() / (range * 2);
            g.setColour(on[b] ? ugc::ui::accent(Kind::eq).brighter(.8f) : juce::Colour(0xff495257));
            g.fillEllipse(x - 4, y - 4, 8, 8);
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        float frequency =
            20 * std::pow(1000.f, juce::jlimit(0.f, 1.f, (e.position.x - 33) / (getWidth() - 66)));
        int nearest = 0;
        float best = 100;
        for (int b = 0; b < 6; ++b)
        {
            float f =
                p.state.getRawParameterValue(id(slot, Kind::eq, "b" + juce::String(b) + "_freq"))->load();
            float d = std::abs(std::log(f / frequency));
            if (d < best)
            {
                best = d;
                nearest = b;
            }
        }
        if (bandClicked)
            bandClicked(nearest);
    }
};
} // namespace
struct UGCEditor::Impl : juce::Component, juce::DragAndDropContainer, private juce::Timer
{
    UGCProcessor &p;
    ugc::ui::Theme theme;
    juce::TooltipWindow tips{this, 650};
    juce::Label selectedName, footer, tuner, boardLabel, moduleMeters, ioLevels;
    juce::TextButton prevRig{"<"}, rigBrowser{"FACTORY RIGS"}, nextRig{">"};
    juce::TextButton save{"SAVE RIG"}, load{"OPEN RIG"}, moduleMenu{"PRESET"},
        tunerSetup{"TUNER SETTINGS"}, qualitySetup{"QUALITY"},
        ioSetup{"I/O"}, help{"HELP"};
    juce::TextButton on{"POWER"}, loadA{"LOAD MIC A IR"}, loadB{"LOAD MIC B IR"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttachment;
    juce::TextButton basic{"Basic"}, advanced{"Advanced"}, expert{"Expert"}, gear{"GEAR ..."}, all{"ALL FX"},
        back{"<"}, forward{">"}, sectionBack{"<"}, sectionNext{">"}, prevVoice{"<"}, nextVoice{">"};
    ParameterBank bank{p};
    int tab=0,previousSlot=-1;
    juce::Viewport boardView, sectionView;
    juce::Component sectionContent;
    static constexpr int boardHeight = 230, scrollHeight = 18, jackSpace = 24;
    struct EndButton : juce::TextButton
    {
        void paintButton(juce::Graphics &g, bool over, bool down) override
        {
            const auto r = getLocalBounds().toFloat().reduced(1);
            const auto gold = juce::Colour(0xffffb53e);
            const auto centre = r.getCentre().translated(0, -15);
            g.setColour(juce::Colour(down ? 0xff563819 : over ? 0xff3e2d19 : 0xff24211d));
            g.fillRoundedRectangle(r, 10);
            g.setColour(gold.withAlpha(over || hasKeyboardFocus(false) ? 1.f : .65f));
            g.drawRoundedRectangle(r, 10, 1.5f);
            g.setColour(gold);
            g.fillEllipse(juce::Rectangle<float>(40, 40).withCentre(centre));
            g.setColour(juce::Colour(0xff211b13));
            g.fillRoundedRectangle(juce::Rectangle<float>(20, 3).withCentre(centre), 1);
            g.fillRoundedRectangle(juce::Rectangle<float>(3, 20).withCentre(centre), 1);
            g.setColour(gold);
            g.setFont(juce::FontOptions(14, juce::Font::bold));
            g.drawText(getButtonText(), r.withTop(centre.y + 29).withHeight(20), juce::Justification::centred);
        }
    } endAdd;
    struct Tile;
    struct Board : juce::Component, juce::DragAndDropTarget
    {
        Impl &owner;
        int marker = -1;
        Board(Impl &o) : owner(o) {}
        bool isInterestedInDragSource(const SourceDetails &d) override
        {
            return d.description.toString().startsWith("ugc:");
        }
        void itemDragMove(const SourceDetails &d) override;
        void itemDragExit(const SourceDetails &) override
        {
            marker = -1;
            repaint();
        }
        void itemDropped(const SourceDetails &d) override;
        void paint(juce::Graphics &g) override
        {
            g.fillAll(juce::Colour(0xff151516));
            for(int y:{34,133})
            {
                g.setGradientFill(juce::ColourGradient(juce::Colour(0xff393a3b),0,y,juce::Colour(0xff202021),0,y+42,false));
                g.fillRect(0,y,getWidth(),42);
                g.setColour(juce::Colours::black);
                g.drawRect(0,y,getWidth(),42);
            }
            if (!owner.tiles.empty())
            {
                const int end = owner.tiles.back()->getRight() + 18;
                g.setColour(juce::Colour(0xff040405));
                g.drawLine(0, 100, end, 100, 9);
                g.setColour(juce::Colour(0xff484849));
                g.drawLine(0, 98, end, 98, 1.3f);
            }
            g.setColour(juce::Colour(0xff19191a));
            g.fillRect(getLocalBounds().removeFromBottom(43));
            g.setColour(juce::Colour(0xffffb53e));
            g.setFont(juce::FontOptions(11,juce::Font::bold));
            if(!owner.tiles.empty()) g.drawText("IN",owner.tiles.front()->getX()-28,getHeight()-43,26,43,juce::Justification::centred);
            if(!owner.tiles.empty())
                g.drawText("OUT",owner.tiles.back()->getRight(),getHeight()-43,32,43,juce::Justification::centred);
            if (marker >= 0)
            {
                g.setColour(juce::Colour(0xfff1d18e));
                g.fillRoundedRectangle((float)marker, 10, 3, 204, 1.5f);
            }
        }
    } board{*this};
    struct Tile : juce::Component
    {
        Impl &owner;
        int slot;
        bool dragging = false;
        Tile(Impl &o, int s) : owner(o), slot(s)
        {
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            setName(name(o.p.kind(s)) + " pedal, drag to reorder");
            setWantsKeyboardFocus(true);
        }
        int index = 0;
        juce::String caption;
        bool active = false;
        std::array<float,6> bands{};
        juce::String display;
        int count = 5;
        ugc::ui::CabinetView cab;
        juce::Rectangle<float> body() const
        {
            const auto size = ugc::ui::hardwareSize(owner.p.kind(slot));
            return juce::Rectangle<float>((float) size.x, (float) std::min(size.y, 164))
                .withCentre({getWidth() * .5f, 96.f});
        }
        void sync()
        {
            const auto k=owner.p.kind(slot);
            const bool on=owner.p.state.getRawParameterValue(commonId(slot,"enabled"))->load()>.5f;
            bool dirty=on!=active;
            active=on;
            auto value=[&](const juce::String &key){return owner.p.state.getRawParameterValue(id(slot,k,key))->load();};
            juce::String status;
            if(k==Kind::eq)
            {
                count=owner.fiveBand(slot)?5:6;
                for(int i=0;i<count;++i)
                {
                    float next=count==5?value(graphic::bands[i].key)/12.f:value("b"+juce::String(i)+"_gain")/24.f;
                    dirty|=bands[i]!=next;
                    bands[i]=next;
                }
            }
            if(k==Kind::delay)
                status=value("mode")==3?"TAPS":value("sync")>.5f?"SYNC":juce::String((int)std::round(value("time")))+" ms";
            if(k==Kind::preamp)
                status=juce::String((int)juce::Decibels::gainToDecibels(owner.p.moduleRms[slot].load(),-90.f));
            if(k==Kind::nam)
            {
                auto file = owner.p.irName(slot, 0);
                status = file.isEmpty() ? "NO MODEL" : file.upToLastOccurrenceOf(".", false, false).substring(0, 14);
            }
            if(k==Kind::ir)
                status=(owner.p.irName(slot,0).isNotEmpty()?"A  WAV":"A  -")+
                       juce::String(owner.p.irName(slot,1).isNotEmpty()?"    B  WAV":"    B  -");
            if(k==Kind::cabinet)
            {
                auto v=owner.cabinetView(slot);
                dirty|=v.speakers!=cab.speakers || v.microphones!=cab.microphones || v.angles!=cab.angles ||
                       v.positions!=cab.positions || v.distances!=cab.distances;
                cab=v;
            }
            if(dirty || display!=status)
            {
                display=status;
                repaint();
            }
        }
        void paint(juce::Graphics &g) override
        {
            auto r=body();
            auto k=owner.p.kind(slot);
            const bool selected=owner.selected==slot;
            auto gold=juce::Colour(0xffffb53e);
            for(float edge:{r.getX(),r.getRight()})
            {
                const float x=edge==r.getX()?edge-8:edge;
                g.setGradientFill(juce::ColourGradient(juce::Colour(0xff565558),0,90,juce::Colour(0xffdbd6d1),0,102,false));
                g.fillRoundedRectangle(x,91,8,16,2);
                g.setColour(juce::Colour(0xff181819));
                g.drawLine(x+4,91,x+4,107);
            }
            ugc::ui::hardware(g,r,k,selected,active,display,cab,bands,count);
            auto flow=getLocalBounds().removeFromBottom(43).reduced(10,3);
            if(selected)
            {
                g.setColour(juce::Colour(0xff382813));
                g.fillRoundedRectangle(flow.toFloat(),5);
                g.setColour(gold);
                g.drawRoundedRectangle(flow.toFloat().reduced(.5f),5,1);
            }
            g.setColour(selected?gold:active?juce::Colour(0xfff2eee5):juce::Colour(0xffa5a4a3));
            g.setFont(juce::FontOptions(14,juce::Font::bold));
            g.drawText(juce::String(index+1).paddedLeft('0',2)+"   "+caption,
                       active?flow:flow.withHeight(21),juce::Justification::centred);
            if(!active)
            {
                g.setFont(juce::FontOptions(10,juce::Font::bold));
                g.drawText("BYPASS",flow.removeFromBottom(17),juce::Justification::centred);
            }
            const int y=getHeight()-21;
            g.setColour(gold);
            if(index>0) g.drawLine(0,y,7,y,1.4f);
            if(index+1<(int)owner.tiles.size())
            {
                int x=getWidth()-2;
                if(active) g.drawLine(x-7,y,x,y,1.4f);
                else for(int j:{0,4}) g.drawLine(x-j-2,y,x-j,y,1.4f);
                g.drawLine(x-4,y-4,x,y,1.4f);
                g.drawLine(x-4,y+4,x,y,1.4f);
            }
        }
        void mouseDown(const juce::MouseEvent &e) override
        {
            dragging=false;
            if(e.mods.isPopupMenu()) owner.gearMenu(slot,this);
        }
        void mouseDrag(const juce::MouseEvent &e) override
        {
            if (e.getDistanceFromDragStart() > 6 && !dragging)
            {
                dragging = true;
                owner.startDragging("ugc:" + juce::String(slot), this);
            }
        }
        void mouseUp(const juce::MouseEvent &e) override
        {
            if (dragging || e.mods.isPopupMenu())
                return;
            auto r = body();
            const auto k=owner.p.kind(slot);
            if (k!=Kind::amp && k!=Kind::cabinet && k!=Kind::preamp &&
                r.contains(e.position) && e.position.y > r.getBottom() - r.getHeight()*.28f &&
                std::abs(e.position.x - r.getCentreX()) < 24)
            {
                auto pid = commonId(slot, "enabled");
                owner.p.setValue(pid, 1 - owner.p.state.getRawParameterValue(pid)->load());
                repaint();
            }
            else
            {
                juce::Component::SafePointer<Impl> safe(&owner);
                int s = slot;
                juce::MessageManager::callAsync(
                    [safe, s]
                    {
                        if (safe)
                            safe->select(s);
                    });
            }
        }
        bool keyPressed(const juce::KeyPress &key) override
        {
            if (key == juce::KeyPress::leftKey)
            {
                owner.selected=slot;
                owner.p.move(slot, -1);
                return true;
            }
            if (key == juce::KeyPress::rightKey)
            {
                owner.selected=slot;
                owner.p.move(slot, 1);
                return true;
            }
            return false;
        }
    };
    ugc::ui::CabinetView cabinetView(int slot) const
    {
        ugc::ui::CabinetView result;
        if (p.kind(slot) != Kind::cabinet)
            return result;
        auto value = [&](const juce::String &key)
        { return p.state.getRawParameterValue(id(slot, Kind::cabinet, key))->load(); };
        result.speakers = 1 + (int)value("speakers");
        result.microphones = value("mic_enabled") > .5f ? 1 + (int)value("mic_count") : 0;
        for (int m = 0; m < 2; ++m)
        {
            auto prefix = "mic" + juce::String(m) + "_";
            result.types[m] = (int)value(prefix + "type");
            result.angles[m] = value(prefix + "angle");
            result.distances[m] = value(prefix + "distance");
            result.positions[m] = value(prefix + "position");
        }
        return result;
    }
    std::vector<std::unique_ptr<Tile>> tiles;
    struct Panel : juce::Component
    {
        Impl &o;
        Panel(Impl &own) : o(own) {}
        void paintDynamics(juce::Graphics &g, Kind k)
        {
            const int slot = o.selected;
            if (k == Kind::gate)
                return o.gateMonitor.paint(g, {getWidth()-313, 22, 280, getHeight()-44}, o.p, slot);
            const auto mint = juce::Colour(0xff8cf0cc), amber = juce::Colour(0xffffc474);
            const auto muted = juce::Colour(0xff95aaa7);
            const bool enabled = o.p.state.getRawParameterValue(commonId(slot, "enabled"))->load() > .5f;
            const bool listen = o.p.state.getRawParameterValue(id(slot, k, "listen"))->load() > .5f;
            float gr = enabled ? o.p.moduleReduction[slot].load() : 0;
            float peak = enabled ? o.p.reductionPeak[slot].load() : 0;
            auto area = juce::Rectangle<int>(getWidth()-279, 26, 250, getHeight()-52);
            g.setColour(juce::Colour(0xff0e1b1c));
            g.fillRoundedRectangle(area.toFloat(), 7);
            g.setColour(juce::Colour(0xff53736e));
            g.drawRoundedRectangle(area.toFloat(), 7, 1);
            area.reduce(13, 10);
            g.setFont(juce::FontOptions(11, juce::Font::bold));
            auto bar = [&](juce::Rectangle<int> row, const char *title, float db, bool reduction)
            {
                g.setColour(reduction ? amber : mint);
                g.drawText(title, row.removeFromLeft(28), juce::Justification::centredLeft);
                const float maxGR = 24.f;
                const float amount = std::clamp(reduction ? db/maxGR : (60+db)/60, 0.f, 1.f);
                g.drawText(!reduction && db <= -90 ? "-inf" : juce::String(db, 1),
                           row.removeFromRight(42), juce::Justification::centredRight);
                const float step = row.getWidth()/32.f;
                for (int i=0; i<32; ++i)
                {
                    g.setColour(i+.5f > amount*32 ? juce::Colour(0xff273939) :
                                i >= 29 ? juce::Colour(0xffff7865) : reduction ? amber : mint);
                    g.fillRect(row.getX()+i*step, row.getCentreY()-4.f, step-1.5f, 8.f);
                }
                if (reduction && peak > 0)
                {
                    g.setColour(juce::Colours::white);
                    g.fillRect(row.getX()+std::min(1.f,peak/maxGR)*row.getWidth()-1, row.getCentreY()-5.f, 2.f, 10.f);
                }
            };
            std::array<float,comp::count> values{};
            const auto &params = specs(k);
            for (size_t i=0; i<values.size(); ++i)
                values[i] = o.p.state.getRawParameterValue(id(slot,k,params[i].key))->load();
            auto header = area.removeFromTop(19);
            g.setColour(mint);
            g.drawText(!enabled ? "BYPASS" : listen ? "DETECTOR LISTEN" :
                       values[comp::topology] > .5f ? "FEEDBACK" : "FEED-FORWARD", header,
                       juce::Justification::centredLeft);
            g.setColour(amber);
            g.drawText("PK " + juce::String(peak,1) + " dB", header, juce::Justification::centredRight);
            auto meters = area.removeFromBottom(72);
            bar(meters.removeFromTop(23), "IN", juce::Decibels::gainToDecibels(o.p.dynamicsInput[slot].load(),-90.f), false);
            bar(meters.removeFromTop(23), "GR", gr, true);
            bar(meters.removeFromTop(23), "OUT", juce::Decibels::gainToDecibels(o.p.dynamicsOutput[slot].load(),-90.f), false);
            g.setColour(muted);
            g.drawText("STATIC    /    INPUT dB", area.removeFromBottom(20), juce::Justification::centred);
            auto plot = area.reduced(12, 13).toFloat();
            const float floor = values[comp::threshold] < -54 ? -84.f : -60.f;
            auto y = [&](float db){ return plot.getBottom()-plot.getHeight()*(1-db/floor); };
            for (int i = 0; i <= 5; ++i)
            {
                float x = plot.getX() + i*plot.getWidth()/5;
                float db = floor*(1-.2f*i);
                g.setColour(juce::Colour(0xff294343));
                g.drawLine(x,plot.getY(),x,plot.getBottom());
                g.drawLine(plot.getX(),y(db),plot.getRight(),y(db));
                g.setColour(muted);
                g.drawText(juce::String(juce::roundToInt(db)), (int)x-14, (int)plot.getBottom()+1, 28, 12,
                           juce::Justification::centred);
            }
            g.setColour(juce::Colour(0xff557372));
            g.drawLine({plot.getBottomLeft(), plot.getTopRight()});
            float thresholdX = plot.getX() + plot.getWidth()*(1-values[comp::threshold]/floor);
            g.setColour(amber.withAlpha(.8f));
            g.drawLine(thresholdX, plot.getY(), thresholdX, plot.getBottom(), 1.f);
            juce::Path curve;
            for (int i=0; i<=128; ++i)
            {
                const float db = floor*(1-i/128.f);
                const float x = plot.getX()+plot.getWidth()*i/128.f;
                const float py = y(std::max(floor,db-comp::staticReduction(db,values.data())));
                if (!i) curve.startNewSubPath(x,py);
                else curve.lineTo(x,py);
            }
            g.setColour(mint);
            g.strokePath(curve,juce::PathStrokeType(2.2f));
        }
        void paintPlus(juce::Graphics &g)
        {
            auto value = [&](const char *key)
            { return o.p.state.getRawParameterValue(id(o.selected, Kind::reverbPlus, key))->load(); };
            auto area = getLocalBounds().removeFromBottom(getHeight()/2).reduced(72,42);
            g.setColour(juce::Colour(0xff0d1830));
            g.fillRoundedRectangle(area.toFloat(), 6);
            area.reduce(14, 5);
            const int mode = (int)value("mode");
            const auto cyan = ugc::ui::accent(Kind::reverbPlus);
            g.setColour(cyan);
            g.setFont(juce::FontOptions(13, juce::Font::bold));
            g.drawText(specs(Kind::reverbPlus)[plus::mode].choices[mode].toUpperCase(),
                       area.removeFromLeft(85), juce::Justification::centredLeft);
            if (mode == plus::shimmer)
            {
                for (int v = 0; v < 2; ++v)
                {
                    bool active = value(v ? "voice2" : "voice1") > .5f;
                    int pitch = (int)value(v ? "pitch2" : "pitch1");
                    g.setColour(active ? (v ? juce::Colour(0xffccaaff) : cyan) : juce::Colours::grey);
                    auto interval = juce::String(pitch > 0 ? "+" : "") + juce::String(pitch) + " st";
                    g.drawText("V" + juce::String(v+1) + "    " + (active ? interval : "OFF"),
                               area.removeFromLeft(90), juce::Justification::centredLeft);
                }
                g.drawText(specs(Kind::reverbPlus)[plus::routing].choices[(int)value("routing")],
                           area, juce::Justification::centredRight);
                return;
            }
            const bool rev = mode == plus::reverse;
            const auto time = rev ? plus::windowMs(value("sync") > .5f, value("time"), (int)value("division"),
                                                    o.p.displayBpm.load()) : value("cloud_decay");
            g.drawText(juce::String(time, rev ? 1 : 2) + (rev ? " ms" : " s"),
                       area.removeFromRight(86), juce::Justification::centredRight);
            const float attack = .01f * value("attack"), release = .01f * value("release");
            const float shape = value("shape"), diffusion = value("diffusion");
            for (int i = 0; i < 64; ++i)
            {
                const float u = i / 63.f;
                const float up = attack > 0 ? std::min(1.f, u/attack) : 1.f;
                const float down = release > 0 ? std::min(1.f, (1-u)/release) : 1.f;
                const float h = rev ? down * (up + shape * (up*up*up - up))
                                    : std::exp(-2.f*u) * (.65f + .35f * (1-diffusion)*std::cos(2.7f*i));
                g.setColour(cyan.interpolatedWith(juce::Colour(0xffc9aaff),u));
                g.fillRoundedRectangle(area.getX()+u*area.getWidth(), area.getCentreY()-13*h, 2, 1+26*h, 1);
            }
        }
        void mouseUp(const juce::MouseEvent &e) override
        {
            if(!SlotDSP::nonlinear(o.p.kind(o.selected)) || e.position.y<getHeight()*.5f) return;
            for(auto &button:o.sections)
                if(button->getButtonText().startsWith(e.x<getWidth()/2?"Custom curve":"Stage 1"))
                    button->triggerClick();
        }
        void plots(juce::Graphics &g,Kind k)
        {
            const auto slot=o.selected;
            auto get=[&](const juce::String &key)
            {
                auto *v=o.p.state.getRawParameterValue(id(slot,k,key));
                return v?v->load():0.f;
            };
            auto region=getLocalBounds().removeFromBottom(getHeight()/2).reduced(54,22);
            auto left=region.removeFromLeft(region.getWidth()/2).withTrimmedRight(34);
            auto right=region.withTrimmedLeft(34);
            auto gold=juce::Colour(0xffffb53e);
            auto grid=[&](juce::Rectangle<int> &r,juce::String title,juce::String note)
            {
                auto row=r.removeFromTop(26);
                g.setFont(juce::FontOptions(16,juce::Font::bold));
                g.setColour(juce::Colour(0xfff6f2ed));
                g.drawText(title,row,juce::Justification::centredLeft);
                g.setFont(juce::FontOptions(11,juce::Font::bold));
                g.setColour(juce::Colour(0xffc6c0b8));
                g.drawText(note,row,juce::Justification::centredRight);
                r.removeFromTop(7);
                r.removeFromBottom(19);
                g.setColour(juce::Colour(0xff414042));
                for(int i=0;i<=4;++i) g.drawHorizontalLine(r.getY()+i*r.getHeight()/4,r.getX(),r.getRight());
                for(int i=0;i<=8;++i) g.drawVerticalLine(r.getX()+i*r.getWidth()/8,r.getY(),r.getBottom());
            };
            g.setColour(juce::Colour(0xff414042));
            g.drawHorizontalLine(left.getY()-10,left.getX(),right.getRight());
            if(SlotDSP::nonlinear(k))
            {
                const int shape=(int)get("s0_shape");
                float drive=get("s0_drive"),headroom=get("headroom");
                if(k!=Kind::preamp)
                {
                    const auto &profile=k==Kind::drive?pedalDrive::profile(get("drive_link")):ampGain::profile(get("amp_link"));
                    float position=get(k==Kind::amp?"amp_gain":"pedal_drive");
                    for(auto &track:profile.tracks)
                    {
                        if(track.target==pedalDrive::stage1) drive=track.applied(drive,position,k);
                        if(k==Kind::drive && track.target==pedalDrive::headroom) headroom=track.applied(headroom,position,k);
                    }
                }
                const float gain=juce::Decibels::decibelsToGain(drive-headroom);
                float points[9];
                for(int i=0;i<9;++i) points[i]=get("curve"+juce::String(i));
                const float hard=get("s0_hard"),pos=get("s0_positive"),neg=get("s0_negative"),
                            bias=get("s0_bias"),asym=get("s0_asym"),smooth=get("curve_smooth");
                auto sample=[&](float a){return SlotDSP::shape(a*gain,shape,hard,pos,neg,bias,asym,points,smooth);};
                grid(left,"Stage 1 transfer",specs(k)[11].choices[shape].toUpperCase()+"   /   EDIT CURVE");
                grid(right,"Harmonics","SINE PROBE    /    RELATIVE");
                juce::Path line;
                std::array<float,129> samples;
                float scale=.001f;
                for(int i=0;i<=128;++i)
                {
                    samples[i]=sample(i/64.f-1);
                    scale=std::max(scale,std::abs(samples[i]));
                }
                for(int i=0;i<=128;++i)
                {
                    float x=left.getX()+left.getWidth()*i/128.f,y=left.getCentreY()-samples[i]*left.getHeight()*.49f/scale;
                    if(i) line.lineTo(x,y);else line.startNewSubPath(x,y);
                }
                g.setColour(gold);
                g.strokePath(line,juce::PathStrokeType(2.6f));
                // Model a single stage at a fixed input. No extra audio tap or FFT on the render thread.
                std::array<std::complex<float>,256> signal{};
                for(int i=0;i<256;++i) signal[i]=sample(std::sin(juce::MathConstants<float>::twoPi*i/256));
                static const juce::dsp::FFT fft(8);
                std::array<std::complex<float>,256> bins{};
                fft.perform(signal.data(),bins.data(),false);
                const float unit=std::max(.0001f,std::abs(bins[1]));
                const float bw=right.getWidth()/17.f;
                for(int i=0;i<17;++i)
                {
                    float h=std::clamp(1+juce::Decibels::gainToDecibels(std::abs(bins[i+1])/unit)/80,0.f,1.f)*right.getHeight();
                    g.setColour(i?gold:juce::Colour(0xfff5f0e9));
                    float x=right.getX()+i*bw;
                    g.fillRect(x,right.getBottom()-h,bw*.72f,h);
                    if(i%2==0) g.drawText(juce::String(i+1),x,right.getBottom()+3,bw*.72f,16,juce::Justification::centred);
                }
                g.setColour(juce::Colour(0xffc6c0b8));
                g.drawText("-1",left.getX(),left.getBottom()+3,left.getWidth(),16,juce::Justification::centredLeft);
                g.drawText("0",left.getX(),left.getBottom()+3,left.getWidth(),16,juce::Justification::centred);
                g.drawText("+1",left.getX(),left.getBottom()+3,left.getWidth(),16,juce::Justification::centredRight);
            }
            else if(k==Kind::delay || k==Kind::chorus)
            {
                auto r=left.withRight(right.getRight());
                bool delay=k==Kind::delay;
                if(delay)
                {
                    auto desc=get("mode")==3?"TAP MODE":get("sync")>.5f?"SYNC":juce::String(get("time"),1)+" ms";
                    grid(r,"Feedback decay",desc+"    /    REPEAT NUMBER");
                    for(int i=0;i<12;++i)
                    {
                        float h=r.getHeight()*std::min(1.f,std::pow(std::abs(get("feedback")),(float)i));
                        int x=r.getX()+(i+.5f)*r.getWidth()/12;
                        g.setColour(gold);
                        g.fillRect((float)x-5,r.getBottom()-h,10.f,h);
                        g.drawText(juce::String(i+1),x-16,r.getBottom()+4,32,15,juce::Justification::centred);
                    }
                }
                else
                {
                    const bool sync=get("sync")>.5f;
                    const float beats[]={.25f,.5f,1,2,4,8};
                    const float rate=sync?o.p.displayBpm.load()/60/beats[std::clamp((int)get("division"),0,5)]:get("rate");
                    const bool triangle=get("wave")>.5f;
                    grid(r,"Modulation   /   1 s",juce::String(triangle?"TRIANGLE    ":"SINE    ")+juce::String(rate,2)+" Hz");
                    juce::Path wave;
                    for(int i=0;i<=512;++i)
                    {
                        const float t=i/512.f;
                        const float x=r.getX()+r.getWidth()*t;
                        const float phase=t*rate-std::floor(t*rate);
                        const float lfo=triangle?1-4*std::abs(phase-.5f):std::sin(phase*juce::MathConstants<float>::twoPi);
                        const float y=r.getCentreY()-lfo*r.getHeight()*.45f;
                        if(i)wave.lineTo(x,y);else wave.startNewSubPath(x,y);
                    }
                    g.setColour(gold);
                    g.strokePath(wave,juce::PathStrokeType(2.5f));
                }
            }
        }
        void paint(juce::Graphics &g) override
        {
            if(!o.p.present(o.selected)) return;
            auto k=o.p.kind(o.selected);
            if(k==Kind::nam)
            {
                auto r = juce::Rectangle<int>(42, getHeight()/2 - 80, 246, 111);
                g.setColour(juce::Colour(0xff10161e));
                g.fillRoundedRectangle(r.toFloat(), 7);
                r.reduce(12, 8);
                g.setColour(ui::accent(k));
                g.setFont(juce::FontOptions(12, juce::Font::bold));
                g.drawText("NEURAL AMP MODELER", r.removeFromTop(22), juce::Justification::centredLeft);
                const auto file = o.p.irName(o.selected, 0);
                g.setColour(juce::Colour(0xfff3f2ec));
                g.setFont(juce::FontOptions(16, juce::Font::bold));
                g.drawFittedText(file.isEmpty() ? "Choose a .nam file" : file, r.removeFromTop(48),
                                 juce::Justification::centredLeft, 2);
                g.setColour(ui::accent(k));
                g.setFont(juce::FontOptions(13));
                g.drawFittedText(o.p.namDetails(o.selected), r, juce::Justification::centredLeft, 1);
                return;
            }
            if(k==Kind::ir)
            {
                auto r=juce::Rectangle<int>(42,getHeight()/2-80,246,111);
                g.setColour(juce::Colour(0xff101616));
                g.fillRoundedRectangle(r.toFloat(),7);
                g.setFont(juce::FontOptions(14,juce::Font::bold));
                g.setColour(juce::Colour(0xff91dfd6));
                r.reduce(12,8);
                for(int i:{0,1})
                {
                    auto file=o.p.irName(o.selected,i);
                    g.drawText((i?"B     ":"A     ")+(file.isEmpty()?"No IR loaded":file),r.removeFromTop(45),juce::Justification::centredLeft);
                }
                return;
            }
            if(SlotDSP::nonlinear(k) || k==Kind::delay || k==Kind::chorus)
                return plots(g,k);
            if (o.p.present(o.selected) &&
                (o.p.kind(o.selected) == Kind::compressor || o.p.kind(o.selected) == Kind::gate))
                return paintDynamics(g, o.p.kind(o.selected));
            if (o.p.present(o.selected) && o.p.kind(o.selected) == Kind::reverbPlus)
                return paintPlus(g);
            if (!o.p.present(o.selected) || o.p.kind(o.selected) != Kind::reverb)
                return;
            const auto value = [&](const char *key)
            { return o.p.state.getRawParameterValue(id(o.selected, Kind::reverb, key))->load(); };
            if (value("reverb_type") == 0 && value("algorithm") == 0)
                return;
            const float mid = value("decay");
            const float seconds[] = {mid * value("low_decay"), mid,
                                     mid * value("high_decay") * (1.f - .75f * value("damping"))};
            auto display = getLocalBounds().removeFromBottom(getHeight()/2).reduced(72,42);
            g.setColour(juce::Colour(0x77281a32));
            g.fillRoundedRectangle(display.toFloat(), 6);
            display.reduce(12, 3);
            g.setColour(juce::Colour(0xfff7e0fc));
            g.setFont(juce::FontOptions(11, juce::Font::bold));
            g.drawText(value("freeze") > .5f ? "FREEZE" : "TARGET RT60",
                       display.removeFromLeft(85), juce::Justification::centredLeft);
            const char *bands[] = {"LO", "MID", "HI"};
            const int w = display.getWidth() / 3;
            for (int i = 0; i < 3; ++i)
            {
                auto band = display.removeFromLeft(w).reduced(6, 0);
                g.drawText(juce::String(bands[i]) + "  " + juce::String(seconds[i], 2) + " s",
                           band.withHeight(23), juce::Justification::centredLeft);
                const float scale = std::log1p(seconds[i]) / std::log(41.f);
                g.fillRoundedRectangle(band.getX(), band.getY() + 25.f, band.getWidth() * scale, 3.f, 1.5f);
            }
        }
    } panel{*this};
    std::vector<std::unique_ptr<Dial>> primary;
    std::vector<std::unique_ptr<juce::TextButton>> sections;
    bool fiveBand(int slot) const
    {
        return p.kind(slot) == Kind::eq && p.state.getRawParameterValue(id(slot, Kind::eq, "layout"))->load() > .5f;
    }
    ugc::ui::GateMonitor gateMonitor;
    juce::TextButton *learnNoise = nullptr, *applyNoise = nullptr;
    bool showingFive = false;
    std::unique_ptr<EqGraph> graph;
    std::unique_ptr<ugc::ui::CabinetScene> cabinetScene;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<PresetTask> presetTask;
    std::array<juce::Array<juce::File>, (size_t)Kind::count> recent;
    juce::String presetNotice;
    double noticeUntil = 0;
    std::unique_ptr<ugc::ui::ModuleHelpWindow> helpWindow;
    int selected = 3;
    int showingPlus = plus::cloud;
    bool showingPlusSync = false;
    int showingReverb = space::classic;
    bool showingSplitLevels = false;
    int showingModulationMode = modulation::chorus;
    std::vector<juce::String> primaryKeys;
    Impl(UGCProcessor &processor) : p(processor)
    {
        setLookAndFeel(&theme);
        initNavigation();
        tuner.setFont(juce::FontOptions(16));

        footer.setFont(juce::FontOptions(11));
        moduleMeters.setFont(juce::FontOptions(10));
        for (auto *c : std::initializer_list<juce::Component *>{
                 &boardLabel,   &selectedName, &footer,     &tuner,
                 &save,        &load,         &moduleMenu,  &ioLevels,
                 &tunerSetup, &moduleMeters, &qualitySetup, &ioSetup,    &on,
                 &loadA,  &loadB,      &boardView,    &panel,        &help})
            addAndMakeVisible(c);
        help.setTooltip(juce::String::fromUTF8(
            "선택한 이펙트의 노브와 설정을 설명합니다. / Open the selected effect’s control reference."));
        help.onClick = [this]
        {
            const auto kind = p.kind(selected);
            if (!p.present(selected) || !ugc::ui::helpModuleName(kind))
                return;
            if (!helpWindow)
                helpWindow = std::make_unique<ugc::ui::ModuleHelpWindow>(kind);
            else
                helpWindow->setModule(kind);
            helpWindow->showFor(*this);
        };
        addAndMakeVisible(sectionView);
        sectionView.setViewedComponent(&sectionContent, false);
        sectionView.setScrollBarsShown(false, false);
        sectionView.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::never);
        addAndMakeVisible(qualitySetup);
        qualitySetup.onClick = [this]
        { popup("Processing quality", {"$quality", "$smoothing"}, &qualitySetup); };
        boardView.setViewedComponent(&board, false);
        boardView.setScrollBarsShown(false, true);
        boardView.setScrollBarThickness(scrollHeight);
        boardView.setSingleStepSizes(32, 16);
        auto &scroll = boardView.getHorizontalScrollBar();
        scroll.setComponentID("chain-scroll");
        scroll.setName("Scroll FX chain");
        scroll.setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
        boardView.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::never);
        on.setClickingTogglesState(true);
        tunerSetup.setButtonText("TUNER");
        tuner.setJustificationType(juce::Justification::centred);
        selectedName.setFont(juce::FontOptions(16,juce::Font::bold));
        boardLabel.setFont(juce::FontOptions(12,juce::Font::bold));
        footer.setFont(juce::FontOptions(12));
        moduleMeters.setFont(juce::FontOptions(12));
        moduleMeters.setJustificationType(juce::Justification::centredRight);
        tunerSetup.onClick = [this]
        {
            juce::PopupMenu menu;
            menu.addItem(1, "Tuner detection & display ...");
            menu.addItem(2, "Guitar tuning & target notes ...");
            juce::Component::SafePointer<Impl> safe(this);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(tunerSetup),
                               [safe](int item)
                               {
                                   if (!safe)
                                       return;
                                   if (item == 1)
                                       safe->popup("Tuner",
                                                   {"$reference", "$mute", "$tuner_mode", "$tuner_min",
                                                    "$tuner_max", "$tuner_sensitivity", "$tuner_response",
                                                    "$tuner_hz"},
                                                   &safe->tunerSetup);
                                   if (item == 2)
                                       safe->popup("Guitar tuning",
                                                   {"$tuner_mode", "$tuning", "$strings", "$tuner_s1",
                                                    "$tuner_s2", "$tuner_s3", "$tuner_s4", "$tuner_s5",
                                                    "$tuner_s6", "$tuner_s7", "$tuner_s8"},
                                                   &safe->tunerSetup);
                               });
        };
        ioSetup.onClick = [this]
        {
            popup("Global input / output",
                  {"$input", "$output", "$channel_mode", "$io_reference", "$io_polarity", "$dc_block", "$dc_frequency",
                   "$io_balance", "$mono_check", "$peak_hold", "$clip_hold"},
                  &ioSetup);
        };
        endAdd.onClick = [this] { addMenu(endAdd); };
        save.onClick = [this] { choosePreset(true, false); };
        load.onClick = [this]
        {
            juce::PopupMenu menu;
            menu.addItem(1, "Open saved rig ...");
            addRecent(menu, Kind::empty);
            menu.addSeparator();
            menu.addItem(2, "Browse all factory rigs ...");
            const int origin = p.factoryOrigin();
            for (size_t group = 0; group < std::size(rigs::groups); ++group)
            {
                juce::PopupMenu sub;
                for (auto &rig : rigs::library)
                    if (rig.group == (int)group)
                        sub.addItem(10 + rig.number, rig.name, true, origin == rig.number);
                menu.addSubMenu(juce::String(rigs::groups[group]) + "    " + juce::String(sub.getNumItems()), sub);
            }
            juce::Component::SafePointer<Impl> safe(this);
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(load),
                               [safe](int item)
                               {
                                   if (!safe || safe->handleRecent(item, Kind::empty))
                                       return;
                                   if (item == 1)
                                       safe->choosePreset(false, false);
                                   else if (item == 2)
                                       safe->browseRigs();
                                   else if (item >= 10 && item < 10 + rigs::count)
                                       safe->recallRig(item - 10);
                               });
        };
        moduleMenu.setTooltip("Preset menu / save, load and reset. The name indicates the starting preset or linked profile.");
        moduleMenu.onClick = [this] { presets(); };
        loadA.onClick = [this] { chooseAsset(0); };
        loadB.onClick = [this] {
            if (p.kind(selected) == Kind::nam)
                p.clearNAM(selected);
            else
                chooseAsset(1);
        };
        rebuild();
        timerCallback();
        startTimerHz(20);
    }
    ~Impl() override
    {
        p.analysedSlot = -1;
        stopTimer();
        helpWindow.reset();
        setLookAndFeel(nullptr);
    }
    juce::TextButton tempo{"TEMPO"};
    struct MeterStrip : juce::Component
    {
        UGCProcessor &p;
        explicit MeterStrip(UGCProcessor &processor):p(processor){}
        void paint(juce::Graphics &g) override
        {
            for(int i=0;i<2;++i)
            {
                auto r=getLocalBounds().withWidth(getWidth()/2).translated(i*getWidth()/2,0).reduced(9,0);
                const bool clip=i?p.outputClip.load():p.inputClip.load();
                auto peak=juce::Decibels::gainToDecibels(i?p.outputPeak.load():p.inputPeak.load(),-90.f);
                g.setColour(juce::Colour(clip?0xffff7754:0xffe9e4da));
                g.setFont(juce::FontOptions(13,juce::Font::bold));
                g.drawText(i?"OUT":"IN",r.removeFromLeft(36),juce::Justification::centredLeft);
                g.drawText(clip?"CLIP":peak<=-90?"- inf dB":juce::String(peak,1)+" dB",r.removeFromRight(73),juce::Justification::centredRight);
                auto step=r.getWidth()/32.f;
                for(int j=0;j<32;++j)
                {
                    g.setColour(juce::Colour(peak<(-60+2*j)?0xff393937:j>29?0xffff6141:j>25?0xffffb53e:0xff93c88e));
                    g.fillRect(r.getX()+j*step,r.getCentreY()-5.f,step-1.4f,10.f);
                }
            }
        }
    } meters{p};
    int available() const
    {
        int n=0;
        for(int i=0;i<slots;++i) n+=p.kind(i)==Kind::empty;
        return n;
    }
    void gearMenu(int slot,juce::Component *target)
    {
        juce::PopupMenu m,move;
        m.addSectionHeader(slotName(slot)+"    /    Automation slot "+juce::String(slot+1));
        m.addItem(1,available()?"Duplicate":"Duplicate - no free slot",available()>0);
        m.addItem(2,"Remove from board (reserve slot)");
        for(auto &tile:tiles)
            move.addItem(10+tile->slot,"Before "+tile->caption,tile->slot!=slot);
        move.addItem(30,"End of chain");
        m.addSubMenu("Move to",move,tiles.size()>1);
        m.addSeparator();
        m.addItem(3,"Add or restore gear ...");
        juce::Component::SafePointer<Impl> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
            [safe,slot,generation=p.rigGeneration()](int r)
            {
                if(!safe || !r || safe->p.rigGeneration()!=generation || !safe->p.present(slot)) return;
                if(r==1)
                {
                    auto dest=safe->p.duplicate(slot);
                    if(dest>=0)
                    {
                        safe->voicesBySlot[dest]=safe->voicesBySlot[slot];
                        safe->selected=dest;
                    }
                    else safe->showDetail(std::make_unique<PresetProblem>("Cannot duplicate gear",juce::File{},
                          "Check the number of free slots and the 64 MiB IR limit."));
                }
                else if(r==2) safe->p.remove(slot);
                else if(r==3) safe->addMenu(safe->gear);
                else
                {
                    safe->p.placeBefore(slot,r==30?-1:r-10);
                    safe->selected=slot;
                }
            });
    }
    void chooseSlot()
    {
        juce::PopupMenu m;
        for(auto &t:tiles)
            m.addItem(t->slot+1,juce::String(t->index+1).paddedLeft('0',2)+"   "+t->caption+
                      (t->active?"":"   /   BYPASS"),true,t->slot==selected);
        m.addSeparator();
        m.addItem(50,"Add or restore gear ...");
        juce::Component::SafePointer<Impl> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(all),[safe](int r)
        {
            if(!safe || !r) return;
            if(r==50) safe->addMenu(safe->all);
            else if(safe->p.present(r-1)) safe->select(r-1);
        });
    }
    void showTab(int index)
    {
        tab=index;
        for(auto *b:{&basic,&advanced,&expert})
            b->setToggleState(b==(tab==0?&basic:tab==1?&advanced:&expert),juce::dontSendNotification);
        const bool present=p.present(selected);
        panel.setVisible(present && tab==0);
        bank.show(selected,present?tab:0,showingFive);
        resized();
        repaint();
    }
    void recallRig(int number)
    {
        p.factoryRig(number);
        noticeUntil = 0;
        refreshVoice();
    }
    void browseRigs()
    {
        showDetail(std::make_unique<ui::RigBrowser>(p.factoryOrigin(), [this](int number) { recallRig(number); }));
    }
    void initNavigation()
    {
        for(auto *b:{&basic,&advanced,&expert,&gear,&back,&forward,&sectionBack,&sectionNext,&all,&prevVoice,&nextVoice,&tempo})
            addAndMakeVisible(*b);
        for (auto *b : {&prevRig, &rigBrowser, &nextRig})
            addAndMakeVisible(*b);
        prevRig.setName("Previous rig");
        nextRig.setName("Next rig");
        rigBrowser.setName("Browse factory rigs");
        rigBrowser.setTooltip("Browse factory rigs. The name shows the starting rig, including after edits.");
        prevRig.setTooltip("Load previous factory rig and replace the full chain");
        nextRig.setTooltip("Load next factory rig and replace the full chain");
        prevRig.onClick = [this] { recallRig(rigs::step(p.factoryOrigin(), -1)); };
        nextRig.onClick = [this] { recallRig(rigs::step(p.factoryOrigin(), 1)); };
        rigBrowser.onClick = [this] { browseRigs(); };
        addAndMakeVisible(meters);
        board.setName("Signal chain");
        sectionContent.setName("Detail groups");
        board.addAndMakeVisible(endAdd);
        endAdd.setName("Add or restore FX at end of board");
        endAdd.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        sectionBack.setName("Previous detail groups");
        sectionNext.setName("Next detail groups");
        nextVoice.setName("Next preset");
        prevVoice.setName("Previous preset");
        ioLevels.setFont(juce::FontOptions(11,juce::Font::bold));
        ioLevels.setJustificationType(juce::Justification::centredRight);
        addChildComponent(bank);
        for(auto *b:{&basic,&advanced,&expert})
        {
            b->getProperties().set("tab",true);
            b->setColour(juce::TextButton::textColourOnId,juce::Colour(0xffffb53e));
        }
        basic.onClick=[this]{showTab(0);};
        advanced.onClick=[this]{showTab(1);};
        expert.onClick=[this]{showTab(2);};
        all.onClick=[this]{chooseSlot();};
        gear.onClick=[this]{gearMenu(selected,&gear);};
        save.setColour(juce::TextButton::textColourOffId,juce::Colour(0xffffb53e));
        prevVoice.onClick=[this]{presets(-1);};
        nextVoice.onClick=[this]{presets(1);};
        back.onClick=[this]{boardView.setViewPosition(boardView.getViewPositionX()-boardView.getWidth(),0);};
        forward.onClick=[this]{boardView.setViewPosition(boardView.getViewPositionX()+boardView.getWidth(),0);};
        sectionBack.onClick=[this]{sectionView.setViewPosition(sectionView.getViewPositionX()-sectionView.getWidth(),0);};
        sectionNext.onClick=[this]{sectionView.setViewPosition(sectionView.getViewPositionX()+sectionView.getWidth(),0);};
        tempo.onClick=[this]{popup("Tempo and gain",{"$bpm","$input","$output"},&tempo);};
        tempo.setTooltip("Internal tempo and global input / output gain. Host tempo has priority.");
        for(auto *b:{&prevVoice,&nextVoice}) b->setTooltip("Cycle factory presets");
        back.setTooltip("Scroll chain left");
        forward.setTooltip("Scroll chain right");
        on.setTooltip("Power / bypass selected gear");
    }
    void paint(juce::Graphics &g) override
    {
        const int w=getWidth();
        g.fillAll(juce::Colour(0xff171718));
        for(int y:{0,350})
        {
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3b3d40),0,y,juce::Colour(0xff202123),0,y+48,false));
            g.fillRect(0,y,w,y?55:64);
        }
        ugc::ui::logo(g,{21,17,94,30});
        g.setColour(juce::Colour(0xfff5f1e8));
        g.setFont(juce::FontOptions(14,juce::Font::bold));
        g.drawText("ULTRA GIG",125,13,82,19,juce::Justification::centredLeft);
        g.drawText("CHAIN",125,31,75,19,juce::Justification::centredLeft);
        if(!p.present(selected))
        {
            g.drawText("Use " + endAdd.getButtonText() + " to add or restore gear.",
                       getLocalBounds().withTrimmedTop(405), juce::Justification::centred);
            return;
        }
        ugc::ui::chassis(g,panel.getBounds().toFloat());
        g.setColour(juce::Colour(0xffeeeade));
        g.setFont(juce::FontOptions(12,juce::Font::bold));
        const int y=panel.getBounds().getCentreY()-46;
        g.drawText("IN",0,y,panel.getX(),22,juce::Justification::centred);
        g.drawText("OUT",panel.getRight(),y,w-panel.getRight(),22,juce::Justification::centred);
    }
    void resized() override
    {
        int width=getWidth(), height=getHeight();
        if(width<500 || height<500) return;
        if(detail) detail->setBounds(getLocalBounds());
        int x=217;
        const int button = std::min(120, (width - 393) / 7);
        for (auto *b : {&load, &save, &all})
        {
            b->setBounds(x,13,button,38);
            x+=button+7;
        }
        tuner.setBounds(x+4,14,width-x-4*button-46,36);
        x=width-4*(button+6)-12;
        for(auto *b:{&tempo,&ioSetup,&qualitySetup,&tunerSetup})
        {
            b->setBounds(x,13,button,38);
            x+=button+6;
        }
        prevRig.setBounds(14, 69, 29, 27);
        rigBrowser.setBounds(47, 69, 163, 27);
        nextRig.setBounds(214, 69, 29, 27);
        boardLabel.setBounds(248, 65, 112, 36);
        meters.setBounds(360, 65, width-689, 36);
        ioLevels.setBounds(width-327,65,222,36);
        back.setBounds(width-93,69,34,27);
        forward.setBounds(width-52,69,34,27);
        const bool followEnd = boardView.getViewPositionX() > 0 &&
                               boardView.getViewArea().getRight() == board.getWidth();
        boardView.setBounds(0, 102, width, boardHeight + scrollHeight);
        // The viewport scrolls. The hardware and its jacks keep their design widths.
        x = 32;
        for (auto &tile : tiles)
        {
            const int tw = ugc::ui::hardwareSize(p.kind(tile->slot)).x + jackSpace;
            tile->setBounds(x, 0, tw, boardHeight);
            x += tw;
        }
        x += 34;
        if (endAdd.isVisible())
        {
            endAdd.setBounds(tiles.empty() ? 32 : x, 28, 108, 136);
            x = endAdd.getRight() + 24;
        }
        board.setSize(std::max(width, x), boardHeight);
        if (followEnd)
            boardView.setViewPosition(board.getWidth() - width, 0);
        updateBoardArrows();
        const bool present=p.present(selected);
        for(auto *b:{&moduleMenu,&gear,&basic,&advanced,&expert,&prevVoice,&nextVoice})
            b->setVisible(present);
        x=16;
        on.setBounds(x,361,70,33);
        selectedName.setBounds(94,360,159,35);
        const int menuWidth=std::clamp(width-866,202,348);
        x=257;
        moduleMenu.setBounds(x,360,menuWidth,35);
        x+=menuWidth+6;
        prevVoice.setBounds(x,360,32,35);
        nextVoice.setBounds(x+36,360,32,35);
        gear.setBounds(x+78,360,90,35);
        x=width-415;
        basic.setBounds(x,351,88,53);
        advanced.setBounds(x+92,351,112,53);
        expert.setBounds(x+208,351,88,53);
        help.setBounds(width-106,360,88,35);
        const int edge=width/18;
        auto bounds=juce::Rectangle<int>(edge,416,width-edge*2,height-416-76);
        panel.setBounds(bounds);
        bank.setBounds(bounds);
        int sy=height-67;
        sectionView.setVisible(present);
        sectionView.setBounds(edge+36,sy,width-2*edge-72,30);
        int displayed=std::max(1,std::min(sectionView.getWidth()/140,(int)sections.size()));
        const int sw=std::min(171,sectionView.getWidth()/displayed);
        if((int)sections.size()<=displayed) x=std::max(0,(sectionView.getWidth()-sw*(int)sections.size())/2);
        x=0;
        for(auto &button:sections)
        {
            button->setBounds(x,0,sw-5,29);
            x+=sw;
        }
        sectionContent.setSize(x,30);
        sectionBack.setVisible(present && x>sectionView.getWidth());
        sectionNext.setVisible(sectionBack.isVisible());
        sectionBack.setBounds(edge,sy,30,29);
        sectionNext.setBounds(width-edge-30,sy,30,29);
        int w=bounds.getWidth(), h=bounds.getHeight();
        auto k=p.kind(selected);
        bool ir=present && tab==0 && k==Kind::ir;
        const bool nam = present && tab == 0 && k == Kind::nam;
        loadA.setButtonText(nam ? "LOAD NAM" : "LOAD MIC A IR");
        loadB.setButtonText(nam ? "CLEAR" : "LOAD MIC B IR");
        loadA.setVisible(ir || nam);
        loadB.setVisible(ir || nam);
        if(ir || nam)
        {
            loadA.setBounds(edge+42,bounds.getCentreY()+47,118,28);
            loadB.setBounds(edge+170,bounds.getCentreY()+47,118,28);
        }
        if(graph) graph->setBounds(30,16,w-60,116);
        if(cabinetScene) cabinetScene->setBounds(30,24,(int)(w*.44f)-30,h-48);
        auto cells=[&](int left,int right,int top,int bottom,int columns,int rows)
        {
            int cw=(w-left-right)/columns, ch=(h-top-bottom)/rows;
            for(int i=0;i<(int)primary.size();++i)
                primary[i]->setBounds(left+i%columns*cw+3,top+i/columns*ch,cw-6,ch-4);
        };
        if(k==Kind::eq) cells(36,36,showingFive?34:138,30,showingFive?5:6,1);
        else if(k==Kind::compressor || k==Kind::gate) cells(32,k==Kind::gate?330:300,28,22,4,2);
        else if(k==Kind::nam) cells(313,29,32,32,3,1);
        else if(k==Kind::cabinet || k==Kind::ir) cells(k==Kind::ir?324:(int)(w*.46f),29,24,20,3,2);
        else if(!primary.empty())
            cells(45,45,28,h/2,(int)primary.size(),1);
        footer.setBounds(14,height-32,width-405,27);
        moduleMeters.setBounds(width-384,height-32,370,27);
        if(detail) detail->toFront(false);
    }
    struct DetailOverlay : juce::Component
    {
        std::unique_ptr<juce::Component> content;
        juce::TextButton close{"CLOSE"};
        std::function<void()> dismiss;
        juce::Component::SafePointer<juce::Component> companion;
        DetailOverlay(std::unique_ptr<juce::Component> c, std::function<void()> done, juce::Component *help)
            : content(std::move(c)), dismiss(std::move(done)), companion(help)
        {
            addAndMakeVisible(*content);
            addAndMakeVisible(close);
            close.onClick = dismiss;
            setWantsKeyboardFocus(true);
        }
        bool canModalEventBeSentToComponent(const juce::Component *target) override
        {
            return companion != nullptr && target != nullptr &&
                   (target == companion.getComponent() || companion->isParentOf(target));
        }
        void paint(juce::Graphics &g) override
        {
            g.fillAll(juce::Colours::black.withAlpha(.58f));
            auto r =
                content->getBounds().toFloat().expanded(10, 10).withBottom((float)close.getBottom() + 10);
            g.setColour(juce::Colour(0xff344044));
            g.fillRoundedRectangle(r, 10);
            g.setColour(juce::Colour(0xff68716b));
            g.drawRoundedRectangle(r, 10, 1);
        }
        void resized() override
        {
            content->setTopLeftPosition((getWidth() - content->getWidth()) / 2,
                                        (getHeight() - content->getHeight() - 44) / 2);
            close.setBounds(content->getRight() - 100, content->getBottom() + 8, 100, 27);
        }
        void mouseDown(const juce::MouseEvent &) override
        {
            dismiss();
        }
        bool keyPressed(const juce::KeyPress &k) override
        {
            if (k == juce::KeyPress::escapeKey)
            {
                dismiss();
                return true;
            }
            return false;
        }
    };
    std::unique_ptr<DetailOverlay> detail;
    void showDetail(std::unique_ptr<juce::Component> content)
    {
        juce::Component::SafePointer<Impl> safe(this);
        detail = std::make_unique<DetailOverlay>(
            std::move(content),
            [safe]
            {
                juce::MessageManager::callAsync(
                    [safe]
                    {
                        if (safe)
                            safe->detail.reset();
                    });
            },
            helpWindow.get());
        addAndMakeVisible(*detail);
        detail->setBounds(getLocalBounds());
        detail->toFront(true);
        detail->enterModalState(true, nullptr, false);
    }
    void popup(juce::String title, std::vector<juce::String> keys, juce::Component *)
    {
        showDetail(std::make_unique<PopupControls>(p, selected, title, keys));
    }
    void popup3D()
    {
        showDetail(std::make_unique<ugc::ui::CabinetMicEditor>(p, selected));
    }
    void section(juce::String title, std::vector<juce::String> keys)
    {
        if (keys.empty())
            return;
        auto button = std::make_unique<juce::TextButton>(title + " ...");
        auto *ptr = button.get();
        button->onClick = [this, title, keys, ptr] { popup(title, keys, ptr); };
        sectionContent.addAndMakeVisible(*button);
        sections.push_back(std::move(button));
    }
    juce::String slotName(int s) const
    {
        auto k=p.kind(s);
        const char *labels[]={"Empty","EQ","Comp","Drive","Amp","Cab","Preamp","IR / WAV","Delay","Phase","Reverb","Gate","Reverb+","NAM"};
        static_assert(std::size(labels) == (size_t)Kind::count);
        int n=0,index=0;
        for(int i=0;i<slots;++i)
            if(p.present(i) && p.kind(i)==k)
            {
                if(i==s) index=n;
                ++n;
            }
        return juce::String(labels[(int)k])+(n>1?" "+juce::String::charToString('A'+index):"");
    }
    void select(int s)
    {
        if (s < 0 || s >= slots || !p.present(s))
            return;
        selected = s;
        rebuild();
    }
    void updateBoardArrows()
    {
        back.setEnabled(boardView.getViewPositionX() > 0);
        forward.setEnabled(boardView.getViewArea().getRight() < board.getWidth());
    }
    void revealSelection()
    {
        const auto view = boardView.getViewArea();
        if (view.isEmpty()) return;
        for (auto &tile : tiles)
            if (tile->slot == selected)
            {
                const int left = tile->index == 0 ? 0 : tile->getX();
                const int right = tile == tiles.back() ? board.getWidth() : tile->getRight();
                boardView.setViewPosition(std::clamp(view.getX(), right - view.getWidth(), left), 0);
                updateBoardArrows();
                break;
            }
    }
    void rebuild(bool keepDetail = false)
    {
        if (!keepDetail && detail && dynamic_cast<PresetProblem *>(detail->content.get()) == nullptr &&
            dynamic_cast<ui::RigBrowser *>(detail->content.get()) == nullptr)
            detail.reset();
        tiles.clear();
        primary.clear();
        learnNoise = applyNoise = nullptr;
        gateMonitor = {};
        sections.clear();
        graph.reset();
        cabinetScene.reset();
        onAttachment.reset();
        if (!p.present(selected))
            for (int s : p.order())
                if (p.present(s))
                {
                    selected = s;
                    break;
                }
        for (int s : p.order())
            if (p.present(s))
            {
                auto tile = std::make_unique<Tile>(*this, s);
                tile->index=(int)tiles.size();
                tile->caption=slotName(s);
                tile->sync();
                board.addAndMakeVisible(*tile);
                tiles.push_back(std::move(tile));
            }
        const int freeSlots = available();
        const bool full = tiles.size() == slots;
        endAdd.setVisible(!full);
        endAdd.setButtonText(freeSlots ? "ADD FX" : "RESTORE");
        endAdd.toFront(false);
        endAdd.setTooltip(freeSlots ? "Add an effect at the end or restore removed gear"
                                    : "Restore a reserved effect");
        boardLabel.setText(juce::String((int)tiles.size())+" / 16   +"+juce::String(freeSlots)+" free",juce::dontSendNotification);
        if(previousSlot!=selected) sectionView.setViewPosition(0,0);
        previousSlot=selected;
        primaryKeys.clear();
        auto k = p.kind(selected);
        showingFive = fiveBand(selected);
        p.analysedSlot = k == Kind::eq && !showingFive && p.present(selected) ? selected : -1;
        help.setVisible(p.present(selected) && ugc::ui::helpModuleName(k));
        if (helpWindow && helpWindow->isVisible())
        {
            if (help.isVisible())
                helpWindow->setModule(k);
            else
                helpWindow->closeButtonPressed();
        }
        int ordinal=0;
        for(const auto &tile:tiles) if(tile->slot==selected) ordinal=tile->index+1;
        selectedName.setText(!p.present(selected)?"EMPTY BOARD":
                            juce::String(ordinal).paddedLeft('0',2)+"  /  "+slotName(selected).toUpperCase(),juce::dontSendNotification);
        selectedName.setTooltip("Automation slot "+juce::String(selected+1));
        on.setVisible(p.present(selected));
        if (!p.present(selected))
        {
            showTab(0);
            return;
        }
        onAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            p.state, commonId(selected, "enabled"), on);
        moduleMenu.setButtonText(k == Kind::gate ? "GATE PRESETS"
                                 : k == Kind::compressor ? "COMP PRESETS"
                                 : k == Kind::reverbPlus ? "FX PRESETS"
                                 : k == Kind::reverb ? "VERB PRESETS"
                                 : k == Kind::delay     ? "DELAY PRESETS"
                                 : k == Kind::amp       ? "AMP PRESETS"
                                 : k == Kind::cabinet ? "CAB PRESETS"
                                 : k == Kind::preamp  ? "PREAMP PRESETS"
                                                      : "PRESET");
        showingSplitLevels = hasSplitLevels(k) &&
                            p.state.getRawParameterValue(id(selected, k, "level_mode"))->load() > .5f;
        primaryKeys.clear();
        switch (k)
        {
        case Kind::eq:
            if (showingFive)
                for (auto &band : graphic::bands)
                    primaryKeys.push_back(band.key);
            else
                for (int b = 0; b < 6; ++b)
                    primaryKeys.push_back("b" + juce::String(b) + "_gain");
            break;
        case Kind::amp:
            primaryKeys = {p.state.getRawParameterValue(id(selected, k, "amp_link"))->load() > 0 ? "amp_gain" : "s0_drive",
                           "bass", "mid", "treble", "harm_amount", "master", "@output"};
            break;
        case Kind::drive:
            primaryKeys = {p.state.getRawParameterValue(id(selected, k, "drive_link"))->load() > 0 ? "pedal_drive" : "s0_drive",
                           "bass","mid","treble","@mix","@output"};
            break;
        case Kind::preamp:
            primaryKeys = {"s0_drive", "harm_amount", "headroom", "bass", "treble", "@mix", "@output"};
            break;
        case Kind::cabinet:
            primaryKeys = {"speakers", "mic_enabled", "mic_count", "hp", "lp", "@output"};
            break;
        case Kind::nam:
            primaryKeys = {"@input", "@mix", "@output"};
            break;
        case Kind::ir:
            primaryKeys = {"balance", "a_gain", "b_gain", "hp", "lp", "@mix"};
            break;
        case Kind::compressor:
            primaryKeys = {"threshold", "ratio", "attack", "release", "preserve", "sustain", "makeup", "@mix"};
            break;
        case Kind::gate:
            primaryKeys = {"threshold", "ratio", "attack", "release", "hold", "range", "pick", "preserve"};
            break;
        case Kind::delay:
            primaryKeys = {"time", "feedback", "sync", "division", "duck"};
            if (showingSplitLevels)
                primaryKeys.push_back("dry");
            primaryKeys.push_back("@mix");
            break;
        case Kind::chorus:
            showingModulationMode = (int)p.state.getRawParameterValue(id(selected, k, "mod_mode"))->load();
            if (showingModulationMode == modulation::phaser)
                primaryKeys = {"mod_mode", "rate", "phaser_centre", "phaser_sweep", "feedback", "@mix"};
            else if (showingModulationMode == modulation::flanger)
                primaryKeys = {"mod_mode", "rate", "flanger_delay", "flanger_sweep", "feedback", "@mix"};
            else
                primaryKeys = {"mod_mode", "rate", "depth", "voices", "width", "@mix"};
            break;
        case Kind::reverbPlus:
            showingPlus = (int)p.state.getRawParameterValue(id(selected, k, "mode"))->load();
            showingPlusSync = p.state.getRawParameterValue(id(selected, k, "sync"))->load() > .5f;
            if (showingPlus == plus::cloud)
                primaryKeys = {"mode", "cloud_decay", "predelay", "diffusion", "mod"};
            else if (showingPlus == plus::shimmer)
                primaryKeys = {"mode", "shimmer_decay", "pitch1", "pitch2", "amount"};
            else
                primaryKeys = {"mode", showingPlusSync ? "division" : "time", "sync", "shape", "forward"};
            if (showingSplitLevels) primaryKeys.push_back("dry");
            primaryKeys.push_back("@mix");
            break;
        case Kind::reverb:
            showingReverb = (int)p.state.getRawParameterValue(id(selected, k, "reverb_type"))->load();
            primaryKeys = {"reverb_type", "size", "decay", "predelay"};
            if (showingReverb == space::classic)
                primaryKeys.insert(primaryKeys.begin() + 1, "algorithm");
            else if (showingReverb == space::spring)
                primaryKeys.push_back("dwell");
            else
                primaryKeys.push_back(showingReverb == space::plate ? "tank_diffusion" : "diffusion");
            if (showingSplitLevels)
                primaryKeys.push_back("dry");
            primaryKeys.push_back("@mix");
            break;
        default:
            break;
        }
        for (auto key : primaryKeys)
        {
            auto pid = key.startsWith("@") ? commonId(selected, key.substring(1)) : id(selected, k, key);
            juce::String label = key.startsWith("@") ? key.substring(1).toUpperCase() : key;
            for (auto &s : specs(k))
                if (s.key == key)
                {
                    label = s.name;
                    if (label.startsWith("Stage 1 / "))
                        label = label.substring(10);
                }
            if (k == Kind::compressor)
            {
                if (key == "threshold" || key == "makeup" || key == "sustain") label += " (dB)";
                if (key == "attack" || key == "release") label += " (ms)";
                if (key == "ratio") label = "Ratio (x:1)";
            }
            if (k == Kind::gate)
            {
                if (key == "threshold") label = "Threshold (dB)";
                if (key == "range") label = "Range (dB)";
                if (key == "attack" || key == "hold" || key == "release") label += " (ms)";
            }
            if (k == Kind::eq && !showingFive)
            {
                int band = key.substring(1, 2).getIntValue();
                float freq =
                    p.state.getRawParameterValue(id(selected, k, "b" + juce::String(band) + "_freq"))->load();
                label =
                    (freq >= 1000 ? juce::String(freq / 1000, 1) + " kHz" : juce::String(freq, 0) + " Hz");
            }
            if (k == Kind::reverb)
            {
                if (key == "decay") label = "Decay (s)";
                if (key == "predelay") label = "Pre-delay (ms)";
                if (key == "tank_diffusion") label = "Tank diffusion";
            }
            if (key == "amp_gain") label = "Gain";
            if (key == "s0_drive" && (k==Kind::amp || k==Kind::drive)) label = "Stage 1 Drive";
            if (key == "pedal_drive")
                label = "Drive";
            if (showingSplitLevels && key == "@mix")
                label = "Wet";
            std::unique_ptr<Dial> dial;
            if (k == Kind::delay && key == "division")
                dial = std::make_unique<DelayDivisionDial>(p, selected);
            else
                dial = std::make_unique<Dial>(p, pid, label, k == Kind::eq);
            if ((hasSplitLevels(k) && (key == "dry" || key == "@mix")) ||
                (k == Kind::gate && (key == "pick" || key == "preserve")) ||
                (k == Kind::compressor && (key == "preserve" || key == "@mix")))
                dial->displayPercent();
            dial->slider.setColour(juce::Slider::thumbColourId,juce::Colour(0xffffb53e));
            if (k == Kind::drive || k == Kind::amp)
                dial->watchLinkedControl(p, selected, key);
            if (key == "amp_gain")
                dial->slider.setTooltip("Amp Gain (0 to 10). 5 restores your edited base tone.");
            if (k == Kind::drive)
            {
                juce::String help;
                if (key == "pedal_drive")
                    help = "Pedal Drive (0 to 10). 5 restores the edited base tone. See Pedal Drive for the profile.";
                if (key == "s0_drive")
                    help = "First-stage input gain: drives clipping harder. Stage 1 must be enabled.";
                if (key == "harm_amount")
                    help = "Amount of separately generated harmonics, added after the stage tone controls.";
                if (key == "bass")
                    help = "Post-stage low shelf on the clipped path. Set its frequency in Tone & routing.";
                if (key == "mid")
                    help = "Post-stage bell EQ on the clipped path. Set frequency and Q in Tone & routing.";
                if (key == "treble")
                    help = "Post-stage high shelf on the clipped path. Set its frequency in Tone & routing.";
                if (key == "harm_grain")
                    help = "Higher-order harmonic character. Requires Harmonics above zero.";
                if (key == "focus_gain")
                    help = "Pre-emphasis into saturation. Set frequency, width and post correction in Drive "
                           "focus.";
                if (key == "clip_blend")
                    help = "Blend of the stage/tone path with its pre-stage input. Separate from harmonic "
                           "amount and module Mix.";
                if (key == "@mix")
                    help = "Whole-module processed signal versus latency-aligned dry input.";
                if (key == "@output")
                    help = "Final module output trim, after processing and dry/wet mixing.";
                dial->slider.setTooltip(help);
            }
            dial->label.setFont(juce::FontOptions(16,juce::Font::bold));
            if (k==Kind::drive || k==Kind::amp || k==Kind::preamp)
            {
                if(key=="@mix") dial->displayPercent();
                if(key=="@output") dial->label.setText("Level",juce::dontSendNotification);
                if(key=="@mix") dial->label.setText("Mix",juce::dontSendNotification);
                if(key=="mid") dial->label.setText("Middle",juce::dontSendNotification);
            }
            if (showingFive)
            {
                auto &band = graphic::bands[primary.size()];
                dial->label.setFont(juce::FontOptions(16.f, juce::Font::bold));
                dial->label.setText(label.toUpperCase(), juce::dontSendNotification);
                dial->applied.setFont(juce::FontOptions(12.f));
                dial->applied.setColour(juce::Label::textColourId, juce::Colour(0xfff5c573));
                dial->applied.setJustificationType(juce::Justification::centred);
                dial->applied.setText(band.frequency, juce::dontSendNotification);
                dial->addAndMakeVisible(dial->applied);
                auto &slider = dial->slider;
                slider.getProperties().set("graphicEQ", true);
                slider.textFromValueFunction = [](double dB)
                {
                    return (dB >= .05 ? "+" : "") + juce::String(std::abs(dB) < .05 ? 0. : dB, 1) + " dB";
                };
                slider.valueFromTextFunction = [](const juce::String &v) { return v.getDoubleValue(); };
                slider.updateText();
            }
            panel.addAndMakeVisible(*dial);
            primary.push_back(std::move(dial));
        }
        std::vector<juce::String> grouped;
        auto group = [&](juce::String title, std::vector<juce::String> keys)
        {
            std::vector<juce::String> valid;
            for (auto key : keys)
                if (p.state.getParameter(id(selected, k, key)))
                {
                    valid.push_back(key);
                    grouped.push_back(key);
                }
            section(title, valid);
        };
        if (hasSplitLevels(k))
        {
            auto levelButton = std::make_unique<juce::TextButton>(
                showingSplitLevels ? "Combine Dry / Wet" : "Separate Dry / Wet");
            levelButton->setTooltip(showingSplitLevels
                ? "Keep both levels and control the balance with one Mix knob."
                : "Keep the current balance and adjust Dry and Wet independently.");
            levelButton->onClick = [this, slot = selected, separate = !showingSplitLevels]
            {
                p.setLevelsSeparate(slot, separate);
            };
            sectionContent.addAndMakeVisible(*levelButton);
            sections.push_back(std::move(levelButton));
        }
        if (showingFive)
        {
            auto flat = std::make_unique<juce::TextButton>("Flat / 0 dB");
            flat->onClick = [this] { p.factoryModule(selected, 0); };
            sectionContent.addAndMakeVisible(*flat);
            sections.push_back(std::move(flat));
        }
        else if (k == Kind::eq)
        {
            graph = std::make_unique<EqGraph>(p, selected);
            graph->bandClicked = [this](int b) { eqBand(b); };
            panel.addAndMakeVisible(*graph);
            auto editBands = std::make_unique<juce::TextButton>("Add / remove band ...");
            auto *target = editBands.get();
            editBands->onClick = [this, target]
            {
                juce::PopupMenu menu;
                for (int b = 0; b < 6; ++b)
                {
                    bool on =
                        p.state.getRawParameterValue(id(selected, Kind::eq, "b" + juce::String(b) + "_on"))
                            ->load() > .5f;
                    menu.addItem(b + 1,
                                 juce::String(on ? "Remove band " : "Add band ") + juce::String(b + 1));
                }
                juce::Component::SafePointer<Impl> safe(this);
                int slot = selected;
                menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                                   [safe, slot](int item)
                                   {
                                       if (!safe || item < 1)
                                           return;
                                       auto prefix = "b" + juce::String(item - 1) + "_";
                                       auto key = id(slot, Kind::eq, prefix + "on");
                                       bool enabled = safe->p.state.getRawParameterValue(key)->load() > .5f;
                                       safe->p.setValue(key, enabled ? 0.f : 1.f);
                                       if (enabled)
                                           safe->p.setValue(id(slot, Kind::eq, prefix + "solo"), 0);
                                   });
            };
            sectionContent.addAndMakeVisible(*editBands);
            sections.push_back(std::move(editBands));
            group("Analyzer & range", {"analyzer", "analyzer_floor", "analyzer_average", "graph_range"});
            for (int b = 0; b < 6; ++b)
            {
                std::vector<juce::String> keys;
                for (auto suffix : {"on", "shape", "freq", "gain", "q", "solo", "slope", "shelf"})
                    keys.push_back("b" + juce::String(b) + "_" + suffix);
                group("Band " + juce::String(b + 1), keys);
            }
        }
        else if (SlotDSP::nonlinear(k))
        {
            for (int st = 0; st < 4; ++st)
            {
                std::vector<juce::String> keys;
                for (auto &s : specs(k))
                    if (s.key.startsWith("s" + juce::String(st) + "_"))
                        keys.push_back(s.key);
                group("Stage " + juce::String(st + 1), keys);
            }
            if (k == Kind::drive)
                group("Pedal Drive", {"drive_link", "pedal_drive"});
            if (k == Kind::amp)
                group("Amp Gain", {"amp_link", "amp_gain"});
            if (hasCharacter(k))
            {
                group("Harmonic character", {"harm_amount", "harm_drive", "harm_even", "harm_odd",
                                             "harm_grain", "harm_hp", "harm_lp", "clip_blend"});
                group("Drive focus", {"focus_freq", "focus_gain", "focus_q", "focus_recover", "headroom"});
                group("Touch & texture", {"touch", "touch_reference", "sag", "sag_attack", "sag_release",
                                          "edge_smooth", "edge_time"});
            }
            group("Tone & routing", {"stages", "bass", "mid", "treble", "bassfreq", "treblefreq", "midfreq",
                                     "midq", "tonepos", "tone_stage"});
            group("Input shaping", {"hp", "lp", "pre_bass", "pre_mid", "pre_treble", "pre_midfreq",
                                    "pre_midq", "tight_freq", "tight", "bright_freq", "bright"});
            group("Output & clean EQ", {"posthp", "postlp", "post_bass", "post_mid", "post_treble",
                                        "post_midfreq", "post_midq", "clean_hp", "clean_lp"});
            if (k == Kind::amp)
                group("Master stage", {"master", "master_shape", "master_hard", "master_bias", "master_asym",
                                       "master_positive", "master_negative", "master_blend", "presence",
                                       "presence_freq", "depth", "depth_freq"});
            std::vector<juce::String> keys;
            for (int j = 0; j < 9; ++j)
                keys.push_back("curve" + juce::String(j));
            keys.push_back("curve_smooth");
            group("Custom curve", keys);
        }
        else if (k == Kind::compressor)
        {
            group("Detector", {"topology", "source", "listen", "link", "rms", "rms_window", "sc_hp", "sc_lp"});
            group("Curve & timing", {"knee", "range", "contour", "hold", "attack_curve", "release_curve"});
            group("Release", {"recovery", "slow_time", "memory", "auto_release"});
            group("Colour", {"colour", "headroom", "harmonics", "tone"});
            group("Auto makeup", {"auto_makeup", "compensation", "auto_depth"});
        }
        else if (k == Kind::gate)
        {
            group("Envelope", {"response", "mode", "hysteresis", "knee", "attack_curve", "release_curve", "adaptive", "makeup"});
            group("Detector", {"source", "listen", "link", "rms", "rms_window", "tracking"});
            group("Detector filters", {"sc_hp", "sc_lp", "focus_freq", "emphasis"});
            auto action = [&](const char *title)
            {
                auto button = std::make_unique<juce::TextButton>(title);
                auto *ptr = button.get();
                sectionContent.addAndMakeVisible(*button);
                sections.push_back(std::move(button));
                return ptr;
            };
            learnNoise = action("Learn noise");
            learnNoise->setEnabled(p.gateMeters[selected].phase.load() != gate::idle);
            applyNoise = action("Apply threshold");
            applyNoise->setEnabled(false);
            learnNoise->onClick = [this]
            {
                if (gateMonitor.learning()) gateMonitor = {};
                else
                {
                    gateMonitor.start();
                    gateMonitor.sequence = p.gateMeters[selected].sequence.load();
                }
                applyNoise->setEnabled(false);
            };
            applyNoise->onClick = [this]
            {
                if (!gateMonitor.ready() || p.kind(selected) != Kind::gate) return;
                const float hyst = p.state.getRawParameterValue(id(selected,Kind::gate,"hysteresis"))->load();
                p.setValue(id(selected,Kind::gate,"threshold"), gateMonitor.suggested(hyst));
            };
        }
        else if (k == Kind::ir)
        {
            group("Mic A", {"a_gain", "a_polarity", "a_offset", "a_pan", "a_mute", "a_solo"});
            group("Mic B", {"b_gain", "b_polarity", "b_offset", "b_pan", "b_mute", "b_solo"});
            group("IR editing", {"start", "length", "fade_in", "fade", "normalize", "mapping", "engine"});
        }
        else if (k == Kind::cabinet)
        {
            cabinetScene = std::make_unique<ugc::ui::CabinetScene>(p, selected, true);
            cabinetScene->onOpen = [this] { popup3D(); };
            panel.addAndMakeVisible(*cabinetScene);
            auto button = std::make_unique<juce::TextButton>("3D mic placement ...");
            button->onClick = [this] { popup3D(); };
            sectionContent.addAndMakeVisible(*button);
            sections.push_back(std::move(button));
            group("Mic A", {"mic_response", "mic0_type", "mic0_angle", "mic0_distance", "mic0_position",
                            "mic0_level", "mic0_pan", "mic0_polarity", "mic0_azimuth", "mic0_speaker",
                            "mic0_proximity", "mic0_offaxis"});
            group("Mic B", {"mic_response", "mic1_type", "mic1_angle", "mic1_distance", "mic1_position",
                            "mic1_level", "mic1_pan", "mic1_polarity", "mic1_azimuth", "mic1_speaker",
                            "mic1_proximity", "mic1_offaxis"});
            group("Cone placement", {"edge_loss", "edge_roll"});
            group("Speaker cuts", {"hp", "hp_slope", "lp", "lp_slope"});
            group("Resonance", {"resfreq", "resgain", "resq"});
            group("Speaker voicing", {"midfreq", "midgain", "midq", "notchfreq", "notchgain", "notchq",
                                      "highfreq", "highgain", "highq"});
            group("Extra resonance", {"extra0_on", "extra0_freq", "extra0_gain", "extra0_q"});
            group("Extra notch", {"extra1_on", "extra1_freq", "extra1_gain", "extra1_q"});
        }
        else if (k == Kind::delay)
        {
            grouped.push_back("triplet_division");
            grouped.push_back("level_mode");
            grouped.push_back("dry");
            grouped.push_back("linked_level");
            group("Timing & routing", {"mode", "independent", "right_time", "offset", "time_mode", "taps"});
            group("Tape motion", {"wow_depth", "wow_rate", "flutter_depth", "flutter_rate"});
            group("First echo", {"echo_path", "first_hp", "first_lp", "first_drive", "first_shape"});
            group("Repeats & colour",
                  {"feedback_limit", "cross", "hp", "lp", "drive", "sat_shape", "width", "freeze", "trails"});
            group("Ducking", {"duck_mode", "duck", "duck_threshold", "duck_attack", "duck_release"});
            for (int tap = 0; tap < 4; ++tap)
            {
                auto pre = "tap" + juce::String(tap) + "_";
                group("Tap " + juce::String(tap + 1), {pre + "division", pre + "time", pre + "level", pre + "pan"});
            }
        }
        else if (k == Kind::chorus)
        {
            if (showingModulationMode == modulation::chorus)
            {
                group("Voices & filtering", {"base", "phase", "spread", "feedback", "hp", "lp"});
                group("Motion & sync", {"wave", "sync", "division", "rate_spread", "depth_spread"});
                for (int voice = 0; voice < 4; ++voice)
                {
                    auto pre = "v" + juce::String(voice) + "_";
                    group("Voice " + juce::String(voice + 1),
                          {pre + "phase", pre + "delay", pre + "level", pre + "pan"});
                }
            }
            else
            {
                group("Motion & sync", {"wave", "phase", "sync", "division"});
                group("Stereo & filtering", {"width", "hp", "lp"});
            }
        }
        else if (k == Kind::reverbPlus)
        {
            if (showingPlus == plus::cloud)
                group("Cloud texture", {"tank", "low_end", "tone", "rate", "phase"});
            else if (showingPlus == plus::shimmer)
            {
                group("Pitch voices", {"voice1", "cents1", "voice2", "cents2", "balance"});
                group("Pitch routing", {"routing", "feedback", "pitch_hp", "pitch_lp"});
            }
            else
                group("Reverse envelope", {"attack", "release", "crossfade", "reverse_decay"});
            group("Wet & trails", {"width", "hp", "lp", "trails"});
            group("Ducking", {"duck", "threshold", "duck_attack", "duck_release"});
        }
        else if (k == Kind::reverb)
        {
            if (showingReverb == space::spring)
                group("Spring tank", {"springs", "dispersion", "drip", "damping", "width"});
            else if (showingReverb == space::plate)
                group("Plate tank", {"diffusion", "build_up", "damping", "width"});
            else
            {
                std::vector<juce::String> tail{"damping", "density", "build_up", "width"};
                tail.push_back(showingReverb == space::classic ? "diffusion" : "rise_shape");
                group("Tail & diffusion", tail);
                group("Early reflections", {"early_level", "early_pattern", "early_spread", "late_blend"});
            }
            if (showingReverb != space::classic && showingReverb != space::spring)
                group("Motion", {"mod_rate", "mod_depth"});
            group("Freeze & trails", {"freeze", "trails"});
            group("Decay bands", {"low_decay", "low_cross", "high_decay", "high_cross"});
            group("Filtering", {"input_hp", "input_lp", "hp", "lp"});
            group("Ducking", {"duck_mode", "duck", "duck_threshold", "duck_attack", "duck_release"});
        }
        std::vector<juce::String> other;
        for (auto &s : specs(k))
            if (!(k == Kind::eq && (showingFive || s.version >= 20)) &&
                std::find(primaryKeys.begin(), primaryKeys.end(), s.key) == primaryKeys.end() &&
                std::find(grouped.begin(), grouped.end(), s.key) == grouped.end())
                other.push_back(s.key);
        if (k != Kind::chorus && k != Kind::reverb && k != Kind::reverbPlus)
            group("More controls", other);
        if (hasSplitLevels(k))
        {
            std::vector<juce::String> keys{"@input", "@output", "@polarity"};
            if (k == Kind::reverb || k == Kind::reverbPlus)
                keys.push_back("wet_trim");
            if (!showingSplitLevels)
                keys.push_back("linked_level");
            section("Input / output", keys);
        }
        else
            section("Input / output", {"@input", "@output", "@mix", "@polarity"});
        prevVoice.setEnabled(!usesAsset(k));
        nextVoice.setEnabled(!usesAsset(k));
        refreshVoice();
        showTab(tab);
        revealSelection();
        repaint();
    }
    void eqBand(int band)
    {
        std::vector<juce::String> keys;
        for (auto suffix : {"on", "shape", "freq", "gain", "q", "solo", "slope", "shelf"})
            keys.push_back("b" + juce::String(band) + "_" + suffix);
        popup("EQ / BAND " + juce::String(band + 1), keys, graph.get());
    }
    void addMenu(juce::Component &anchor)
    {
        juce::PopupMenu menu;
        auto free=available();
        menu.addSectionHeader(free?juce::String(free)+" free slots":"All 16 slots are assigned");
        if(free)
            for (int k = 1; k < (int)Kind::count; ++k)
                menu.addItem(k, name((Kind)k));
        else
            menu.addItem(99,"Remove reserves the slot for automation",false);
        juce::PopupMenu restore;
        for (int s = 0; s < slots; ++s)
            if (!p.present(s) && p.kind(s) != Kind::empty)
                restore.addItem(100 + s, "Slot " + juce::String(s + 1) + " / " + name(p.kind(s)));
        if (restore.getNumItems())
            menu.addSubMenu("Restore removed gear", restore);
        juce::Component::SafePointer<Impl> safe(this);
        menu.showMenuAsync(
            juce::PopupMenu::Options().withTargetComponent(anchor),
            [safe,generation=p.rigGeneration()](int r)
            {
                if (!safe || r == 0 || generation!=safe->p.rigGeneration()) return;
                if (r >= 100 && r < 100+slots)
                {
                    safe->p.restore(r - 100);
                    safe->selected = r - 100;
                }
                else
                {
                    if(r>=(int)Kind::count) return;
                    int s = safe->p.add((Kind)r);
                    if (s >= 0)
                    {
                        // The first free automation slot may precede existing gear after a reorder.
                        safe->p.placeBefore(s, -1);
                        safe->selected = s;
                    }
                    else
                    {
                        safe->presetNotice = "All slots reserved. Restore removed gear or start a new instance.";
                        safe->noticeUntil = juce::Time::getMillisecondCounterHiRes()+5000;
                    }
                }
            });
    }
    struct Voice {int index=-1; juce::String label;};
    std::array<Voice,slots> voicesBySlot;
    unsigned generation=p.rigGeneration();
    void refreshVoice()
    {
        if(generation!=p.rigGeneration())
        {
            voicesBySlot={};
            generation=p.rigGeneration();
            if (detail)
                if (auto *browser = dynamic_cast<ui::RigBrowser *>(detail->content.get()))
                    browser->setOrigin(p.factoryOrigin());
        }
        const int index = rigs::position(p.factoryOrigin());
        const juce::String title = index < 0 ? "" : rigs::library[index].name;
        if (title != rigBrowser.getProperties()["voice"].toString())
        {
            rigBrowser.getProperties().set("voice", title);
            rigBrowser.repaint();
        }
        auto label=voicesBySlot[selected].label;

        auto k=p.kind(selected);
        if(k==Kind::drive || k==Kind::amp)
        {
            const auto link=p.state.getRawParameterValue(id(selected,k,k==Kind::amp?"amp_link":"drive_link"))->load();
            if(link>0) label=k==Kind::amp?ampGain::profile(link).name:pedalDrive::profile(link).name;
        }
        if(label!=moduleMenu.getProperties()["voice"].toString())
        {
            moduleMenu.getProperties().set("voice",label);
            moduleMenu.repaint();
        }
    }
    void loadVoice(int i,juce::String title)
    {
        p.factoryModule(selected,i);
        voicesBySlot[selected]={i,title};
        refreshVoice();
    }
    void presets(int direction=0)
    {
        juce::PopupMenu m;
        m.addItem(1, "Save this gear...");
        m.addItem(2, "Load gear preset...");
        addRecent(m, p.kind(selected));
        m.addSeparator();
        m.addItem(3, "Reset controls");
        if (p.kind(selected) == Kind::reverb)
            m.addSectionHeader("Classic / Legacy");
        if (showingFive)
        {
            m.addSectionHeader("Five-band EQ");
            for (int i = 0; i < (int)std::size(graphic::presets); ++i)
                m.addItem(10 + i, graphic::presets[i].name);
        }
        else if (p.kind(selected) == Kind::reverbPlus)
        {
            m.addSectionHeader("Reverb+");
            for (int i = 0; i < (int)std::size(plus::presets); ++i)
                m.addItem(10 + i, plus::presets[i]);
        }
        else if (p.kind(selected) != Kind::nam)
        {
            m.addItem(10, "Starting point / Gentle", p.kind(selected) != Kind::ir);
            m.addItem(11, "Starting point / Balanced", p.kind(selected) != Kind::ir);
            m.addItem(12, "Starting point / Intense", p.kind(selected) != Kind::ir);
        }
        if (p.kind(selected) == Kind::gate)
        {
            m.addSeparator();
            m.addSectionHeader("Guitar");
            for (int i=0; i<(int)std::size(gate::presets); ++i)
                m.addItem(13+i, gate::presets[i]);
        }
        if (p.kind(selected) == Kind::compressor)
        {
            m.addSeparator();
            m.addSectionHeader("Equipment-inspired compressors");
            for (int i = 0; i < (int)std::size(comp::presets); ++i)
                m.addItem(13 + i, comp::presets[i]);
        }
        if (p.kind(selected) == Kind::reverb)
        {
            m.addSeparator();
            m.addSectionHeader("Equipment-inspired reverb voices");
            for (int i = 0; i < (int)std::size(space::presetNames); ++i)
                m.addItem(13 + i, space::presetNames[i]);
        }
        if (p.kind(selected) == Kind::delay)
        {
            m.addSeparator();
            m.addSectionHeader("Echo character / keeps timing and mix");
            const int current = p.matchingDelayCharacter(selected);
            for (int i = 0; i < (int)std::size(delay::characterNames); ++i)
                m.addItem(13 + i, delay::characterNames[i], true, current == i);
        }
        if (p.kind(selected) == Kind::amp)
        {
            m.addSeparator();
            m.addSectionHeader("Equipment-inspired amplifier voices");
            for (int i = 0; i < ampPresets().size(); ++i)
                m.addItem(20 + i, ampPresets()[i]);
        }
        if (p.kind(selected) == Kind::cabinet)
        {
            m.addSeparator();
            m.addSectionHeader("Equipment-inspired cabinets + microphone setups");
            for (int i = 0; i < cabinetPresets().size(); ++i)
                m.addItem(13 + i, cabinetPresets()[i]);
        }
        if (p.kind(selected) == Kind::preamp)
        {
            m.addSeparator();
            m.addSectionHeader("Equipment-inspired microphone preamps");
            for (int i = 0; i < preampPresets().size(); ++i)
                m.addItem(13 + i, preampPresets()[i]);
        }
        if (p.kind(selected) == Kind::drive || p.kind(selected) == Kind::amp)
        {
            m.addSeparator();
            if (p.kind(selected) == Kind::amp)
                m.addSectionHeader("Pedal-derived voices / legacy");
            const char *voices[] = {"Gold Parallel", "Mid Focus",    "Filter Grain",     "Wide Crunch",
                                    "Cascade Lead",  "Sculpt Metal", "Open Crunch (OCD)"};
            for (int i = 0; i < 7; ++i)
            {
                const auto *label = voices[i];
                if (p.kind(selected) == Kind::drive && i < static_cast<int>(std::size(pedalPresets)))
                    label = pedalPresets[i].name;
                m.addItem(10 + firstPedalPreset + i, label);
            }
            if (p.kind(selected) == Kind::drive)
            {
                m.addSeparator();
                m.addItem(10 + UGCProcessor::ojdLpPreset, "Schrammel OJD / LP (Drive 5, Tone 5)");
                m.addItem(10 + UGCProcessor::ojdHpPreset, "Schrammel OJD / HP (Drive 5, Tone 5)");
            }
        }
        std::vector<Voice> options;
        juce::PopupMenu::MenuItemIterator it(m);
        int current=-1;
        while(it.next())
        {
            auto &entry=it.getItem();
            if(entry.itemID<10 || entry.itemID>=recentBase || !entry.isEnabled) continue;
            if(entry.itemID-10==voicesBySlot[selected].index) current=(int)options.size();
            options.push_back({entry.itemID-10,entry.text});
        }
        if(direction)
        {
            if(current<0 && (p.kind(selected)==Kind::amp || p.kind(selected)==Kind::drive))
            {
                const bool amp=p.kind(selected)==Kind::amp;
                const int link=(int)p.state.getRawParameterValue(id(selected,p.kind(selected),amp?"amp_link":"drive_link"))->load();
                if(link>0)
                    for(int i=0;i<(int)options.size();++i)
                        if(options[i].index==(amp?9:2)+link) current=i;
            }
            const int n=(int)options.size();
            if(!n) return;
            auto &option=options[current<0?(direction>0?0:n-1):(current+direction+n)%n];
            return loadVoice(option.index,option.label);
        }
        juce::Component::SafePointer<Impl> safe(this);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(moduleMenu),
                        [safe, options, k = p.kind(selected), slot = selected, generation = p.rigGeneration()](int r)
                        {
                            if (!safe || !safe->matchesTarget(k, slot, generation) || safe->handleRecent(r, k))
                                return;
                            if (r == 1 || r == 2)
                                safe->choosePreset(r == 1, true);
                            else if (r == 3)
                            {
                                safe->p.resetModule(slot);
                                safe->voicesBySlot[slot]={};
                                safe->refreshVoice();
                            }
                            else for(auto &v:options)
                                if(v.index==r-10) safe->loadVoice(v.index,v.label);
                        });
    }
    struct PresetProblem final : juce::Component
    {
        juce::String title, path, reason;
        PresetProblem(juce::String heading, const juce::File &f, juce::String problem)
            : title(std::move(heading)),
              path(f.getFullPathName()), reason(std::move(problem))
        {
            setSize(540, 156);
        }
        void paint(juce::Graphics &g) override
        {
            g.setColour(juce::Colour(0xffffbd77));
            g.setFont(20.f);
            g.drawText(title, 12, 6, 516, 28, juce::Justification::centredLeft);
            g.setColour(juce::Colours::white);
            g.setFont(16.f);
            g.drawFittedText(reason, 12, 38, 516, 66, juce::Justification::centredLeft, 3);
            g.setColour(juce::Colour(0xffc0cfce));
            g.setFont(14.f);
            g.drawFittedText(path, 12, 110, 516, 40, juce::Justification::centredLeft, 2);
        }
    };
    void presetError(bool saving, const juce::File &file, const juce::String &reason)
    {
        noticeUntil = 0;
        showDetail(std::make_unique<PresetProblem>(saving ? "Could not save preset" : "Could not open preset",
                                                   file, reason));
    }
    static constexpr int recentBase = 2000, clearRecent = 2009;
    void addRecent(juce::PopupMenu &menu, Kind k)
    {
        const auto &files = recent[(size_t)k];
        if (files.isEmpty())
            return;
        juce::PopupMenu sub;
        for (int i = 0; i < files.size(); ++i)
            sub.addItem(recentBase + i, files[i].getFileName() + "  /  " + files[i].getParentDirectory().getFileName());
        sub.addSeparator();
        sub.addItem(clearRecent, "Clear list");
        menu.addSubMenu(k == Kind::empty ? "Recent rigs" : "Recent gear presets", sub);
    }
    bool handleRecent(int item, Kind k)
    {
        if (item < recentBase)
            return false;
        auto &files = recent[(size_t)k];
        if (item == clearRecent)
            files.clear();
        else if (item - recentBase < files.size())
            startPreset(files[item - recentBase], false, k, k == Kind::empty ? -1 : selected, p.rigGeneration());
        return true;
    }
    bool matchesTarget(Kind k, int slot, unsigned generation) const
    {
        return p.rigGeneration() == generation &&
               (slot < 0 || (slot == selected && p.present(slot) && p.kind(slot) == k));
    }
    void choosePreset(bool saving, bool module)
    {
        if (presetTask)
            return;
        const int slot = module ? selected : -1;
        const auto k = module ? p.kind(slot) : Kind::empty;
        const auto generation = p.rigGeneration();
        const juce::String ext = module ? ".ugcp" : ".ugc";
        const auto &history = recent[(size_t)k];
        auto folder = history.isEmpty() ? juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                        : history[0].getParentDirectory();
        const auto label = module ? ugc::name(k).replaceCharacter('/', '-') : juce::String("Ultra Gig Chain");
        chooser = std::make_unique<juce::FileChooser>(
            (saving ? "Save " : "Open ") + label + (module ? " preset" : " rig"),
            saving ? folder.getChildFile(juce::File::createLegalFileName(label) + ext) : folder, "*" + ext);
        juce::Component::SafePointer<Impl> safe(this);
        chooser->launchAsync(
            (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                    : juce::FileBrowserComponent::openMode) |
                juce::FileBrowserComponent::canSelectFiles,
            [safe, saving, k, slot, generation, ext](const juce::FileChooser &fc)
            {
                auto f = fc.getResult();
                if (!safe || f == juce::File{})
                    return;
                if (saving && !f.hasFileExtension(ext))
                {
                    // The native overwrite prompt only covered the exact path returned by the chooser.
                    f = f.getSiblingFile(f.getFileName() + ext);
                    if (f.exists())
                        return safe->presetError(true, f, "File already exists. Select the existing file to confirm replacing it, or choose a new name.");
                }
                safe->startPreset(f, saving, k, slot, generation);
            });
    }
    void startPreset(const juce::File &file, bool saving, Kind k, int slot, unsigned generation)
    {
        if (presetTask)
            return;
        if (!matchesTarget(k, slot, generation))
            return presetError(saving, file, "The selection or rig changed. Choose the preset again.");
        auto task = std::make_unique<PresetTask>(file, k, slot, generation, saving);
        if (saving)
            if (auto r = task->data.capture(p, slot); !r)
                return presetError(true, file, r.getErrorMessage());
        if (!task->startThread(juce::Thread::Priority::low))
            return presetError(saving, file, "Cannot start the file task. Try again.");
        presetTask = std::move(task);
        setEnabled(false);
    }
    void finishPreset()
    {
        if (!presetTask || !presetTask->done.load())
            return;
        auto task = std::move(presetTask);
        setEnabled(true);
        auto r = task->result;
        if (r && !task->saving)
            r = matchesTarget(task->kind, task->slot, task->rigGeneration)
                    ? task->data.apply(p, task->slot)
                    : juce::Result::fail("The selection or rig changed. Choose the preset again.");
        if (!r)
            return presetError(task->saving, task->file, r.getErrorMessage());
        if(!task->saving && task->slot>=0)
            voicesBySlot[task->slot]={-1,task->file.getFileNameWithoutExtension()};
        auto &files = recent[(size_t)task->kind];
        files.removeFirstMatchingValue(task->file);
        files.insert(0, task->file);
        if (files.size() > 5)
            files.removeLast();
        presetNotice = (task->saving ? "Saved   /   " : "Opened   /   ") + task->file.getFileName();
        noticeUntil = juce::Time::getMillisecondCounterHiRes() + 5000;
    }
    void chooseAsset(int w)
    {
        int s = selected;
        auto generation = p.rigGeneration();
        const auto kind = p.kind(s);
        const bool nam = kind == Kind::nam;
        chooser = std::make_unique<juce::FileChooser>(nam ? "Load Neural Amp Modeler capture" : "Load microphone / cabinet IR",
                                                      juce::File{}, nam ? "*.nam" : "*.wav");
        juce::Component::SafePointer<Impl> safe(this);
        chooser->launchAsync(juce::FileBrowserComponent::openMode |
                                 juce::FileBrowserComponent::canSelectFiles,
                             [safe, s, w, generation, kind, nam](const juce::FileChooser &fc)
                             {
                                 if (!safe || fc.getResult() == juce::File{})
                                     return;
                                 safe->noticeUntil = 0;
                                 auto error = !safe->matchesTarget(kind, s, generation)
                                                  ? juce::String("The rig changed. Select the pedal again.")
                                                  : nam ? safe->p.loadNAM(s, fc.getResult())
                                                        : safe->p.loadIR(s, w, fc.getResult());
                                 if (error.isNotEmpty())
                                     safe->showDetail(std::make_unique<PresetProblem>(
                                         nam ? "Could not open NAM" : w == 0 ? "Could not open IR A" : "Could not open IR B", fc.getResult(), error));
                             });
    }
    void timerCallback() override
    {
        finishPreset();
        meters.repaint();
        float outDb=juce::Decibels::gainToDecibels(p.outputRms.load(),-90.f);
        ioLevels.setText("RMS "+juce::String(juce::Decibels::gainToDecibels(p.inputRms.load(),-90.f),1)+
                         " / "+juce::String(outDb,1)+" dB    "+juce::String(outDb-p.state.getRawParameterValue("io_reference")->load(),1)+" VU",
                         juce::dontSendNotification);
        tempo.setButtonText(juce::String(p.displayBpm.load(),1)+" BPM");
        updateBoardArrows();
        sectionBack.setEnabled(sectionView.getViewPositionX() > 0);
        sectionNext.setEnabled(sectionView.getViewArea().getRight() < sectionContent.getWidth());
        refreshVoice();
        const auto kind = p.kind(selected);
        const bool linked = (kind == Kind::drive || kind == Kind::amp) &&
                            p.state.getRawParameterValue(id(selected, kind, kind == Kind::amp ? "amp_link" : "drive_link"))->load() > 0;
        const bool showingLink = !primaryKeys.empty() && (primaryKeys.front() == "pedal_drive" || primaryKeys.front() == "amp_gain");
        if (!isDragAndDropActive())
        {
            if (p.stateChanged.exchange(false) || showingFive != fiveBand(selected))
                rebuild();
            else if (kind == Kind::reverbPlus &&
                     (showingPlus != (int)p.state.getRawParameterValue(id(selected, kind, "mode"))->load() ||
                      (showingPlus == plus::reverse && showingPlusSync !=
                       (p.state.getRawParameterValue(id(selected, kind, "sync"))->load() > .5f))))
                rebuild();
            else if (kind == Kind::reverb && showingReverb !=
                     (int)p.state.getRawParameterValue(id(selected, kind, "reverb_type"))->load())
                rebuild();
            else if (kind == Kind::chorus && showingModulationMode !=
                     (int)p.state.getRawParameterValue(id(selected, kind, "mod_mode"))->load())
                rebuild();
            else if (linked != showingLink ||
                     (hasSplitLevels(kind) && showingSplitLevels != (p.state.getRawParameterValue(id(selected, kind, "level_mode"))->load() > .5f)))
                rebuild(true);
        }
        if (!p.present(selected))
        {
            moduleMeters.setText({},juce::dontSendNotification);
            footer.setText("Removed slots retain their automation. Use " + endAdd.getButtonText() + " to restore them.",
                           juce::dontSendNotification);
            return;
        }
        if (kind != p.kind(selected)) return;
        if (kind == Kind::gate && learnNoise && primary.size() == 8)
        {
            auto get = [&](const char *key){ return p.state.getRawParameterValue(id(selected,Kind::gate,key))->load(); };
            primary[1]->setEnabled(get("mode") < .5f);
            primary[6]->setEnabled(get("response") > .5f);
            primary[7]->setEnabled(get("response") > .5f);
            auto &meter = p.gateMeters[selected];
            gateMonitor.update(meter, p.moduleReduction[selected].load());
            learnNoise->setButtonText(gateMonitor.learning() ? "Cancel learn" : "Learn noise");
            learnNoise->setEnabled(meter.phase.load() != gate::idle);
            applyNoise->setEnabled(gateMonitor.ready());
        }
        for (auto &dial : primary)
            dial->refreshApplied();
        for (auto &t : tiles)
            t->sync();
        if (graph)
        {
            graph->repaint();
            for (size_t b = 0; b < primary.size(); ++b)
            {
                auto pre = "b" + juce::String((int)b) + "_";
                float freq = p.state.getRawParameterValue(id(selected, Kind::eq, pre + "freq"))->load();
                primary[b]->label.setText(freq >= 1000 ? juce::String(freq / 1000, 1) + " kHz"
                                                       : juce::String(freq, 0) + " Hz",
                                          juce::dontSendNotification);
                bool enabled = p.state.getRawParameterValue(id(selected, Kind::eq, pre + "on"))->load() > .5f;
                int type = (int)p.state.getRawParameterValue(id(selected, Kind::eq, pre + "shape"))->load();
                primary[b]->slider.setEnabled(enabled && type < 3);
            }
        }
        if (kind == Kind::reverb && showingReverb == space::classic && primary.size() > 3)
            primary[3]->setEnabled(
                p.state.getRawParameterValue(id(selected, Kind::reverb, "algorithm"))->load() > .5f);
        tuner.setText(p.tunerText(.05), juce::dontSendNotification);
        moduleMeters.setText(
            "RMS " + juce::String(juce::Decibels::gainToDecibels(p.moduleRms[selected].load(), -90.f), 1) +
                "  PK " +
                juce::String(juce::Decibels::gainToDecibels(p.modulePeak[selected].load(), -90.f), 1) +
                " dB" +
                ((p.kind(selected) == Kind::compressor || p.kind(selected) == Kind::gate)
                     ? "  GR " + juce::String(p.moduleReduction[selected].load(), 1) + " dB"
                     : ""),
            juce::dontSendNotification);
        panel.repaint();
        juce::String text;
        if (p.kind(selected) == Kind::nam)
            text = p.namDetails(selected);
        if (p.kind(selected) == Kind::ir)
            text =
                "Mic A: " + p.irName(selected, 0) + " / Mic B: " + p.irName(selected, 1) + "  " + p.status();
        if (text.isEmpty())
            text =
                "Drag to reorder   /   Right-click for gear actions";
        if (p.configurationPending.load())
            text = p.transitionActive.load()
                       ? "Applying chain crossfade ..."
                       : "Latency change queued / stop host transport, or pause input in standalone";
        if (presetTask)
            text = (presetTask->saving ? "Saving   /   " : "Opening   /   ") + presetTask->file.getFileName();
        else if (juce::Time::getMillisecondCounterHiRes() < noticeUntil)
            text = presetNotice;
        text += "   |   DSP " + juce::String(p.cpuPercent.load(),1) + "%   |   " + juce::String(1 << p.appliedQuality.load()) + "x / " +
                juce::String(p.renderedLatency.load()) + " samples";
        footer.setText(text, juce::dontSendNotification);
        auto k = p.kind(selected);
        if (k == Kind::delay)
        {
            bool sync = p.state.getRawParameterValue(id(selected, k, "sync"))->load() > .5f;
            bool taps = p.state.getRawParameterValue(id(selected, k, "mode"))->load() == 3;
            if (primary.size() > 3)
            {
                primary[0]->setEnabled(!sync && !taps);
                primary[2]->setEnabled(!taps);
                primary[3]->setEnabled(sync && !taps);
            }
        }
        if (k == Kind::chorus && primary.size() > 1)
            primary[1]->setEnabled(p.state.getRawParameterValue(id(selected, k, "sync"))->load() < .5f);
        if (SlotDSP::nonlinear(k))
        {
            int stages = (int)p.state.getRawParameterValue(id(selected, k, "stages"))->load();
            for (int i = 0; i < 4 && i < (int)sections.size(); ++i)
                sections[(size_t)i]->setEnabled(i < stages);
        }
    }
};
void UGCEditor::Impl::Board::itemDragMove(const SourceDetails &d)
{
    marker = owner.tiles.empty() ? 32 : owner.tiles.back()->getRight();
    for (auto &t : owner.tiles)
        if (d.localPosition.x < t->getBounds().getCentreX())
        {
            marker = t->getX() - 10;
            break;
        }
    auto local = owner.boardView.getLocalPoint(this, d.localPosition);
    owner.boardView.autoScroll(local.x, local.y, 40, 16);
    repaint();
}
void UGCEditor::Impl::Board::itemDropped(const SourceDetails &d)
{
    int source = d.description.toString().substring(4).getIntValue(), target = -1;
    for (auto &t : owner.tiles)
        if (d.localPosition.x < t->getBounds().getCentreX())
        {
            target = t->slot;
            break;
        }
    owner.p.placeBefore(source, target);
    owner.selected=source;
    marker = -1;
    repaint();
}
UGCEditor::UGCEditor(UGCProcessor &p) : AudioProcessorEditor(p), ui(std::make_unique<Impl>(p))
{
    addAndMakeVisible(*ui);
    setResizable(true, true);
    setResizeLimits(920, 690, 1700, 1100);
    setSize(1240, 860);
}
UGCEditor::~UGCEditor() = default;
void UGCEditor::resized()
{
    const float scale=std::min({1.f,getWidth()/1080.f,getHeight()/860.f});
    if(scale<=0) return;
    ui->setTransform(juce::AffineTransform::scale(scale));
    ui->setBounds(0,0,juce::roundToInt(getWidth()/scale),juce::roundToInt(getHeight()/scale));
}
void UGCEditor::selectSlot(int s)
{
    ui->select(s);
}
