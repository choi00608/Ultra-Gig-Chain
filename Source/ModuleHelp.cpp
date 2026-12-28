#include "ModuleHelp.h"
#include "HelpArticles.h"
#include "GearUI.h"

namespace ugc::ui
{
namespace
{
juce::String utf8(const char *s)
{
    return juce::String::fromUTF8(s);
}
juce::Font font(float height, bool bold = false)
{
    return juce::Font(
        juce::FontOptions("Apple SD Gothic Neo", height, bold ? juce::Font::bold : juce::Font::plain));
}
class HelpDocument final : public juce::Component
{
  public:
    const Article *article = nullptr;
    HelpLanguage language = HelpLanguage::korean;
    float textSize = 16;
    void refresh()
    {
        width = -1;
        resized();
        repaint();
    }
    void resized() override
    {
        if (getWidth() < 80 || width == getWidth())
            return;
        width = getWidth();
        juce::AttributedString text;
        text.setLineSpacing(6);
        text.setWordWrap(juce::AttributedString::byWord);
        auto append = [&](const char *value, float size, bool bold, juce::Colour colour)
        { text.append(utf8(value), font(size, bold), colour); };
        const juce::Colour ink(0xff253335), secondary(0xff53645e), heading(0xff234c42);
        if (article)
        {
            append(article->title, textSize + 9, true, ink);
            append("\n\n", textSize, false, ink);
            append(article->intro, textSize, false, secondary);
            for (const auto &entry : article->entries)
            {
                append("\n\n", textSize, false, ink);
                append(entry.title, textSize + 1, true, heading);
                append("\n", textSize, false, ink);
                append(entry.body, textSize, false, ink);
            }
            setDescription(article->text());
        }
        else
        {
            const auto *headingText = translated(language, "검색 결과가 없습니다", "No results found");
            setDescription(utf8(headingText));
            append(headingText, textSize + 5, true, ink);
            append(
                translated(
                    language,
                    "\n\n노브 이름이나 기능을 한국어 또는 영어로 입력하세요. "
                    "지우기를 누르면 전체 목차로 돌아갑니다.",
                    "\n\nSearch by knob name or function. "
                    "Korean searches also work. Use Clear to return to all sections."),
                textSize, false, secondary);
        }
        layout.createLayout(text, (float)getWidth() - 56);
        setSize(getWidth(), (int)std::ceil(layout.getHeight()) + 64);
    }
    void paint(juce::Graphics &g) override
    {
        g.fillAll(juce::Colour(0xfff2efe6));
        layout.draw(g, {28.f, 28.f, (float)getWidth() - 56, layout.getHeight()});
    }

  private:
    int width = -1;
    juce::TextLayout layout;
};

class HelpContent final : public juce::Component, private juce::ListBoxModel
{
  public:
    explicit HelpContent(Kind module) : kind(module)
    {
        setName("UGC Module Help Content");
        theme.setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xff829b89));
        setLookAndFeel(&theme);
        title.setFont(font(23, true));
        title.setColour(juce::Label::textColourId, juce::Colour(0xffe5c68e));
        subtitle.setFont(font(14));
        subtitle.setColour(juce::Label::textColourId, juce::Colour(0xffbac7c3));
        search.setName("Module Help Search");
        search.setFont(font(16));
        search.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff121b1e));
        search.setColour(juce::TextEditor::textColourId, juce::Colour(0xfff2efe6));
        search.onTextChange = [this] { filter(); };
        clear.onClick = [this] { search.clear(); };
        smaller.onClick = [this] { scale(-1); };
        larger.onClick = [this] { scale(1); };
        copy.onClick = [this]
        {
            if (document.article)
                juce::SystemClipboard::copyTextToClipboard(document.article->text());
        };
        languageChoice.setName("Module Help Language");
        languageChoice.addItem(utf8("한국어"), 1);
        languageChoice.addItem("English", 2);
        languageChoice.setSelectedId(1, juce::dontSendNotification);
        languageChoice.setTooltip(utf8("도움말 언어 / Help language"));
        languageChoice.onChange = [this] { changeLanguage(); };
        navigation.setName("Module Help Contents");
        navigation.setModel(this);
        navigation.setRowHeight(40);
        navigation.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff202b2e));
        navigation.setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        reader.setName("Module Help Reader");
        reader.setViewedComponent(&document, false);
        reader.setScrollBarsShown(true, false);
        reader.setScrollOnDragMode(juce::Viewport::ScrollOnDragMode::never);
        document.setName("Module Help Document");
        for (auto *c :
             std::initializer_list<juce::Component *>{&title, &subtitle, &search, &clear, &smaller, &larger,
                                                      &copy, &languageChoice, &navigation, &reader})
            addAndMakeVisible(c);
        localiseControls();
        filter();
        setSize(920, 660);
    }
    void setModule(Kind module)
    {
        if (kind == module)
            return;
        kind = module;
        current = 0;
        search.setText({}, false);
        localiseControls();
        filter();
        navigation.repaint();
    }
    ~HelpContent() override
    {
        navigation.setModel(nullptr);
        reader.setViewedComponent(nullptr, false);
        setLookAndFeel(nullptr);
    }
    void resized() override
    {
        title.setBounds(20, 12, getWidth() - 250, 34);
        subtitle.setBounds(20, 48, getWidth() - 200, 24);
        languageChoice.setBounds(getWidth() - 160, 48, 140, 28);
        smaller.setBounds(getWidth() - 210, 19, 38, 28);
        larger.setBounds(getWidth() - 164, 19, 38, 28);
        copy.setBounds(getWidth() - 116, 19, 96, 28);
        search.setBounds(20, 82, getWidth() - 112, 32);
        clear.setBounds(getWidth() - 82, 82, 62, 32);
        navigation.setBounds(12, 130, 204, getHeight() - 142);
        reader.setBounds(228, 130, getWidth() - 240, getHeight() - 142);
        document.setSize(std::max(100, reader.getWidth() - reader.getScrollBarThickness()),
                         document.getHeight());
    }
    void paint(juce::Graphics &g) override
    {
        g.fillAll(juce::Colour(0xff172125));
        g.setColour(juce::Colour(0xfff2efe6));
        g.fillRect(reader.getBounds());
    }

  private:
    Kind kind;
    Theme theme;
    juce::Label title, subtitle;
    juce::TextEditor search;
    juce::ComboBox languageChoice;
    juce::TextButton clear{"Clear"}, smaller{"A-"}, larger{"A+"}, copy;
    juce::ListBox navigation;
    HelpDocument document;
    juce::Viewport reader;
    std::vector<int> visible;
    int current = 0;
    HelpLanguage language = HelpLanguage::korean;
    void localiseControls()
    {
        title.setText(juce::String(helpModuleName(kind)) + utf8(translated(language, " / 기능 설명", " / Control reference")),
                      juce::dontSendNotification);
        subtitle.setText(utf8(translated(language, "노브와 설정의 역할  ·  Esc로 닫기",
                                         "Knobs and functions  ·  Esc to close")),
                         juce::dontSendNotification);
        search.setTextToShowWhenEmpty(utf8(translated(language, "노브 / 기능 검색 (한국어 · English)",
                                                      "Search knobs / functions (KO · EN)")),
                                      juce::Colour(0xffa0b3ae));
        clear.setButtonText(utf8(translated(language, "지우기", "Clear")));
        clear.setTooltip(utf8(translated(language, "검색을 지우고 전체 목차를 표시합니다.",
                                         "Clear the search and show all sections.")));
        smaller.setTooltip(utf8(translated(language, "본문 글자 줄이기", "Smaller text")));
        larger.setTooltip(utf8(translated(language, "본문 글자 키우기", "Larger text")));
        copy.setButtonText(utf8(translated(language, "본문 복사", "Copy text")));
        document.language = language;
    }
    void changeLanguage()
    {
        const auto next = languageChoice.getSelectedId() == 2 ? HelpLanguage::english : HelpLanguage::korean;
        if (next == language)
            return;
        const auto scrollFraction =
            (double)reader.getViewPositionY() / std::max(1, document.getHeight() - reader.getViewHeight());
        language = next;
        localiseControls();
        filter();
        reader.setViewPosition(
            0, (int)std::lround(scrollFraction * std::max(0, document.getHeight() - reader.getViewHeight())));
        navigation.repaint();
    }
    int getNumRows() override
    {
        return (int)visible.size();
    }
    juce::String getNameForRow(int row) override
    {
        if (row < 0 || row >= (int)visible.size())
            return {};
        return utf8(articles(kind, language)[(size_t)visible[(size_t)row]].title);
    }
    void paintListBoxItem(int row, juce::Graphics &g, int width, int height, bool selected) override
    {
        if (row < 0 || row >= (int)visible.size())
            return;
        if (selected)
        {
            g.setColour(juce::Colour(0xff39483e));
            g.fillRoundedRectangle(3.f, 2.f, (float)width - 6, (float)height - 4, 5);
        }
        g.setColour(selected ? juce::Colour(0xffefcc89) : juce::Colour(0xffced8d3));
        g.setFont(font(14, selected));
        g.drawText(getNameForRow(row), 12, 0, width - 22, height, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged(int row) override
    {
        if (row < 0 || row >= (int)visible.size())
            return;
        current = visible[(size_t)row];
        document.article = &articles(kind, language)[(size_t)current];
        document.refresh();
        reader.setViewPosition(0, 0);
        copy.setEnabled(true);
    }
    void filter()
    {
        visible.clear();
        const auto tokens = juce::StringArray::fromTokens(search.getText().trim(), " ", "");
        for (size_t i = 0; i < articles(kind, language).size(); ++i)
        {
            // A language switch must not discard a Korean query or hide the selected topic.
            const auto text = articles(kind, HelpLanguage::korean)[i].text() + "\n" + articles(kind, HelpLanguage::english)[i].text();
            bool matches = true;
            for (const auto &token : tokens)
                matches &= text.containsIgnoreCase(token);
            if (matches)
                visible.push_back((int)i);
        }
        navigation.updateContent();
        if (visible.empty())
        {
            navigation.deselectAllRows();
            document.article = nullptr;
            document.refresh();
            reader.setViewPosition(0, 0);
            copy.setEnabled(false);
        }
        else
        {
            auto it = std::find(visible.begin(), visible.end(), current);
            const int row = it == visible.end() ? 0 : (int)std::distance(visible.begin(), it);
            navigation.selectRow(row);
            selectedRowsChanged(row);
        }
    }
    void scale(float delta)
    {
        document.textSize = std::clamp(document.textSize + delta, 14.f, 20.f);
        smaller.setEnabled(document.textSize > 14);
        larger.setEnabled(document.textSize < 20);
        document.refresh();
    }
};
} // namespace

ModuleHelpWindow::ModuleHelpWindow(Kind kind)
    : DocumentWindow("Ultra Gig Chain", juce::Colour(0xff172125), closeButton)
{
    setUsingNativeTitleBar(true);
    setResizable(true, false);
    setResizeLimits(680, 480, 1280, 1000);
    setContentOwned(new HelpContent(kind), false);
    setSize(920, 700);
    setModule(kind);
}
void ModuleHelpWindow::setModule(Kind kind)
{
    setName("Ultra Gig Chain / " + juce::String(helpModuleName(kind)) + " HELP");
    static_cast<HelpContent *>(getContentComponent())->setModule(kind);
}
void ModuleHelpWindow::showFor(juce::Component &owner)
{
    if (!isVisible())
    {
        // Offline hosts and headless editor checks may not expose a monitor yet.
        if (juce::Desktop::getInstance().getDisplays().getDisplayForRect(owner.getScreenBounds()))
            centreAroundComponent(&owner, getWidth(), getHeight());
        else
            setTopLeftPosition(40, 40);
    }
    setVisible(true);
    toFront(true);
}
void ModuleHelpWindow::closeButtonPressed()
{
    setVisible(false);
}
bool ModuleHelpWindow::keyPressed(const juce::KeyPress &key)
{
    if (key == juce::KeyPress::escapeKey || (key.getModifiers().isCommandDown() && key.getKeyCode() == 'W'))
    {
        closeButtonPressed();
        return true;
    }
    return DocumentWindow::keyPressed(key);
}
} // namespace ugc::ui
