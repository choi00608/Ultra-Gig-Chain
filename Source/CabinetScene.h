#pragma once
#include "Processor.h"
namespace ugc::ui
{
struct Vec3
{
    float x = 0, y = 0, z = 0;
    Vec3 operator+(Vec3 b) const
    {
        return {x + b.x, y + b.y, z + b.z};
    }
    Vec3 operator-(Vec3 b) const
    {
        return {x - b.x, y - b.y, z - b.z};
    }
    Vec3 operator*(float s) const
    {
        return {x * s, y * s, z * s};
    }
    float dot(Vec3 b) const
    {
        return x * b.x + y * b.y + z * b.z;
    }
};
class CabinetScene final : public juce::Component, private juce::Timer
{
  public:
    enum class Tool
    {
        cone,
        distance,
        angle
    };
    CabinetScene(UGCProcessor &, int slot, bool compact = false);
    ~CabinetScene() override;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    void setView(int preset);
    int currentView() const { return view; }
    Tool currentTool() const { return mode; }
    void selectMic(int mic);
    void setTool(Tool tool)
    {
        endInteraction();
        mode = tool;
        repaint();
    }
    int selectedMic() const
    {
        return selected;
    }
    Vec3 micPosition(int mic) const;
    juce::Point<float> project(Vec3) const;
    juce::Point<float> micScreenPosition(int mic) const
    {
        return project(micPosition(mic));
    }
    juce::Point<float> axisHandle(int axis) const;
    juce::Point<float> angleHandle() const;
    juce::Point<float> micTag(int mic) const;
    // The shared pointer-event path is also used by the hardware-free interaction tests.
    void beginInteraction(juce::Point<float>, bool orbit = false);
    void dragInteraction(juce::Point<float>);
    void endInteraction();
    std::function<void(int)> onSelection;
    std::function<void()> onOpen;

  private:
    UGCProcessor &processor;
    const int slot;
    const bool compact;
    int selected = 0, drag = -1, view = 0;
    bool placing = false, editingSpeaker = false, sideDrag = false;
    Tool mode = Tool::cone;
    float yaw = 30, pitch = 20, zoom = 1, startYaw = 0, startPitch = 0;
    float startDistance = 0, startAngle = 0, cameraDepth = 300;
    Vec3 startWorld{}, startPlane{}, cameraTarget{0, 27, 45};
    juce::Point<float> startPoint;
    std::vector<juce::RangedAudioParameter *> gestures;
    std::array<float, cabinet::parameterCount> observed{};
    void timerCallback() override;
    float value(const juce::String &) const;
    void set(const juce::String &, float);
    void gesture(const juce::String &);
    bool active(int mic) const;
    Vec3 centre(int mic) const;
    int coneAt(Vec3) const;
    void moveOnCone(Vec3, bool allowSwitch);
    void frameScene();
    void basis(Vec3 &right, Vec3 &up, Vec3 &forward) const;
    bool planePoint(juce::Point<float>, float z, Vec3 &) const;
    float focal() const;
    float cameraDistance() const
    {
        return cameraDepth;
    }
};
class CabinetMicEditor final : public juce::Component, private juce::Timer
{
  public:
    CabinetMicEditor(UGCProcessor &, int slot);
    ~CabinetMicEditor() override;
    void paint(juce::Graphics &) override;
    void resized() override;
    void setView(int);
    CabinetScene scene;

  private:
    UGCProcessor &processor;
    const int slot;
    int selected = 0;
    juce::LookAndFeel_V4 panelTheme;
    juce::Label title, hint, typeLabel, speakerLabel;
    juce::TextButton micA{"MIC A"}, micB{"MIC B"}, cone{"CONE"}, distance{"DISTANCE"}, angle{"ANGLE"},
        stage{"3D"}, front{"FRONT"}, side{"SIDE"}, copy{"Copy A to B"}, reset{"Reset mic"};
    juce::ToggleButton pickup{"PICKUP"}, dual{"2 MICS"};
    juce::ToggleButton invert{"Invert polarity"};
    juce::ComboBox type, speaker, response, speakers;
    static constexpr int controls = 8;
    std::array<juce::Label, controls> labels;
    std::array<juce::Slider, controls> sliders;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::array<std::unique_ptr<SliderAttachment>, controls> attachments;
    std::unique_ptr<ComboAttachment> typeAttachment, speakerAttachment, responseAttachment, speakersAttachment;
    std::unique_ptr<ButtonAttachment> pickupAttachment, dualAttachment, invertAttachment;
    void select(int);
    void activate(int);
    void editMic(bool copyToOther);
    void refreshTools();
    float value(const juce::String &) const;
    void timerCallback() override;
};
} // namespace ugc::ui
