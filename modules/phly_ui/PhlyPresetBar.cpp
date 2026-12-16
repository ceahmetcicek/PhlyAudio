#include "PhlyPresetBar.h"

#include <map>

#include "PhlyTheme.h"

namespace phly::ui
{
namespace
{
    constexpr int arrowWidth = 24;
    constexpr int gap = 4;

    enum MenuIds
    {
        saveId = 1,
        saveAsId,
        deleteId,
        openFolderId,
        presetBaseId = 1000 // + giriş indeksi
    };
}

//==============================================================================
PhlyPresetBar::PhlyPresetBar (phly::core::PresetManager& manager)
    : presets (manager)
{
    // Oklar: kod noktasından üretilir (kaynak kodlama sorunlarından bağımsız).
    previousButton.setButtonText (juce::String::charToString (static_cast<juce::juce_wchar> (0x25C0))); // ◀
    nextButton.setButtonText (juce::String::charToString (static_cast<juce::juce_wchar> (0x25B6)));     // ▶

    previousButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");

    previousButton.onClick = [this] { presets.previous(); refresh(); };
    nextButton.onClick = [this] { presets.next(); refresh(); };

    addAndMakeVisible (previousButton);
    addAndMakeVisible (nextButton);

    setTooltip ("Presets - click for the list, save and delete");
    refresh();
    startTimerHz (4);
}

PhlyPresetBar::~PhlyPresetBar()
{
    stopTimer();
}

juce::Rectangle<int> PhlyPresetBar::nameArea() const
{
    return getLocalBounds().reduced (arrowWidth + gap, 0);
}

void PhlyPresetBar::resized()
{
    auto bounds = getLocalBounds();
    previousButton.setBounds (bounds.removeFromLeft (arrowWidth));
    nextButton.setBounds (bounds.removeFromRight (arrowWidth));
}

//==============================================================================
void PhlyPresetBar::refresh()
{
    const auto name = presets.getCurrentName();
    const auto modified = presets.isModified();

    if (name != shownName || modified != shownModified)
    {
        shownName = name;
        shownModified = modified;
        repaint();
    }
}

void PhlyPresetBar::timerCallback()
{
    refresh();
}

void PhlyPresetBar::paint (juce::Graphics& g)
{
    const auto area = nameArea().toFloat().reduced (0.5f);

    g.setColour (colControlFill);
    g.fillRoundedRectangle (area, 6.0f);

    g.setColour (juce::Colours::white.withAlpha (hovered ? 0.22f : 0.10f));
    g.drawRoundedRectangle (area, 6.0f, 1.2f);

    // Ad (+ değişiklik işareti) ve açılır menü işareti.
    const auto text = (shownName.isEmpty() ? juce::String ("Default") : shownName) + (shownModified ? " *" : "");
    auto textArea = nameArea().reduced (10, 0);
    const auto arrowArea = textArea.removeFromRight (12);

    g.setColour (shownName.isEmpty() ? colTextMuted : colText);
    g.setFont (font (12.5f, true));
    g.drawFittedText (text, textArea, juce::Justification::centred, 1, 0.8f);

    g.setColour (colTextMuted);
    g.drawText (juce::String::charToString (static_cast<juce::juce_wchar> (0x25BE)), arrowArea, // ▾
                juce::Justification::centred);
}

void PhlyPresetBar::mouseEnter (const juce::MouseEvent&) { hovered = true;  repaint(); }
void PhlyPresetBar::mouseExit  (const juce::MouseEvent&) { hovered = false; repaint(); }

void PhlyPresetBar::mouseUp (const juce::MouseEvent& e)
{
    if (nameArea().contains (e.getPosition()))
        showMenu();
}

//==============================================================================
void PhlyPresetBar::showMenu()
{
    const auto entries = presets.getEntries();
    const auto current = presets.getCurrentName();

    juce::PopupMenu menu;
    menu.addSectionHeader ("Factory");

    // Kategorili fabrika presetleri alt menüye girer (ör. PhlySynth'in 67
    // preseti); kategorisi olmayanlar düz listede kalır. Sıra, kayıt
    // sırasıdır: kategoriler ilk görüldükleri yerde açılır.
    juce::StringArray categoryOrder;
    std::map<juce::String, juce::PopupMenu> categoryMenus;

    for (int i = 0; i < (int) entries.size(); ++i)
    {
        const auto& entry = entries[(size_t) i];

        if (! entry.isFactory || entry.category.isEmpty())
            continue;

        if (! categoryOrder.contains (entry.category))
            categoryOrder.add (entry.category);

        categoryMenus[entry.category].addItem (presetBaseId + i, entry.name, true,
                                               entry.name == current);
    }

    bool userHeaderAdded = false;

    for (int i = 0; i < (int) entries.size(); ++i)
    {
        const auto& entry = entries[(size_t) i];

        if (entry.isFactory && entry.category.isNotEmpty())
            continue; // alt menüde

        if (! entry.isFactory && ! userHeaderAdded)
        {
            // Kategoriler kullanıcı presetlerinden ÖNCE gelsin.
            for (const auto& category : categoryOrder)
                menu.addSubMenu (category, categoryMenus[category]);

            menu.addSectionHeader ("User");
            userHeaderAdded = true;
        }

        menu.addItem (presetBaseId + i, entry.name, true, entry.name == current);
    }

    if (! userHeaderAdded)
        for (const auto& category : categoryOrder)
            menu.addSubMenu (category, categoryMenus[category]);

    menu.addSeparator();
    menu.addItem (saveId, presets.isCurrentUserPreset() ? "Save \"" + current + "\"" : juce::String ("Save..."));
    menu.addItem (saveAsId, "Save As...");
    menu.addItem (deleteId, "Delete \"" + current + "\"", presets.isCurrentUserPreset());
    menu.addItem (openFolderId, "Open Presets Folder");

    juce::Component::SafePointer<PhlyPresetBar> safe (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe, entries] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            auto& presets = safe->presets;

                            if (result >= presetBaseId && result - presetBaseId < (int) entries.size())
                                presets.load (entries[(size_t) (result - presetBaseId)]);
                            else if (result == saveId && presets.isCurrentUserPreset())
                                presets.save (presets.getCurrentName());
                            else if (result == saveId || result == saveAsId)
                                safe->askSaveAs();
                            else if (result == deleteId)
                                safe->confirmDelete();
                            else if (result == openFolderId)
                            {
                                const auto folder = presets.getUserDirectory();
                                folder.createDirectory();
                                folder.startAsProcess();
                            }

                            safe->refresh();
                        });
}

void PhlyPresetBar::askSaveAs()
{
    auto* window = new juce::AlertWindow ("Save Preset", "Preset name:", juce::MessageBoxIconType::NoIcon, this);
    window->setLookAndFeel (&getLookAndFeel());
    window->addTextEditor ("name", presets.getCurrentName().isNotEmpty() ? presets.getCurrentName() : juce::String ("My Preset"));
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PhlyPresetBar> safe (this);

    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result)
    {
        if (safe != nullptr && result == 1)
        {
            safe->presets.save (window->getTextEditorContents ("name"));
            safe->refresh();
        }
    }), true);
}

void PhlyPresetBar::confirmDelete()
{
    const auto name = presets.getCurrentName();
    juce::Component::SafePointer<PhlyPresetBar> safe (this);

    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete Preset",
                                        "Delete \"" + name + "\"? This cannot be undone.", "Delete", "Cancel", this,
                                        juce::ModalCallbackFunction::create ([safe, name] (int result)
                                        {
                                            if (safe != nullptr && result == 1)
                                            {
                                                safe->presets.remove (name);
                                                safe->refresh();
                                            }
                                        }));
}
} // namespace phly::ui
