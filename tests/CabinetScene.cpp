#include "../Source/CabinetScene.h"
#include <iostream>
namespace
{
void require(bool condition, const char *message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}
struct Gestures : juce::AudioProcessorParameter::Listener
{
    int starts = 0, ends = 0, values = 0;
    void parameterValueChanged(int, float) override
    {
        ++values;
    }
    void parameterGestureChanged(int, bool start) override
    {
        start ? ++starts : ++ends;
    }
};
} // namespace
void cabinetSceneChecks(const juce::File &root)
{
    using namespace ugc;
    UGCProcessor processor;
    auto set = [&](const char *key, float value) { processor.setValue(id(4, Kind::cabinet, key), value); };
    auto value = [&](const char *key)
    { return processor.state.getRawParameterValue(id(4, Kind::cabinet, key))->load(); };
    set("mic_enabled", 1);
    set("mic_count", 1);
    set("speakers", 1);
    set("mic0_distance", 20);
    set("mic0_position", .3f);
    set("mic0_angle", 25);
    set("mic1_distance", 75);
    set("mic1_speaker", 1);
    Gestures listener;
    std::vector<juce::RangedAudioParameter *> listened;
    for (auto key : {"mic0_position", "mic0_azimuth", "mic0_distance", "mic0_angle", "mic1_distance"})
    {
        auto *p = processor.state.getParameter(id(4, Kind::cabinet, key));
        p->addListener(&listener);
        listened.push_back(p);
    }
    {
        ui::CabinetScene scene(processor, 4);
        scene.setSize(716, 472);
        auto initial = scene.micPosition(0);
        auto start = scene.micScreenPosition(0);
        scene.beginInteraction(start);
        scene.dragInteraction(scene.project(initial + ui::Vec3{-2, 6, 0}));
        scene.endInteraction();
        auto moved = scene.micPosition(0);
        require(std::abs(moved.x - initial.x + 2) < .03f && std::abs(moved.y - initial.y - 6) < .03f,
                "3D pointer maps to cone coordinates at constant depth");
        require(value("mic0_azimuth") > 30 && std::abs(value("mic0_distance") - 20) < .001f,
                "cone drag updates radial and azimuth parameters without moving depth");
        require(listener.starts == 2 && listener.ends == 2 && listener.values > 0,
                "XY drag reports balanced host gestures for both coordinates");
        auto z = scene.axisHandle(2), origin = scene.micScreenPosition(0);
        scene.beginInteraction(z);
        scene.dragInteraction(z + (z - origin));
        scene.endInteraction();
        require(std::abs(value("mic0_distance") - 50) < .02f && std::abs(value("mic1_distance") - 75) < .001f,
                "Z handle edits only the selected microphone distance");
        auto angle = scene.angleHandle();
        scene.beginInteraction(angle);
        scene.dragInteraction(angle + juce::Point<float>{50, -25});
        scene.endInteraction();
        require(std::abs(value("mic0_angle") - 55) < .02f, "angle handle changes off-axis incidence");
        scene.selectMic(1);
        scene.setTool(ui::CabinetScene::Tool::distance);
        start = scene.micScreenPosition(1);
        z = scene.axisHandle(2);
        scene.beginInteraction(start);
        scene.dragInteraction(start + (z - start) * 20);
        scene.endInteraction();
        require(value("mic1_distance") == 200 && std::abs(value("mic0_distance") - 50) < .02f,
                "distance tool independently clamps mic B to 200 cm");
        // Host automation and target-cone selection immediately drive the same geometry.
        set("mic1_distance", 87);
        set("mic1_position", .5f);
        set("mic1_azimuth", 90);
        moved = scene.micPosition(1);
        require(std::abs(moved.x - 18) < .001f && std::abs(moved.y - 37.62f) < .001f &&
                    std::abs(moved.z - 87) < .001f,
                "automation positions mic B over speaker 2");
        set("speakers", 0);
        require(std::abs(scene.micPosition(1).x) < .001f,
                "single speaker ignores a retained speaker-2 target");
        set("speakers", 1);
        const auto radial = value("mic1_position"), distance = value("mic1_distance");
        start = scene.micScreenPosition(1);
        scene.beginInteraction({200, 200}, true);
        scene.dragInteraction({280, 240});
        scene.endInteraction();
        require(scene.micScreenPosition(1).getDistanceFrom(start) > 5 && value("mic1_position") == radial &&
                    value("mic1_distance") == distance,
                "camera orbit changes only the view");
        scene.setView(1);
        scene.setTool(ui::CabinetScene::Tool::cone);
        start = scene.micScreenPosition(1);
        scene.beginInteraction(start);
        scene.dragInteraction(start + juce::Point<float>{300, 150});
        scene.endInteraction();
        require(value("mic1_position") == 1, "front view cone tool reaches and clamps at the rim");
        set("mic_count", 0);
        auto before = value("mic1_distance");
        scene.setTool(ui::CabinetScene::Tool::distance);
        start = scene.micScreenPosition(1);
        scene.beginInteraction(start);
        scene.dragInteraction(start + juce::Point<float>{200, 0});
        scene.endInteraction();
        require(value("mic1_distance") == before, "inactive mic B cannot be dragged");
        scene.selectMic(0);
        scene.setTool(ui::CabinetScene::Tool::distance);
        scene.beginInteraction(scene.micScreenPosition(0));
        require(listener.starts == listener.ends + 1, "active drag opens exactly one host gesture");
        scene.setView(0);
        require(listener.starts == listener.ends, "changing camera preset closes an active gesture");
        scene.beginInteraction(scene.micScreenPosition(0));
    }
    require(listener.starts == listener.ends, "destroying editor finishes host gestures");
    for (auto *p : listened)
        p->removeListener(&listener);
    {
        set("mic_enabled", 0);
        set("mic_count", 0);
        set("mic_response", 0);
        set("mic0_distance", 7);
        set("mic1_distance", 16);
        set("mic1_speaker", 1);
        ui::CabinetMicEditor panel(processor, 4);
        auto &scene = panel.scene;
        auto click = [&](const juce::String &caption)
        {
            for (auto *child : panel.getChildren())
                if (auto *button = dynamic_cast<juce::Button *>(child))
                    if (button->getButtonText() == caption && button->isEnabled())
                    {
                        if (button->getClickingTogglesState())
                            button->setToggleState(!button->getToggleState(), juce::sendNotificationSync);
                        else
                            button->onClick();
                        return;
                    }
            require(false, ("accessible button " + caption).toRawUTF8());
        };
        auto slider = [&](const char *key) -> juce::Slider &
        {
            auto *control = dynamic_cast<juce::Slider *>(panel.findChildWithID(key));
            require(control != nullptr, "integrated microphone control");
            return *control;
        };
        click("FRONT");
        scene.beginInteraction(scene.project({-18, 30, 0}));
        scene.endInteraction();
        require(value("mic_enabled") == 0 && value("mic_count") == 0 && !slider("level").isEnabled(),
                "opening the editor, camera changes and disabled cone clicks leave capture off");
        click("+ MIC B");
        require(scene.selectedMic() == 1 && value("mic_enabled") == 1 && value("mic_count") == 1 &&
                    !slider("proximity").isEnabled() && slider("level").isEnabled(),
                "explicit B activation starts capture and respects Legacy response");
        slider("level").setValue(-6, juce::sendNotificationSync);
        slider("pan").setValue(.4, juce::sendNotificationSync);
        click("Invert polarity");
        require(std::abs(value("mic1_level") + 6) < .001f && std::abs(value("mic1_pan") - .4f) < .001f &&
                    value("mic1_polarity") == 1 && value("mic0_polarity") == 0, "mix controls address B only");
        set("mic_response", 1);
        click("MIC A");
        require(slider("proximity").isEnabled(), "Reference enables voicing controls");
        slider("proximity").setValue(1.5, juce::sendNotificationSync);
        click("Copy A to B");
        require(scene.micPosition(0).x == scene.micPosition(1).x &&
                    value("mic1_distance") == value("mic0_distance") && value("mic1_proximity") == 1.5f &&
                    value("mic1_level") == value("mic0_level") && value("mic1_polarity") == 0,
                "copy includes geometry, voicing and mix");
        scene.beginInteraction(scene.micTag(1));
        scene.endInteraction();
        require(scene.selectedMic() == 1, "overlapping mics have independent labels");
        auto original = scene.micPosition(0);
        scene.beginInteraction(scene.micScreenPosition(1));
        scene.dragInteraction(scene.project({18, 39, 7}));
        scene.endInteraction();
        require(scene.selectedMic() == 1 && value("mic1_speaker") == 1 &&
                    std::abs(scene.micPosition(1).y - 39) < .01f && scene.micPosition(0).x == original.x,
                "overlap keeps B selected while dragging to another speaker");
        auto *target = processor.state.getParameter(id(4, Kind::cabinet, "mic1_speaker"));
        Gestures switchGesture;
        target->addListener(&switchGesture);
        click("3D");
        scene.beginInteraction(scene.project({-18, 22, 0}));
        scene.endInteraction();
        target->removeListener(&switchGesture);
        require(switchGesture.starts == 1 && switchGesture.ends == 1 && value("mic1_speaker") == 0 &&
                    std::abs(scene.micPosition(1).y - 22) < .01f && std::abs(value("mic1_distance") - 7) < .01f,
                "clicking the grille places the selected mic and reports the speaker gesture");
        click("SIDE");
        scene.beginInteraction(scene.micScreenPosition(1));
        scene.dragInteraction(scene.project({-18, 22, 48}));
        scene.endInteraction();
        require(std::abs(value("mic1_distance") - 48) < .02f && std::abs(value("mic0_distance") - 7) < .02f,
                "side preset defaults to horizontal distance adjustment");
        click("Reset B");
        require(std::abs(value("mic1_distance") - 20) < .01f && value("mic1_proximity") == 1 &&
                    value("mic0_proximity") == 1.5f && value("mic_count") == 1 && value("speakers") == 1,
                "reset changes only the selected microphone");
        slider("level").setValue(-7, juce::sendNotificationSync);
        click("2 MICS");
        require(scene.selectedMic() == 0 && value("mic_count") == 0 && std::abs(value("mic1_level") + 7) < .001f,
                "one mic mode retains B");
        click("+ MIC B");
        require(std::abs(slider("level").getValue() + 7) < .001, "B controls reconnect to saved settings");
        set("speakers", 0);
        set("mic1_speaker", 1);
        click("FRONT");
        scene.beginInteraction(scene.project({-10, 35, 0}));
        scene.endInteraction();
        require(std::abs(scene.micPosition(1).x + 10) < .01f && value("mic1_speaker") == 1,
                "single-speaker placement retains the two-speaker target");
        const auto position = value("mic1_position");
        scene.beginInteraction(scene.project({20, 47, 0}));
        scene.endInteraction();
        require(value("mic1_position") == position, "click outside the cone does not change the mic");
        set("speakers", 1);
        require(std::abs(scene.micPosition(1).x - 8) < .01f, "returning to two speakers recovers target B");
        std::cout << "Mic placement, overlap, activation, copy, reset and mix controls passed\n";
    }
    // Version 7 geometry survives full-rig and module storage, while old v6 mic settings survive migration.
    set("mic1_azimuth", -115);
    set("mic1_speaker", 1);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    UGCProcessor restored;
    restored.setStateInformation(state.getData(), (int)state.getSize());
    auto restoredValue = [&](const char *key)
    { return restored.state.getRawParameterValue(id(4, Kind::cabinet, key))->load(); };
    require(std::abs(restoredValue("mic1_azimuth") + 115) < .001f && restoredValue("mic1_speaker") == 1,
            "rig restores cone azimuth and speaker target");
    auto file = root.getChildFile("build/cabinet-geometry-roundtrip.ugcp");
    require(processor.saveModule(4, file), "save geometry module preset");
    restored.resetModule(4);
    require(restored.loadModule(4, file) && std::abs(restoredValue("mic1_azimuth") + 115) < .001f &&
                restoredValue("mic1_speaker") == 1,
            "module restores geometry");
    file.deleteFile();
    auto old = juce::ValueTree::readFromData(state.getData(), state.getSize());
    for (int slot = 0; slot < slots; ++slot)
        for (const auto &spec : specs(Kind::cabinet))
            if (spec.version == 7)
                old.removeChild(old.getChildWithProperty("id", id(slot, Kind::cabinet, spec.key)), nullptr);
    state.reset();
    {
        juce::MemoryOutputStream stream(state, false);
        old.writeToStream(stream);
    }
    restored.setStateInformation(state.getData(), (int)state.getSize());
    require(restoredValue("mic1_azimuth") == 0 && restoredValue("mic1_speaker") == 0 &&
                restoredValue("mic1_distance") == value("mic1_distance") &&
                restoredValue("mic1_position") == value("mic1_position"),
            "v6 rig retains microphone tone and defaults only new geometry");
    // The two cones share a rotationally symmetric response. View-only geometry
    // must not reset the pickup history or trigger a graph crossfade during automation.
    UGCProcessor reference, automated;
    for (auto *p : {&reference, &automated})
    {
        for (int slot = 0; slot < slots; ++slot)
            if (slot != 4)
                p->remove(slot);
        p->factoryModule(4, 8);
        p->prepareToPlay(48000, 127);
    }
    juce::AudioBuffer<float> a(2, 127), b(2, 127);
    juce::MidiBuffer midi;
    for (int block = 0; block < 120; ++block)
    {
        automated.setValue(id(4, Kind::cabinet, "mic0_speaker"), (float)(block % 2));
        automated.setValue(id(4, Kind::cabinet, "mic0_azimuth"), (float)(block * 13 % 360 - 180));
        for (int ch = 0; ch < 2; ++ch)
            for (int j = 0; j < 127; ++j)
                a.setSample(ch, j, .1f * std::sin((block * 127 + j) * (.031f + ch * .01f)));
        b.makeCopyOf(a, true);
        reference.processBlock(a, midi);
        automated.processBlock(b, midi);
        for (int ch = 0; ch < 2; ++ch)
            for (int j = 0; j < 127; ++j)
                require(a.getSample(ch, j) == b.getSample(ch, j),
                        "azimuth/identical cone target automation preserves DSP history exactly");
    }
    reference.releaseResources();
    automated.releaseResources();
    // Review the real component at close/far positions and each supplied view.
    processor.factoryModule(4, 8);
    ui::CabinetMicEditor editor(processor, 4);
    for (int view = 0; view < 3; ++view)
        for (int far = 0; far < 2; ++far)
        {
            set("mic0_distance", far ? 200 : 5);
            editor.setView(view);
            for (float angle : {0.f, 10.f, 45.f, 90.f})
            {
                set("mic0_angle", angle);
                for (int axis = 0; axis < 3; ++axis)
                    require(editor.scene.angleHandle().getDistanceFrom(editor.scene.axisHandle(axis)) >= 22,
                            "rotation handle stays separate from all translation hit targets");
            }
            set("mic0_angle", 10);
            auto img = editor.createComponentSnapshot(editor.getLocalBounds());
            auto path = root.getChildFile("build/preview-scene-" + juce::String(view) +
                                          (far ? "-far.png" : "-close.png"));
            path.deleteFile();
            auto stream = path.createOutputStream();
            juce::PNGImageFormat png;
            require(stream && png.writeImageToStream(img, *stream), "3D view preview");
        }
    std::cout << "3D mic coordinates, pointer tools, camera, host gestures and v7/v6 storage checks passed\n";
}
