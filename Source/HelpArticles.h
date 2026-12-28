#pragma once
#include "Parameters.h"

namespace ugc::ui
{
enum class HelpLanguage { korean, english };

inline const char *translated(HelpLanguage language, const char *korean, const char *english)
{
    return language == HelpLanguage::english ? english : korean;
}
struct HelpEntry
{
    const char *title;
    const char *body;
};
struct Article
{
    const char *title;
    const char *intro;
    std::vector<HelpEntry> entries;
    juce::String text() const;
};
const std::vector<Article> &articles(Kind, HelpLanguage);
const char *helpModuleName(Kind);
}
