#include "RandomExclusions.h"

#include <iterator>

namespace phly::core::RandomExclusions
{
std::set<juce::String> parse (const juce::String& text)
{
    std::set<juce::String> ids;

    for (const auto& token : juce::StringArray::fromTokens (text, ",", ""))
    {
        const auto trimmed = token.trim();

        if (trimmed.isNotEmpty())
            ids.insert (trimmed);
    }

    return ids;
}

juce::String encode (const std::set<juce::String>& ids)
{
    juce::StringArray tokens;

    for (const auto& id : ids)
        tokens.add (id);

    return tokens.joinIntoString (",");
}

void removeExcluded (std::map<juce::String, float>& patch,
                     const std::set<juce::String>& excluded)
{
    if (excluded.empty())
        return;

    for (auto it = patch.begin(); it != patch.end();)
        it = excluded.count (it->first) > 0 ? patch.erase (it) : std::next (it);
}
} // namespace phly::core::RandomExclusions
