#pragma once
#include "FactoryRigs.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace ugc::ui
{
class RigBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    RigBrowser(int origin, std::function<void(int)> recall)
        : current(origin), choose(std::move(recall))
    {
        setName("Factory rig browser");
        setSize(820, 498);
        addAndMakeVisible(search);
        search.setName("Find rig");
        search.setTextToShowWhenEmpty("Find a rig, pedal or amp", juce::Colour(0xffaba9a4));
        search.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff121213));
        search.setColour(juce::TextEditor::focusedOutlineColourId, accent);
        search.setBounds(456, 15, 344, 32);
        search.onTextChange = [this] { filter(); };
        search.onReturnKey = [this] { if (matches.size() == 1) activate(0); };
        for (size_t i = 0; i < categories.size(); ++i)
        {
            auto &button = categories[i];
            addAndMakeVisible(button);
            button.setName(i == 0 ? "All rigs" : rigs::groups[i - 1]);
            button.setBounds(18, 67 + (int)i * 46, 183, 38);
            button.setColour(juce::TextButton::textColourOnId, accent);
            button.onClick = [this, i] { category = (int)i; filter(); };
        }
        addAndMakeVisible(list);
        list.setName("Matching rigs");
        list.setRowHeight(53);
        list.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setBounds(218, 65, 585, 373);
        list.setMultipleSelectionEnabled(false);
        filter();
        if (const auto pos = rigs::position(current); pos >= 0)
        {
            list.selectRow(pos);
            list.scrollToEnsureRowIsOnscreen(pos);
        }
    }
    void setOrigin(int number)
    {
        if (number != current)
        {
            current = number;
            list.repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        g.fillAll(juce::Colour(0xff19191b));
        g.setColour(juce::Colour(0xff242426));
        g.fillRect(0, 0, getWidth(), 58);
        g.fillRect(list.getBounds());
        g.setColour(accent);
        g.setFont(juce::FontOptions(18, juce::Font::bold));
        g.drawText("FACTORY RIGS", 19, 0, 190, 58, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xffd1cec6));
        g.setFont(juce::FontOptions(14));
        g.drawText(juce::String(matches.size()) + "  /  " + juce::String(rigs::count),
                   218, 0, 150, 58, juce::Justification::centredLeft);
        if (matches.empty())
            g.drawText("No matches. Try All rigs or a shorter search.", list.getBounds(), juce::Justification::centred);
        g.drawText("Click a rig or press Return to replace the full chain. Save your edits before switching.",
                   19, 450, 780, 35, juce::Justification::centredLeft);
    }

private:
    const juce::Colour accent{0xffffbd60};
    int current, category = 0;
    std::function<void(int)> choose;
    juce::TextEditor search;
    std::array<juce::TextButton, std::size(rigs::groups) + 1> categories;
    std::vector<int> matches;
    juce::ListBox list{"Rigs", this};

    void filter()
    {
        const auto terms = juce::StringArray::fromTokens(search.getText().trim(), " \t", "");
        std::array<int, std::size(rigs::groups) + 1> totals{};
        matches.clear();
        for (int i = 0; i < rigs::count; ++i)
        {
            auto &r = rigs::library[i];
            const auto text = juce::String(r.name) + " " + rigs::groups[r.group] + " " + r.description + " " + r.gear;
            if (!std::all_of(terms.begin(), terms.end(), [&](const auto &t) { return text.containsIgnoreCase(t); }))
                continue;
            ++totals[0];
            ++totals[(size_t)r.group + 1];
            if (!category || category == r.group + 1)
                matches.push_back(i);
        }
        for (size_t i = 0; i < categories.size(); ++i)
        {
            categories[i].setButtonText(categories[i].getName() + "    " + juce::String(totals[i]));
            categories[i].setToggleState((int)i == category, juce::dontSendNotification);
        }
        list.deselectAllRows();
        list.updateContent();
        list.setVerticalPosition(0);
        repaint();
    }
    int getNumRows() override { return (int)matches.size(); }
    void paintListBoxItem(int row, juce::Graphics &g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= getNumRows()) return;
        const auto &r = rigs::library[matches[(size_t)row]];
        const bool active = current == r.number;
        if (active || selected)
            g.fillAll(juce::Colour(active ? 0xff423522 : 0xff363638));
        g.setColour(juce::Colour(0xff3a3937));
        g.drawHorizontalLine(h - 1, 0, (float)w);
        g.setColour(active ? accent : juce::Colour(0xffece9e2));
        g.setFont(juce::FontOptions(16, juce::Font::bold));
        g.drawText(r.name, 14, 4, 220, 22, juce::Justification::centredLeft);
        g.setFont(juce::FontOptions(13));
        g.setColour(juce::Colour(0xffb9b6af));
        g.drawText(r.description, 237, 4, w - 254, 22, juce::Justification::centredRight);
        g.drawText(r.gear, 14, 25, w - 28, 22, juce::Justification::centredLeft);
        if (active)
        {
            g.setColour(accent);
            g.fillRect(0, 0, 3, h - 1);
        }
    }
    void activate(int row)
    {
        if (row < 0 || row >= getNumRows()) return;
        choose(rigs::library[matches[(size_t)row]].number);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent &) override { activate(row); }
    void returnKeyPressed(int row) override { activate(row); }
};
}
