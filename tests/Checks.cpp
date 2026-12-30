#include "../Source/ModuleHelp.h"
#include "../Source/Editor.h"
#include "../Source/Processor.h"
#include <iostream>
#include <juce_gui_extra/juce_gui_extra.h>
static void require(bool b, const char *message)
{
    if (!b)
    {
        std::cerr << "FAIL: " << message << "\n";
        std::exit(1);
    }
}
static juce::Button *findButton(juce::Component &component, const juce::String &name)
{
    if (auto *button = dynamic_cast<juce::Button *>(&component))
        if (button->getButtonText() == name)
            return button;
    for (auto *child : component.getChildren())
        if (auto *button = findButton(*child, name))
            return button;
    return nullptr;
}
template <typename T = juce::Slider>
static T *controlIn(juce::Component &component, const juce::String &name)
{
    for (auto *child : component.getChildren())
    {
        if (component.getName() == name)
            if (auto *control = dynamic_cast<T *>(child))
                return control;
        if (auto *control = controlIn<T>(*child, name))
            return control;
    }
    return nullptr;
}
static juce::Component *namedControl(juce::Component &root, const juce::String &name)
{
    if (root.getName() == name)
        return &root;
    for (auto *child : root.getChildren())
        if (auto *match = namedControl(*child, name))
            return match;
    return nullptr;
}
static void editorWorkflow(const juce::File &root)
{
    using namespace ugc;
    UGCProcessor p;
    UGCEditor editor(p);
    auto click = [&](const char *title)
    {
        auto *b = findButton(editor, title);
        require(b && b->isVisible() && b->isEnabled() && b->onClick, "navigation button");
        b->onClick();
    };
    auto namedButton = [&](const char *name)
    {
        auto *b = dynamic_cast<juce::Button *>(namedControl(editor, name));
        require(b && b->onClick, "named navigation button");
        return b;
    };
    auto save = [&](const char *label)
    {
        auto image = editor.createComponentSnapshot(editor.getLocalBounds());
        juce::MemoryOutputStream data;
        auto file = root.getChildFile("build/preview-" + juce::String(label) + ".png");
        require(juce::PNGImageFormat().writeImageToStream(image, data) &&
                    file.replaceWithData(data.getData(), data.getDataSize()), "workflow image");
    };
    auto *board = namedControl(editor, "Signal chain");
    auto *tail = dynamic_cast<juce::Button *>(namedControl(editor, "Add or restore FX at end of board"));
    require(board && tail && tail->getParentComponent() == board && tail->onClick &&
                tail->isVisible() && tail->getButtonText() == "ADD FX" && !findButton(editor, "+ ADD FX"),
            "add button at chain end only");
    auto pedalCount = [&] { return board->getNumChildComponents() - 1; }; // Exclude the add button.
    auto *view = board->findParentComponentOfClass<juce::Viewport>();
    require(view && view->getScrollBarThickness() >= 16, "usable chain scrollbar");
    std::vector<juce::Rectangle<int>> initialBounds;
    for (int i = 0; i < pedalCount(); ++i)
        initialBounds.push_back(board->getChildComponent(i)->getBounds());
    auto stableHardware = [&]
    {
        for (size_t i = 0; i < initialBounds.size(); ++i)
            require(board->getChildComponent((int)i)->getBounds() == initialBounds[i],
                    "unchanged gear size and placement");
    };
    save("chain-start");
    auto *firstPedal = board->getChildComponent(0);
    const juce::MouseEvent wheel(juce::Desktop::getInstance().getMainMouseSource(), {60, 60}, {},
                                 0, 0, 0, 0, 0, firstPedal, firstPedal, {}, {}, {}, 0, false);
    juce::MouseWheelDetails movement{};
    movement.deltaY = -.1f;
    firstPedal->mouseWheelMove(wheel, movement);
    require(view->getViewPositionX() > 0, "vertical wheel over pedal scrolls the chain");
    movement.deltaY = 0;
    movement.deltaX = .1f;
    firstPedal->mouseWheelMove(wheel, movement);
    require(view->getViewPositionX() == 0, "horizontal scroll returns to start");
    editor.setSize(1700, 1000);
    stableHardware();
    require(!view->getHorizontalScrollBar().isVisible() && view->getViewPositionX() == 0, "short board fits");
    editor.setSize(1240, 860);
    for (auto kind : {Kind::eq, Kind::ir, Kind::preamp, Kind::reverbPlus, Kind::nam})
    {
        const auto slot = p.add(kind);
        editor.selectSlot(slot);
        stableHardware();
        require(view->getHorizontalScrollBar().isVisible() && view->getViewPositionX() > 0 &&
                view->getViewArea().contains(tail->getBounds()) &&
                view->getViewArea().contains(board->getChildComponent(pedalCount()-1)->getBounds()),
                "new pedal and next add button revealed together");
    }
    save("chain-end");
    editor.setSize(920, 690);
    stableHardware();
    require(view->getViewArea().contains(tail->getBounds()), "right edge remains visible on resize");
    p.factoryModule(2, 3);
    const int second = p.duplicate(2);
    while (p.add(Kind::eq) >= 0) {}
    editor.selectSlot(0);
    require(view->getViewPositionX() == 0 && !tail->isVisible(), "full board at start");
    std::vector<float> before;
    for (auto *param : p.getParameters())
        before.push_back(param->getValue());
    int pages = 0;
    editor.setSize(920, 690);
    for (int slot = 0; slot < 13; ++slot)
    {
        editor.selectSlot(slot);
        const auto k = p.kind(slot);
        for (auto mode : {"Advanced", "Expert"})
        {
            click(mode);
            int visited = 0;
            auto *next = namedButton("Next parameter page");
            do
            {
                auto *controls = namedControl(editor, "Parameter controls");
                require(controls && controls->isVisible(), "attached bank is visible");
                for (auto *dial : controls->getChildren())
                    if (dial->isVisible())
                    {
                        ++visited;
                        require(controls->getLocalBounds().contains(dial->getBounds()), "bank control fits");
                    }
                ++pages;
                if (slot == 3 && visited <= 12)
                    save(juce::String(mode) == "Advanced" ? "advanced" : "expert");
                if (!next->isEnabled()) break;
                require(visited < 512, "finite parameter pages");
                next->onClick();
            } while (true);
            int expected = k == Kind::eq ? graphic::count : (int)specs(k).size();
            require(visited == expected + 4, "bank covers active EQ or complete parameter set and common controls");
        }
        click("Basic");
    }
    for (int i = 0; i < p.getParameters().size(); ++i)
        require(p.getParameters()[i]->getValue() == before[(size_t)i], "view changes leave automation untouched");
    require(pedalCount() == slots, "16 visible slots");
    editor.selectSlot(slots - 1);
    require(view->getViewArea().getRight() == board->getWidth(), "last slot and OUT visible at minimum size");
    save("chain-full");
    editor.setSize(1240, 860);
    auto *drop = dynamic_cast<juce::DragAndDropTarget *>(board);
    require(drop != nullptr, "board accepts dragging");
    juce::DragAndDropTarget::SourceDetails drag("ugc:" + juce::String(second), board->getChildComponent(second), {0, 90});
    require(drop->isInterestedInDragSource(drag), "gear drag");
    drop->itemDragMove(drag);
    drop->itemDropped(drag);
    require(p.order()[0] == second, "drop before first slot");
    editor.selectSlot(second);
    click("Expert");
    auto *search = dynamic_cast<juce::TextEditor *>(namedControl(editor, "Find parameter"));
    require(search && search->onTextChange, "search field");
    search->setText("no-match-anywhere", false);
    search->onTextChange();
    require(!namedControl(editor, "Parameter controls"), "no match removes previous controls");
    search->setText("s0_drive", false);
    search->onTextChange();
    auto *controls = namedControl(editor, "Parameter controls");
    require(controls != nullptr, "key search");
    auto *slider = controlIn(*controls, "Stage 1 / Drive / dB");
    require(slider && slider->isEnabled(), "stage gain accessible in expert view");
    const auto first = id(2, Kind::drive, "s0_drive"), other = id(second, Kind::drive, "s0_drive");
    const float initial = p.state.getRawParameterValue(first)->load();
    slider->setValue(11.5, juce::sendNotificationSync);
    require(std::abs(p.state.getRawParameterValue(other)->load() - 11.5f) < .001f &&
            p.state.getRawParameterValue(first)->load() == initial, "edited moved duplicate only");
    click("Basic");
    p.remove(2);
    editor.selectSlot(second);
    require(pedalCount() == slots - 1 && tail->isVisible() && tail->getButtonText() == "RESTORE" &&
                tail->isEnabled() && p.add(Kind::amp) == -1, "removed slot stays reserved");
    juce::TemporaryFile rig(".ugc");
    require(p.savePreset(rig.getFile()), "save full board");
    p.restore(2);
    p.move(second, 1);
    require(p.loadPreset(rig.getFile()) && !p.present(2) && p.order()[0] == second, "restore board order and hidden slot");
    p.restore(2);
    editor.selectSlot(2);
    require(pedalCount() == slots && p.state.getRawParameterValue(first)->load() == initial &&
                std::abs(p.state.getRawParameterValue(other)->load() - 11.5f) < .001f, "automation slot survived restore");
    auto *profile = p.state.getRawParameterValue(id(2,Kind::drive,"drive_link"));
    namedButton("Next preset")->onClick();
    require(profile->load() == 2, "advance from restored Klon to TS808");
    namedButton("Previous preset")->onClick();
    require(profile->load()==1 && std::abs(p.state.getRawParameterValue(other)->load() - 11.5f) < .001f,
            "preset navigation leaves duplicate unchanged");
    for (int i = 0; i < slots; ++i) p.remove(i);
    // The console test has no host event loop. Dispatch pending timers until this editor gets its tick.
    const auto deadline = juce::Time::getMillisecondCounterHiRes() + 2000;
    while (pedalCount() != 0 && juce::Time::getMillisecondCounterHiRes() < deadline)
    {
        juce::Timer::callPendingTimersSynchronously();
        juce::Thread::sleep(10);
    }
    require(pedalCount() == 0 && tail->isVisible() && tail->isEnabled() && tail->getButtonText() == "RESTORE" &&
                view->getViewArea().contains(tail->getBounds()) && !findButton(editor,"POWER")->isVisible(),
            "empty board keeps the restore button available");
    p.restore(3);
    editor.selectSlot(3);
    require(pedalCount() == 1, "single pedal after clearing board");
    namedButton("Previous rig")->onClick();
    require(p.factoryOrigin() == 30, "wrap back from user state");
    namedButton("Next rig")->onClick();
    require(p.factoryOrigin() == 0, "wrap forward");
    namedButton("Next rig")->onClick();
    require(p.factoryOrigin() == 4, "rig display order");
    editor.selectSlot(3);
    // Allow the status strip to refresh after the empty-board test before taking the screenshot.
    juce::Thread::sleep(60);
    juce::Timer::callPendingTimersSynchronously();
    save("rig-header");
    namedButton("Browse factory rigs")->onClick();
    auto *query = dynamic_cast<juce::TextEditor *>(namedControl(editor, "Find rig"));
    auto *results = dynamic_cast<juce::ListBox *>(namedControl(editor, "Matching rigs"));
    require(query && results && results->getListBoxModel()->getNumRows() == 31, "factory browser");
    save("rig-browser");
    namedButton("Lead")->onClick();
    require(results->getListBoxModel()->getNumRows() == 4, "filter category");
    query->setText("ocd HP", false);
    query->onTextChange();
    require(results->getListBoxModel()->getNumRows() == 1 && p.factoryOrigin() == 4, "gear search preserves chain");
    query->onReturnKey();
    require(p.factoryOrigin() == 27, "recall matching lead");
    query->setText("no-such-tone", false);
    query->onTextChange();
    query->onReturnKey();
    require(results->getListBoxModel()->getNumRows() == 0 && p.factoryOrigin() == 27, "empty search");
    std::cout << "Editor workflow passed: " << pages << " pages, 13 FX, 16 slots, search, automation and rig recall\n";
}
static void editorPreviews(const juce::File &root)
{
    UGCProcessor ui;
    ui.factoryModule(2, 4);
    ui.factoryModule(3, 12);
    ui.factoryModule(4, 7);
    ui.setValue(ugc::id(4, ugc::Kind::cabinet, "mic0_type"), 1);
    ui.setValue(ugc::id(4, ugc::Kind::cabinet, "mic1_type"), 3);
    ui.setValue(ugc::id(7, ugc::Kind::reverb, "algorithm"), 1);
    ui.setValue(ugc::id(6, ugc::Kind::delay, "mode"), 3);
    ui.setValue(ugc::id(5, ugc::Kind::chorus, "voices"), 4);
    int eq = ui.add(ugc::Kind::eq), mic = ui.add(ugc::Kind::ir), pre = ui.add(ugc::Kind::preamp);
    ui.factoryModule(pre, 5);
    const int plusSlot = ui.add(ugc::Kind::reverbPlus);
    const int namSlot = ui.add(ugc::Kind::nam);
    require(ui.loadNAM(namSlot, root.getChildFile("vendor/NeuralAmpModelerCore-0.6.2/example_models/lstm.nam")).isEmpty(),
            "NAM preview model");
    ui.setPlayConfigDetails(2, 2, 48000, 256);
    ui.prepareToPlay(48000, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor(ui.createEditor());
    juce::Component::SafePointer<ugc::ui::ModuleHelpWindow> helpLifetime;
    for (auto item : {std::pair<int, const char *>{3, "amp"},
                      {1, "compressor"},
                      {0, "gate"},
                      {eq, "eq"},
                      {mic, "mic"},
                      {pre, "preamp"},
                      {4, "cabinet"},
                      {6, "delay"},
                      {5, "chorus"},
                      {7, "reverb"},
                      {plusSlot, "reverb-plus"},
                      {namSlot, "nam"},
                      {2, "drive"}})
    {
        dynamic_cast<UGCEditor *>(editor.get())->selectSlot(item.first);
        juce::Image img(juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);
        juce::Graphics g(img);
        editor->paintEntireComponent(g, true);
        auto file = root.getChildFile("build/preview-" + juce::String(item.second) + ".png");
        file.deleteFile();
        auto stream = file.createOutputStream();
        juce::PNGImageFormat png;
        require(stream && png.writeImageToStream(img, *stream), "UI preview");
        stream.reset();
        if (item.first == 0)
        {
            require(findButton(*editor,"GATE PRESETS") && findButton(*editor,"Detector filters ...") &&
                    findButton(*editor,"Learn noise") && findButton(*editor,"Apply threshold") &&
                    !findButton(*editor,"Apply threshold")->isEnabled() && controlIn(*editor,"Pick sensitivity") &&
                    controlIn(*editor,"Sustain preserve"), "gate controls and noise actions");
        }
        if (item.first == eq)
        {
            auto *flat = findButton(*editor, "Flat / 0 dB");
            require(flat && flat->onClick && ui.analysedSlot.load() == -1 &&
                    !findButton(*editor, "Analyzer & range ...") && !findButton(*editor, "Band 1 ...") &&
                    !findButton(*editor, "More controls ..."), "five-band EQ hides legacy controls and stops FFT");
            for (const auto &band : ugc::graphic::bands)
                require(controlIn(*editor, band.label), "five-band fader visible");
            ui.factoryModule(eq, 2);
            flat->onClick();
            for (const auto &band : ugc::graphic::bands)
                require(ui.state.getRawParameterValue(ugc::id(eq, ugc::Kind::eq, band.key))->load() == 0,
                        "flat button zeroes all bands");
        }
        if (item.first == 1)
        {
            require(findButton(*editor, "COMP PRESETS") && findButton(*editor, "Detector ...") &&
                    findButton(*editor, "Curve & timing ...") && findButton(*editor, "Release ...") &&
                    findButton(*editor, "Colour ...") && findButton(*editor, "Auto makeup ...") &&
                    controlIn(*editor,"Pick preserve") && controlIn(*editor,"Sustain (dB)"),
                    "compressor face and detail controls");
        }
        if (item.first == plusSlot)
        {
            auto *view = dynamic_cast<UGCEditor *>(editor.get());
            for (int mode : {0, 1, 2})
            {
                auto *type = controlIn<juce::ComboBox>(*editor, "Effect");
                require(type && type->getNumItems() == 3, "Reverb+ selector");
                type->setSelectedId(mode+1, juce::sendNotificationSync);
                view->selectSlot(plusSlot);
                require((findButton(*editor,"Cloud texture ...") != nullptr) == (mode == 0) &&
                        (findButton(*editor,"Pitch voices ...") != nullptr) == (mode == 1) &&
                        (findButton(*editor,"Reverse envelope ...") != nullptr) == (mode == 2),
                        "Reverb+ mode details");
            }
            auto *sync = controlIn<juce::TextButton>(*editor, "Tempo sync");
            require(sync && controlIn(*editor, "Reverse time"), "Reverse free time");
            sync->setToggleState(true, juce::sendNotificationSync);
            view->selectSlot(plusSlot);
            require(controlIn<juce::ComboBox>(*editor, "Division") && !controlIn(*editor, "Reverse time"),
                    "Reverse sync division");
            auto *button = findButton(*editor, "Separate Dry / Wet");
            require(button && button->onClick, "Reverb+ split button");
            button->onClick();
            view->selectSlot(plusSlot);
            require(controlIn(*editor,"Dry") && controlIn(*editor,"Wet"), "Reverb+ split knobs");
        }
        if (juce::String(item.second) == "reverb")
        {
            auto *view = dynamic_cast<UGCEditor *>(editor.get());
            for (int mode : {0, 1, 3, 4, 5, 6, 2})
            {
                auto *type = controlIn<juce::ComboBox>(*editor, "Type");
                require(type && type->getNumItems() == 7, "reverb type selector");
                type->setSelectedId(mode+1, juce::sendNotificationSync);
                view->selectSlot(7);
                require((controlIn<juce::ComboBox>(*editor,"Algorithm") != nullptr) == (mode == 0) &&
                        (findButton(*editor,"Spring tank ...") != nullptr) == (mode == 6) &&
                        (findButton(*editor,"Plate tank ...") != nullptr) == (mode == 5) &&
                        (findButton(*editor,"Early reflections ...") != nullptr) == (mode < 5),
                         "reverb panel follows type");
            }
            auto *button = findButton(*editor, "Separate Dry / Wet");
            require(button && button->onClick, "reverb separate button");
            button->onClick();
            view->selectSlot(7);
            require(controlIn(*editor,"Dry") && controlIn(*editor,"Wet"), "reverb dry and wet knobs");
        }
        if (juce::String(item.second) == "amp")
        {
            auto *gain = controlIn(*editor, "Gain");
            require(gain && gain->getMaximum() == 10 && findButton(*editor, "Amp Gain ..."),
                    "amp preset exposes gain macro and profile");
            const auto *stage = ui.state.getRawParameterValue(ugc::id(3, ugc::Kind::amp, "s0_drive"));
            const auto before = stage->load();
            gain->setValue(8, juce::sendNotificationSync);
            require(ui.state.getRawParameterValue(ugc::id(3, ugc::Kind::amp, "amp_gain"))->load() == 8 &&
                        stage->load() == before, "amp gain leaves stage base editable");
            gain->setValue(5, juce::sendNotificationSync);
        }
        if (juce::String(item.second) == "chorus")
        {
            auto *ugcEditor = dynamic_cast<UGCEditor *>(editor.get());
            for (const auto mode : {ugc::modulation::phaser, ugc::modulation::flanger, ugc::modulation::chorus})
            {
                auto *effect = controlIn<juce::ComboBox>(*editor, "Effect");
                require(effect && effect->getNumItems() == 3, "three modulation modes on the pedal");
                effect->setSelectedId((int)mode + 1, juce::sendNotificationSync);
                require(ui.state.getRawParameterValue(ugc::id(5, ugc::Kind::chorus, "mod_mode"))->load() == mode,
                        "front effect selector writes the automation parameter");
                ugcEditor->selectSlot(5);
                require((controlIn(*editor, "Centre frequency") != nullptr) == (mode == ugc::modulation::phaser) &&
                        (controlIn(*editor, "Comb delay") != nullptr) == (mode == ugc::modulation::flanger) &&
                        (findButton(*editor, "Voice 1 ...") != nullptr) == (mode == ugc::modulation::chorus),
                        "modulation controls follow selected effect");
            }
        }
        if (juce::String(item.second) == "delay")
        {
            ui.setValue(ugc::id(6, ugc::Kind::delay, "mode"), 0);
            ui.setValue(ugc::id(6, ugc::Kind::delay, "sync"), 1);
            dynamic_cast<UGCEditor *>(editor.get())->selectSlot(6);
            auto *division = controlIn<juce::ComboBox>(*editor, "Division");
            require(division && division->isEnabled() && division->getNumItems() == 10, "front Division exposes straight, dotted and triplet notes");
            auto legacyId = ugc::id(6, ugc::Kind::delay, "division");
            auto tripletId = ugc::id(6, ugc::Kind::delay, "triplet_division");
            division->setSelectedId(8, juce::sendNotificationSync);
            require(ui.state.getRawParameterValue(tripletId)->load() == 2 && division->getText() == "1/8 T",
                    "choosing a triplet in the front menu sets the triplet lane");
            ui.setValue(legacyId, 0);
            require(division->getText() == "1/8 T", "active triplet keeps its timing during legacy automation");
            division->setSelectedId(3, juce::sendNotificationSync);
            require(ui.state.getRawParameterValue(tripletId)->load() == 0 &&
                        ui.state.getParameter(legacyId)->getValue() == 2.f / 5 && division->getText() == "1/8 dotted",
                    "returning to a dotted note restores original Division automation mapping");
            ui.setValue(ugc::id(6, ugc::Kind::delay, "mode"), 3);
            auto *dry = controlIn(*editor, "Dry"), *wet = controlIn(*editor, "Wet");
            require(dry && wet, "delay exposes separate dry and wet knobs");
            wet->setValue(.35, juce::sendNotificationSync);
            dry->setValue(.8, juce::sendNotificationSync);
            require(std::abs(wet->getValue() - .35) < .0001 && dry->getTextFromValue(.8) == "80.0%" &&
                        std::abs(wet->getValueFromText("35%") - .35) < .0001,
                    "delay levels edit independently in percent");
            auto *combine = findButton(*editor, "Combine Dry / Wet");
            require(combine && combine->onClick, "split delay offers combine");
            combine->onClick();
            dynamic_cast<UGCEditor *>(editor.get())->selectSlot(6);
            auto *split = findButton(*editor, "Separate Dry / Wet");
            auto *mixKnob = controlIn(*editor, "MIX");
            require(split && split->onClick && mixKnob && !controlIn(*editor, "Dry") &&
                        !controlIn(*editor, "Wet") && std::abs(mixKnob->getValue() - .35 / 1.15) < .0001,
                    "combine replaces both knobs with the current wet percentage");
            split->onClick();
            dynamic_cast<UGCEditor *>(editor.get())->selectSlot(6);
            dry = controlIn(*editor, "Dry");
            wet = controlIn(*editor, "Wet");
            require(dry && wet && std::abs(dry->getValue() - .8) < .0001 &&
                        std::abs(wet->getValue() - .35) < .0001 && findButton(*editor, "Combine Dry / Wet"),
                    "separating restores both levels and the combine button");
        }
        if (juce::String(item.second) == "cabinet")
            require(findButton(*editor, "Cone placement ..."), "cabinet cone placement controls accessible");
        if (juce::String(item.second) == "drive")
        {
            editor->setSize(1080, 860);
            auto narrow = editor->createComponentSnapshot(editor->getLocalBounds());
            auto minimum = root.getChildFile("build/preview-drive-minimum.png");
            minimum.deleteFile();
            auto output = minimum.createOutputStream();
            require(output && png.writeImageToStream(narrow, *output), "minimum-width drive preview");
            editor->setSize(1240, 860);
        }
    }
    {
        dynamic_cast<UGCEditor *>(editor.get())->selectSlot(2);
        auto *drive = controlIn(*editor, "Drive");
        require(drive && drive->getMinimum() == 0 && drive->getMaximum() == 10, "front pedal drive range");
        const auto base = ui.state.getRawParameterValue(ugc::id(2, ugc::Kind::drive, "s0_drive"))->load();
        drive->setValue(8, juce::sendNotificationSync);
        require(ui.state.getRawParameterValue(ugc::id(2, ugc::Kind::drive, "pedal_drive"))->load() == 8 &&
                    ui.state.getRawParameterValue(ugc::id(2, ugc::Kind::drive, "s0_drive"))->load() == base,
                "front pedal knob edits linked control independently of Stage 1");
        drive->setValue(5, juce::sendNotificationSync);
        auto *help = findButton(*editor, "HELP"), *preset = findButton(*editor, "PRESET");
        require(help && help->isVisible() && help->onClick, "Drive HELP accessible");
        editor->setSize(1080, 860);
        require(preset && !preset->getBounds().intersects(help->getBounds()),
                "HELP fits minimum editor width");
        editor->setSize(1240, 860);
        std::vector<float> parameters;
        for (auto *parameter : ui.getParameters())
            parameters.push_back(parameter->getValue());
        help->onClick();
        auto &desktop = juce::Desktop::getInstance();
        for (int i = 0; i < desktop.getNumComponents(); ++i)
            if (auto *window = dynamic_cast<ugc::ui::ModuleHelpWindow *>(desktop.getComponent(i)))
                helpLifetime = window;
        require(helpLifetime && helpLifetime->isVisible() && !helpLifetime->isCurrentlyModal(),
                "non-modal help window opens");
        auto *content = helpLifetime->getContentComponent();
        auto named = [&](const char *name)
        {
            for (auto *child : content->getChildren())
                if (child->getName() == name)
                    return child;
            return (juce::Component *)nullptr;
        };
        auto *search = dynamic_cast<juce::TextEditor *>(named("Module Help Search"));
        auto *list = dynamic_cast<juce::ListBox *>(named("Module Help Contents"));
        auto *reader = dynamic_cast<juce::Viewport *>(named("Module Help Reader"));
        auto *language = dynamic_cast<juce::ComboBox *>(named("Module Help Language"));
        require(search && list && reader && language,
                "help search, contents, language and scroll reader present");
        require(language->getSelectedId() == 1, "help defaults to Korean");
        auto snapshot = [&](const juce::String &name)
        {
            auto img = content->createComponentSnapshot(content->getLocalBounds());
            auto fileName = name.replace(" / ", "-").replaceCharacter(' ', '-');
            auto file = root.getChildFile("build/preview-help-" + fileName + ".png");
            file.deleteFile();
            auto output = file.createOutputStream();
            juce::PNGImageFormat png;
            require(output && png.writeImageToStream(img, *output), "help preview");
        };
        const int driveTopics = list->getListBoxModel()->getNumRows();
        require(driveTopics == 11, "Drive reference includes Pedal Drive profiles");
        snapshot("start");
        list->selectRow(0);
        require(reader->getViewedComponent()->getDescription().contains("Clipped path blend"),
                "front controls documented");
        snapshot("knobs");
        reader->setViewPosition(0, 10000);
        require(reader->getViewPositionY() > 0, "long help page scrolls");
        snapshot("knobs-end");
        search->setText(juce::String::fromUTF8("배음"), false);
        search->onTextChange();
        require(list->getListBoxModel()->getNumRows() > 0, "Korean function search");
        snapshot("harmonics");
        search->setText(juce::String::fromUTF8("헤드룸"), false);
        search->onTextChange();
        require(list->getListBoxModel()->getNumRows() > 0, "Korean headroom search");
        search->setText("no-such-control-xyz", false);
        search->onTextChange();
        require(list->getListBoxModel()->getNumRows() == 0, "help no-results handling");
        findButton(*content, juce::String::fromUTF8("지우기"))->onClick();
        search->onTextChange();
        require(list->getListBoxModel()->getNumRows() == driveTopics, "clear restores complete help contents");
        list->selectRow(4);
        helpLifetime->setSize(680, 480);
        findButton(*content, "A+")->onClick();
        findButton(*content, "A+")->onClick();
        snapshot("minimum");
        helpLifetime->setSize(920, 700);
        std::vector<int> koreanLineCounts;
        for (int i = 0; i < driveTopics; ++i)
        {
            list->selectRow(i);
            koreanLineCounts.push_back(
                juce::StringArray::fromLines(reader->getViewedComponent()->getDescription()).size());
        }
        language->setSelectedId(2, juce::sendNotificationSync);
        require(list->getSelectedRow() == driveTopics - 1 && list->getListBoxModel()->getNumRows() == driveTopics,
                "language switch preserves topic and full contents");
        require(findButton(*content, "Copy text") && findButton(*content, "Clear"),
                "English help controls localised");
        require(list->getListBoxModel()->getNameForRow(0) == "Front-panel knobs",
                "English contents localised");
        for (int i = 0; i < driveTopics; ++i)
        {
            list->selectRow(i);
            auto text = reader->getViewedComponent()->getDescription();
            require(text.length() > 100 &&
                        juce::StringArray::fromLines(text).size() == koreanLineCounts[(size_t)i],
                    "English translation covers every section and entry");
            for (auto character : text)
                require(character < 0xac00 || character > 0xd7af,
                        "English article has no untranslated Korean");
        }
        list->selectRow(0);
        snapshot("english-start");
        list->selectRow(0);
        require(reader->getViewedComponent()->getDescription().contains("Clipped path blend"),
                "English front knobs documented");
        snapshot("english-knobs");
        reader->setViewPosition(0, 300);
        language->setSelectedId(1, juce::sendNotificationSync);
        require(list->getSelectedRow() == 0 && reader->getViewPositionY() > 0,
                "translation keeps topic and relative reading position");
        language->setSelectedId(2, juce::sendNotificationSync);
        search->setText(juce::String::fromUTF8("배음"), false);
        search->onTextChange();
        require(list->getListBoxModel()->getNumRows() > 0 &&
                    reader->getViewedComponent()->getDescription().contains("harmonic"),
                "Korean query finds English help");
        const int matches = list->getListBoxModel()->getNumRows();
        const auto topic = list->getSelectedRow();
        language->setSelectedId(1, juce::sendNotificationSync);
        require(list->getListBoxModel()->getNumRows() == matches && list->getSelectedRow() == topic &&
                    search->getText() == juce::String::fromUTF8("배음"),
                "switch language preserves query and results");
        search->setText("HARMONICS", false);
        search->onTextChange();
        require(list->getListBoxModel()->getNumRows() > 0, "English function query finds Korean help");
        language->setSelectedId(2, juce::sendNotificationSync);
        snapshot("english-search");
        search->setText("no-such-control-xyz", false);
        search->onTextChange();
        require(reader->getViewedComponent()->getDescription() == "No results found" &&
                    !findButton(*content, "Copy text")->isEnabled(),
                "English no-results message and copy state");
        language->setSelectedId(1, juce::sendNotificationSync);
        require(reader->getViewedComponent()->getDescription() ==
                    juce::String::fromUTF8("검색 결과가 없습니다"),
                "no-results state translates without losing search");
        language->setSelectedId(2, juce::sendNotificationSync);
        findButton(*content, "Clear")->onClick();
        search->onTextChange();
        list->selectRow(4);
        helpLifetime->setSize(680, 480);
        require(!language->getBounds().intersects(search->getBounds()), "language control fits minimum size");
        snapshot("english-minimum");
        helpLifetime->setSize(920, 700);
        auto *stage = findButton(*editor, "Stage 1 ...");
        require(stage && stage->onClick, "Drive stage details available");
        stage->onClick();
        require(!content->isCurrentlyBlockedByAnotherModalComponent(),
                "help remains usable beside detail popup");
        helpLifetime->closeButtonPressed();
        require(!helpLifetime->isVisible(), "help closes");
        help->onClick();
        require(helpLifetime->isVisible(), "help reopens existing window");
        require(language->getSelectedId() == 2 && list->getSelectedRow() == 4,
                "reopening help retains language and topic");
        helpLifetime->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
        require(!helpLifetime->isVisible(), "Escape closes help");
        struct ReferenceCheck { int slot; const char *title, *topic, *query; };
        std::array<bool, (size_t)ugc::Kind::count> documented{};
        for (const auto &check : {ReferenceCheck{6, "DELAY", "Tape motion", "흔들림"},
                                  ReferenceCheck{7, "REVERB", "Plate tank / Spring tank", "스프링"},
                                  ReferenceCheck{namSlot, "NAM", "NAM capture", "모델"},
                                  ReferenceCheck{pre, "MIC PREAMP", "Mic Preamp", "포화"},
                                  ReferenceCheck{mic, "IR / WAV", "Mic A / Mic B", "극성"},
                                  ReferenceCheck{0, "GATE", "Noise & meters", "잡음"},
                                  ReferenceCheck{eq, "EQ", "Five-band EQ", "팜뮤트"},
                                  ReferenceCheck{1,"COMPRESSOR","Touch & colour","피킹"},
                                  ReferenceCheck{plusSlot, "REVERB+", "Shimmer", "음정"},
                                  ReferenceCheck{5, "PHASE SHIFTER", "Phaser", "빗살"},
                                  ReferenceCheck{3, "AMP", "Master stage", "마스터"},
                                  ReferenceCheck{4, "CABINET", "3D mic placement", "수음"},
                                  ReferenceCheck{2, "DRIVE", "Pedal Drive", "연동"}})
        {
            documented[(size_t)ui.kind(check.slot)] = true;
            auto expectedTitle = juce::String("Ultra Gig Chain / ") + check.title + " HELP";
            dynamic_cast<UGCEditor *>(editor.get())->selectSlot(check.slot);
            require(help->isVisible(), "HELP visible on documented effect");
            if (check.slot != 6)
                require(helpLifetime->isVisible() && helpLifetime->getName() == expectedTitle,
                        "open help follows the selected effect");
            help->onClick();
            require(helpLifetime->getName() == expectedTitle && language->getSelectedId() == 2 &&
                        search->getText().isEmpty(), "correct effect manual and retained language");
            auto *contents = list->getListBoxModel();
            const int count = contents->getNumRows();
            juce::StringArray englishSections;
            for (int row = 0; row < count; ++row)
                englishSections.add(contents->getNameForRow(row));
            require(englishSections.contains(check.topic), "effect-specific topic is present");
            for (int lang : {1, 2})
            {
                language->setSelectedId(lang, juce::sendNotificationSync);
                require(contents->getNumRows() == count, "both translations have the same topic count");
                juce::String manual;
                for (int row = 0; row < count; ++row)
                {
                    list->selectRow(row);
                    auto body = reader->getViewedComponent()->getDescription();
                    require(body.length() > 100, "every topic opens with explanatory text");
                    bool hasKorean = false;
                    for (auto ch : body)
                        hasKorean |= ch >= 0xac00 && ch <= 0xd7a3;
                    require(hasKorean == (lang == 1), "body is in the selected language");
                    manual += body + "\n";
                }
                for (const auto &spec : ugc::specs(ui.kind(check.slot)))
                {
                    auto label = spec.name;
                    if (label.startsWith("Band ") && label.contains(" / "))
                        label = label.fromFirstOccurrenceOf(" / ", false, false);
                    if (label.startsWith("Mic A / ") || label.startsWith("Mic B / ") || (label.startsWith("Stage ") && label.contains(" / ")))
                        label = label.fromFirstOccurrenceOf(" / ", false, false);
                    if (label.startsWith("Custom curve point "))
                        label = "Custom curve point";
                    if (!manual.containsIgnoreCase(label))
                        std::cerr << check.title << " missing control " << spec.name << "\n";
                    require(manual.containsIgnoreCase(label), "each current control appears in the manual");
                }
                if (check.slot == 4)
                    require(manual.contains("+ MIC B") && manual.contains("Copy A to B") &&
                                manual.contains("Reset B") && manual.contains("Invert polarity"),
                            "cabinet microphone placement and mix actions");
                if (check.slot == 7 || check.slot == pre || check.slot == mic)
                {
                    if (check.slot == 7)
                        require(manual.contains("VERB PRESETS") && manual.contains("Combine Dry / Wet")
                                    && manual.contains("Separate Dry / Wet"), "reverb preset and level actions");
                    if (check.slot == pre)
                        require(manual.contains("PREAMP PRESETS") && manual.contains("Stage 1"), "preamp preset and drive controls");
                    if (check.slot == mic)
                        require(manual.contains("LOAD MIC A IR") && manual.contains("LOAD MIC B IR"), "IR load actions");
                    if (lang == 1)
                    {
                        list->selectRow(englishSections.indexOf(check.topic));
                        snapshot(juce::String(check.title) + "-ko");
                    }
                }
                if (ui.kind(check.slot) == ugc::Kind::chorus)
                {
                    search->setText(lang == 1 ? "Comb delay" : juce::String::fromUTF8("빗살"), false);
                    search->onTextChange();
                    require(contents->getNumRows() == 1 && contents->getNameForRow(0).contains("Flanger"),
                            "a control name or its Korean description finds the flanger page");
                    list->selectRow(0);
                    const auto body = reader->getViewedComponent()->getDescription();
                    require(body.contains("Flange sweep") && body.contains("2 ms") && body.contains("50%"),
                            "both languages explain flanger depth relative to base delay");
                    search->setText({}, false);
                    search->onTextChange();
                    if (lang == 1)
                    {
                        list->selectRow(englishSections.indexOf("Flanger"));
                        snapshot("phase-shifter-ko");
                    }
                }
            }
            if (ui.kind(check.slot) == ugc::Kind::delay)
            {
                for (int lang : {1, 2})
                {
                    language->setSelectedId(lang, juce::sendNotificationSync);
                    const auto title = juce::String::fromUTF8(lang == 1 ? "Dry/Wet 분리·합치기" : "Dry/Wet · Combine / Separate");
                    for (auto query : {"합치기", "분리하기", "Combine Dry / Wet", "Separate Dry / Wet"})
                    {
                        search->setText(juce::String::fromUTF8(query), false);
                        search->onTextChange();
                        int row = 0;
                        while (row < contents->getNumRows() && contents->getNameForRow(row) != title)
                            ++row;
                        require(row < contents->getNumRows(), "Dry/Wet topic found by button name or Korean action");
                        list->selectRow(row);
                        const auto body = reader->getViewedComponent()->getDescription();
                        require(body.contains("Combine Dry / Wet") && body.contains("Separate Dry / Wet") &&
                                    body.contains("Linked level") && body.contains("60%"),
                                "Dry/Wet reference shows both actions, linked level and split example");
                    }
                    search->setText({}, false);
                    search->onTextChange();
                }
            }
            list->selectRow(englishSections.indexOf(check.topic));
            snapshot(check.title);
            search->setText(juce::String::fromUTF8(check.query), false);
            search->onTextChange();
            const int matches = contents->getNumRows();
            require(matches > 0, "Korean query matches in the English reference");
            list->selectRow(matches - 1);
            for (int lang : {1, 2})
            {
                language->setSelectedId(lang, juce::sendNotificationSync);
                require(contents->getNumRows() == matches && list->getSelectedRow() == matches - 1 &&
                            search->getText() == juce::String::fromUTF8(check.query),
                        "language switch retains the query, matches and selected topic");
            }
            helpLifetime->closeButtonPressed();
            require(!helpLifetime->isVisible(), "close effect manual");
            help->onClick();
            require(helpLifetime->isVisible() && language->getSelectedId() == 2 &&
                        search->getText() == juce::String::fromUTF8(check.query),
                    "reopening the same manual retains language and search");
        }
        for (size_t k = 1; k < documented.size(); ++k)
            require(documented[k], "HELP tested for every non-empty effect");
        helpLifetime->closeButtonPressed();
        for (int i = 0; i < ui.getParameters().size(); ++i)
            require(parameters[(size_t)i] == ui.getParameters()[i]->getValue(),
                    "help does not edit audio settings");
        std::cout << "All 13 FX HELP navigation and bilingual parameter coverage passed\n";
        std::cout << "Drive HELP navigation, Korean search, resizing, close/reopen and parameter isolation "
                     "passed\n";
        std::cout << "Bilingual HELP translation, cross-language search and reading-state checks passed\n";
    }
    ui.setValue(ugc::id(eq, ugc::Kind::eq, "layout"), 0);
    for (auto item : {std::pair<int, const char *>{3, "QUALITY"},
                      {3, "Master stage ..."},
                      {2, "Pedal Drive ..."},
                      {2, "Harmonic character ..."},
                      {2, "Drive focus ..."},
                      {pre, "Harmonic character ..."},
                      {pre, "Drive focus ..."},
                      {pre, "Touch & texture ..."},
                      {3, "Touch & texture ..."},
                      {3, "Input shaping ..."},
                      {3, "Custom curve ..."},
                      {4, "Speaker cuts ..."},
                      {4, "3D mic placement ..."},
                      {4, "Mic A ..."},
                      {4, "Mic B ..."},
                      {eq, "Analyzer & range ..."},
                      {eq, "Band 1 ..."},
                      {0, "Envelope ..."},
                      {0, "Detector filters ..."},
                      {0, "Detector ..."},
                      {1, "Detector ..."},
                      {1, "Curve & timing ..."},
                      {1, "Release ..."},
                      {1, "Colour ..."},
                      {1, "Auto makeup ..."},
                      {mic, "IR editing ..."},
                      {6, "Timing & routing ..."},
                      {6, "First echo ..."},
                      {6, "Repeats & colour ..."},
                      {6, "Tape motion ..."},
                      {6, "Tap 1 ..."},
                      {5, "Voice 1 ..."},
                      {7, "Tail & diffusion ..."},
                      {7, "Early reflections ..."},
                      {3, "I/O"}})
    {
        dynamic_cast<UGCEditor *>(editor.get())->selectSlot(item.first);
        auto *button = findButton(*editor, item.second);
        require(button && button->onClick, "detail control is accessible");
        button->onClick();
        if (item.first == 1 && juce::String(item.second) == "Release ...")
        {
            auto *slow = controlIn(*editor,"Slow release / ms");
            require(slow && !slow->isEnabled(), "slow recovery controls follow Dual mode");
        }
        if (item.first == 1 && juce::String(item.second) == "Auto makeup ...")
        {
            auto *depth = controlIn(*editor,"Auto depth");
            require(depth && !depth->isEnabled(), "automatic depth inactive without makeup");
        }
        if (juce::String(item.second) == "Repeats & colour ...")
        {
            auto *limit = controlIn(*editor, "Feedback limit / %");
            require(limit && limit->isEnabled(), "feedback ceiling visible in repeat controls");
            limit->setValue(50, juce::sendNotificationSync);
            require(std::abs(ui.state.getRawParameterValue(ugc::id(6, ugc::Kind::delay, "feedback_limit"))->load() - 50) < .001,
                    "editing the feedback ceiling sends the requested percent");
        }
        if (juce::String(item.second) == "Tap 1 ...")
        {
            auto *unit = controlIn<juce::ComboBox>(*editor, "Tap 1 division");
            require(unit && unit->getNumItems() == 11 && unit->getText() == "Milliseconds", "tap timing selector");
            unit->setSelectedId(9, juce::sendNotificationSync);
            require(ui.state.getRawParameterValue(ugc::id(6, ugc::Kind::delay, "tap0_division"))->load() == 8,
                    "individual tap choice reaches the parameter");
        }
        auto img = editor->createComponentSnapshot(editor->getLocalBounds());
        auto name = juce::String(item.second)
                        .upToFirstOccurrenceOf(" ...", false, false)
                        .replaceCharacter(' ', '-')
                        .replaceCharacter('/', '-')
                        .toLowerCase();
        auto file = root.getChildFile("build/preview-detail-" +
                                      (item.first == pre ? "preamp-" + name : name) + ".png");
        file.deleteFile();
        auto stream = file.createOutputStream();
        juce::PNGImageFormat png;
        require(stream && png.writeImageToStream(img, *stream), "detail UI preview");
    }
    ui.setValue(ugc::id(4, ugc::Kind::cabinet, "mic_response"), 0);
    for (auto title : {"Mic A ...", "3D mic placement ..."})
    {
        dynamic_cast<UGCEditor *>(editor.get())->selectSlot(4);
        auto *button = findButton(*editor, title);
        require(button && button->onClick, "legacy response detail accessible");
        button->onClick();
        auto img = editor->createComponentSnapshot(editor->getLocalBounds());
        auto file = root.getChildFile(juce::String(title).startsWith("Mic") ? "build/preview-legacy-mic-a.png"
                                                                            : "build/preview-legacy-3d.png");
        file.deleteFile();
        auto stream = file.createOutputStream();
        juce::PNGImageFormat png;
        require(stream && png.writeImageToStream(img, *stream), "legacy UI preview");
    }
    editor.reset();
    require(!helpLifetime, "help window destroyed with editor");
    std::cout << "Editor previews and detail controls passed\n";
}
void featureChecks(const juce::File &);
void qualityChecks();
void recoveryChecks();
void characterChecks();
void cabinetChecks(const juce::File &, bool calibrate = false);
void cabinetSceneChecks(const juce::File &);
void preampChecks(const juce::File &, const juce::String &mode = {});
void microphoneChecks(const juce::File &, bool benchmarkOnly = false);
void advancedChecks(const juce::File &);
void presetFileChecks(const juce::File &, bool);
void spaceControlChecks();
void reverbPlusChecks();
void gateChecks();
void gateDI(const juce::File &);
void dynamicsChecks();
void chainDI(const juce::File &, int, char **);
void compressorDI(const juce::File &);
void realtimeChecks(const juce::File &);
void convolutionChecks();
void spikeChecks(const juce::File &, const juce::String &);
void performanceChecks(const juce::File &, bool);
void factoryRigChecks();
void factoryRigDI(const juce::File &, int, const juce::File &);
void namChecks(const juce::File &);
int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && juce::String(argv[2]) == "--nam")
    {
        namChecks(juce::File(argv[1]));
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--rigs")
    {
        factoryRigChecks();
        editorWorkflow(juce::File(argv[1]));
        return 0;
    }
    if (argc == 5 && juce::String(argv[2]) == "--rig-di")
    {
        factoryRigDI(juce::File(argv[1]), juce::String(argv[3]).getIntValue(), juce::File(argv[4]));
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--ui")
    {
        editorWorkflow(juce::File(argv[1]));
        editorPreviews(juce::File(argv[1]));
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--presets")
    {
        presetFileChecks(juce::File(argv[1]), true);
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--gate-di")
    {
        gateDI(juce::File(argv[1]));
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--gate")
    {
        gateChecks();
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--recovery")
    {
        recoveryChecks();
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--quality")
    {
        qualityChecks();
        return 0;
    }
    if (argc > 2 && (juce::String(argv[2]) == "--microphones" || juce::String(argv[2]) == "--mic-benchmark"))
    {
        microphoneChecks(juce::File(argv[1]), juce::String(argv[2]) == "--mic-benchmark");
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]).startsWith("--preamp"))
    {
        preampChecks(juce::File(argv[1]), juce::String(argv[2]));
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--scene")
    {
        cabinetSceneChecks(juce::File(argv[1]));
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--calibrate-presets")
    {
        cabinetChecks(juce::File(argv[1]), true);
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--cabinet")
    {
        cabinetChecks(juce::File(argv[1]));
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--chain-di")
    {
        chainDI(juce::File(argv[1]), argc, argv);
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--comp-di")
    {
        compressorDI(juce::File(argv[1]));
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--dynamics")
    {
        dynamicsChecks();
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--plus")
    {
        reverbPlusChecks();
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--space")
    {
        spaceControlChecks();
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--stress")
    {
        realtimeChecks(juce::File(argv[1]));
        return 0;
    }
    if (argc > 2 && (juce::String(argv[2]) == "--capture" || juce::String(argv[2]) == "--performance"))
    {
        performanceChecks(juce::File(argv[1]), juce::String(argv[2]) == "--capture");
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--convolution")
    {
        convolutionChecks();
        return 0;
    }
    if (argc > 2 && juce::String(argv[2]) == "--spikes")
    {
        spikeChecks(juce::File(argv[1]), argc > 3 ? juce::String(argv[3]) : juce::String());
        return 0;
    }
    // Optional hardware-free GUI harness: the production editor and processor, no audio device manager.
    if (juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFileNameWithoutExtension() ==
        "UGCUIReview")
    {
        UGCProcessor processor;
        struct ReviewWindow : juce::DocumentWindow
        {
            ReviewWindow(UGCProcessor &p)
                : DocumentWindow("UGC UI Review", juce::Colour(0xff141a1d), DocumentWindow::allButtons)
            {
                setUsingNativeTitleBar(true);
                setContentOwned(p.createEditor(), true);
                centreWithSize(getWidth(), getHeight());
                setVisible(true);
                juce::Process::makeForegroundProcess();
            }
            void closeButtonPressed() override
            {
                juce::MessageManager::getInstance()->stopDispatchLoop();
            }
        } window(processor);
        juce::MessageManager::getInstance()->runDispatchLoop();
        return 0;
    }
    {
        UGCProcessor p;
        p.setPlayConfigDetails(2, 2, 48000, 256);
        p.prepareToPlay(48000, 256);
        for (int s = 0; s < ugc::slots; ++s)
            p.remove(s);
        int eq = p.add(ugc::Kind::eq);
        require(eq >= 0, "add EQ");
        p.setValue("output", 0);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        double energy = 0;
        for (int block = 0; block < 100; ++block)
        {
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 256; ++j)
                    b.setSample(c, j,
                                .1f * std::sin((block * 256 + j) * 2 * juce::MathConstants<double>::pi * 440 /
                                               48000));
            p.processBlock(b, midi);
            for (int j = 0; j < 256; ++j)
            {
                require(std::isfinite(b.getSample(0, j)), "finite output");
                energy += b.getSample(0, j) * b.getSample(0, j);
            }
        }
        require(energy > 1, "signal passes");
        juce::MemoryBlock data;
        p.getStateInformation(data);
        UGCProcessor restored;
        restored.setStateInformation(data.getData(), (int)data.getSize());
        require(restored.present(eq) && restored.kind(eq) == ugc::Kind::eq, "state graph restore");
        auto before = p.order();
        p.restore(0);
        p.move(eq, -1);
        require(p.order() != before, "reorder");
        require(p.kind(eq) == ugc::Kind::eq, "stable slot identity");
        juce::Thread::sleep(150);
        require(std::abs(p.tunerHz.load() - 440) < 3, "tuner 440 Hz");
        p.releaseResources();
    }
    for (int k = 1; k < (int)ugc::Kind::count; ++k)
    {
        ugc::SlotDSP dsp;
        dsp.prepare(48000);
        auto &spec = ugc::specs((ugc::Kind)k);
        float values[ugc::maxParams]{};
        for (size_t i = 0; i < spec.size(); ++i)
            values[i] = spec[i].def;
        juce::AudioBuffer<float> b(2, 256), raw(2, 256);
        for (int block = 0; block < 50; ++block)
        {
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 256; ++j)
                {
                    float v = .15f * std::sin((block * 256 + j) * .071);
                    b.setSample(c, j, v);
                    raw.setSample(c, j, v);
                }
            dsp.process(b, raw, (ugc::Kind)k, values, 0, 0, 1, true, false, 120, nullptr);
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 256; ++j)
                    require(std::isfinite(b.getSample(c, j)) && std::abs(b.getSample(c, j)) < 10,
                            "module finite bounded output");
        }
        std::cout << ugc::name((ugc::Kind)k) << " OK\n";
    }
    for (double rate : {44100., 48000., 96000.})
    {
        UGCProcessor p;
        p.setPlayConfigDetails(2, 2, rate, 64);
        p.prepareToPlay(rate, 64);
        juce::AudioBuffer<float> buffer(2, 64);
        juce::MidiBuffer midi;
        double total = 0, maximum = 0;
        for (int block = 0; block < 700; ++block)
        {
            for (int c = 0; c < 2; ++c)
                for (int j = 0; j < 64; ++j)
                    buffer.setSample(c, j, .1f * std::sin((block * 64 + j) * .04));
            p.processBlock(buffer, midi);
            if (block >= 100)
            {
                total += p.cpuPercent.load();
                maximum = std::max(maximum, (double)p.cpuPercent.load());
            }
        }
        std::cout << "Default chain " << rate << " Hz / 64: mean " << total / 600 << "% peak " << maximum
                  << "% deadline; latency " << p.getLatencySamples() << " samples\n";
        p.releaseResources();
    }
    if (argc > 1)
    {
        juce::File root(argv[1]);
        namChecks(root);
        featureChecks(root);
        qualityChecks();
        advancedChecks(root);
        presetFileChecks(root, false);
        factoryRigChecks();
        recoveryChecks();
        gateChecks();
        dynamicsChecks();
        reverbPlusChecks();
        spaceControlChecks();
        characterChecks();
        cabinetChecks(root);
        cabinetSceneChecks(root);
        microphoneChecks(root);
        preampChecks(root);
        UGCProcessor p;
        for (int s = 0; s < ugc::slots; ++s)
            p.remove(s);
        int ir = p.add(ugc::Kind::ir);
        require(p.loadIR(ir, 0, root.getChildFile("tests/fixtures/two_tap.wav")).isEmpty(), "IR import");
        juce::MemoryBlock state;
        p.getStateInformation(state);
        UGCProcessor restored;
        restored.setStateInformation(state.getData(), (int)state.getSize());
        require(restored.irName(ir, 0) == "two_tap.wav", "embedded IR metadata restore");
        restored.setPlayConfigDetails(2, 2, 48000, 256);
        restored.setValue("output", 0);
        restored.prepareToPlay(48000, 256);
        juce::Thread::sleep(250);
        juce::AudioBuffer<float> b(2, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 20; ++i)
        {
            b.clear();
            restored.processBlock(b, midi);
        }
        require(restored.status().contains("IR ready"), "IR prepared on worker");
        b.clear();
        b.setSample(0, 0, 1);
        b.setSample(1, 0, 1);
        restored.processBlock(b, midi);
        require(b.getMagnitude(0, 0, 256) > .1f, "convolution responds to impulse");
        require(std::abs(b.getSample(0, 48)) > .05f, "second IR tap");
        restored.releaseResources();
        editorWorkflow(root);
        editorPreviews(root);
    }
    std::cout << "DSP and state checks passed\n";
    return 0;
}
