#include "RandomBar.h"

#include "PhlyTheme.h"

namespace phly::ui
{
namespace
{
    constexpr int menuTypeValueId = 1;
    constexpr int menuExcludeId = 2;

    /** Ortak ayar dosyası: ürün adıyla anahtarlanır. */
    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "random";
        options.filenameSuffix  = "settings";
        options.folderName      = "PhlyAudio";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }

    juce::PropertiesFile settingsFile()
    {
        const auto options = settingsOptions();
        return juce::PropertiesFile (options.getDefaultFile(), options);
    }

    std::set<juce::String> parseExcluded (const juce::String& text)
    {
        std::set<juce::String> result;

        for (const auto& part : juce::StringArray::fromTokens (text, ",", {}))
            if (part.trim().isNotEmpty())
                result.insert (part.trim());

        return result;
    }

    juce::String encodeExcluded (const std::set<juce::String>& excluded)
    {
        juce::StringArray parts;

        for (const auto& id : excluded)
            parts.add (id);

        return parts.joinIntoString (",");
    }
}

//==============================================================================
RandomBar::AmountBox::AmountBox (RandomBar& ownerToEdit)
    : owner (ownerToEdit)
{
    setTooltip ("Vary amount - drag to change, double-click for 50%");
}

void RandomBar::AmountBox::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    g.setColour (colControlFill);
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (colControlBorder);
    g.drawRoundedRectangle (bounds, 5.0f, 1.0f);

    auto fill = bounds.reduced (2.0f);
    fill.setWidth (fill.getWidth() * owner.amount);

    g.setColour (colAccent.withAlpha (0.28f));
    g.fillRoundedRectangle (fill, 4.0f);

    g.setColour (colText);
    g.setFont (font (11.0f, true));
    g.drawText (juce::String (juce::roundToInt (owner.amount * 100.0f)) + " %",
                getLocalBounds(), juce::Justification::centred);
}

void RandomBar::AmountBox::mouseDown (const juce::MouseEvent&)
{
    dragStart = owner.amount;
}

void RandomBar::AmountBox::mouseDrag (const juce::MouseEvent& e)
{
    const auto delta = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    const auto step = e.mods.isShiftDown() ? 0.002f : 0.008f;

    owner.amount = juce::jlimit (0.05f, 1.0f, dragStart + delta * step);
    owner.save();
    repaint();
}

void RandomBar::AmountBox::mouseDoubleClick (const juce::MouseEvent&)
{
    owner.amount = 0.5f;
    owner.save();
    repaint();
}

//==============================================================================
RandomBar::RandomBar (juce::AudioProcessorValueTreeState& stateToUse,
                      const phly::core::ModuleType& typeToUse,
                      juce::String pluginNameToUse)
    : state (stateToUse),
      type (typeToUse),
      pluginName (std::move (pluginNameToUse))
{
    load();

    for (auto* button : { &randomButton, &varyButton })
    {
        button->setColour (juce::TextButton::buttonColourId, colControlFill);
        button->setColour (juce::TextButton::textColourOffId, colTextMuted);
        addAndMakeVisible (*button);
    }

    randomButton.setTooltip ("New settings at random (output level untouched)");
    varyButton.setTooltip ("Vary the current settings");

    randomButton.onClick = [this] { randomise (false); };
    varyButton.onClick   = [this] { randomise (true); };

    addAndMakeVisible (amountBox);
}

RandomBar::~RandomBar() = default;

//==============================================================================
void RandomBar::resized()
{
    auto bounds = getLocalBounds();

    const auto amountWidth = 40;
    const auto varyWidth = 44;
    const auto gap = 4;

    randomButton.setBounds (bounds.removeFromLeft (bounds.getWidth() - amountWidth - varyWidth - 2 * gap));
    bounds.removeFromLeft (gap);
    varyButton.setBounds (bounds.removeFromLeft (varyWidth));
    bounds.removeFromLeft (gap);
    amountBox.setBounds (bounds);
}

//==============================================================================
bool RandomBar::isExcluded (const juce::String& paramId) const
{
    return excluded.count (paramId) > 0;
}

void RandomBar::setExcluded (const juce::String& paramId, bool shouldExclude)
{
    if (shouldExclude)
        excluded.insert (paramId);
    else
        excluded.erase (paramId);

    save();
}

bool RandomBar::showKnobMenu (const juce::String& paramId,
                              juce::Component* target,
                              std::function<void()> showValueEntry)
{
    juce::PopupMenu menu;
    menu.addItem (menuTypeValueId, "Type value...");
    menu.addItem (menuExcludeId, "Exclude from Random/Vary", true, isExcluded (paramId));

    juce::Component::SafePointer<RandomBar> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
                        [safe, paramId, showValueEntry] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            if (result == menuTypeValueId)
                            {
                                if (showValueEntry)
                                    showValueEntry();
                            }
                            else if (result == menuExcludeId)
                            {
                                safe->setExcluded (paramId, ! safe->isExcluded (paramId));
                            }
                        });

    return true;
}

//==============================================================================
void RandomBar::randomise (bool vary)
{
    using Randomizer = phly::core::ModuleRandomizer;

    std::map<juce::String, float> current;

    for (const auto& descriptor : type.params)
        if (const auto* value = state.getRawParameterValue (descriptor.id))
            current[descriptor.id] = value->load();

    juce::Random random; // zaman tabanlı: her tıklama yeni fikir

    auto values = Randomizer::generate (type, current,
                                        vary ? Randomizer::Mode::vary : Randomizer::Mode::randomize,
                                        amount, random);

    // Kullanıcının sabitlediği parametreler hiç yazılmaz (VARY'de de).
    Randomizer::removeExcluded (values, excluded);

    // APVTS üzerinden yazılır: arayüz, host ve preset kaydı aynı anda görür.
    for (const auto& [id, value] : values)
        if (auto* parameter = state.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

//==============================================================================
void RandomBar::load()
{
    auto settings = settingsFile();

    excluded = parseExcluded (settings.getValue (pluginName + ".excluded"));
    amount = juce::jlimit (0.05f, 1.0f,
                           (float) settings.getDoubleValue (pluginName + ".amount", 0.5));
}

void RandomBar::save() const
{
    auto settings = settingsFile();

    settings.setValue (pluginName + ".excluded", encodeExcluded (excluded));
    settings.setValue (pluginName + ".amount", (double) amount);
    settings.saveIfNeeded();
}
} // namespace phly::ui
