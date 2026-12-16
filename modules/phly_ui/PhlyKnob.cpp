#include "PhlyKnob.h"

#include "PhlyTheme.h"

//==============================================================================
PhlyKnob::PhlyKnob()
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (220);
    setRepaintsOnMouseActivity (true); // hover/drag parlaklığı için
}

//==============================================================================
void PhlyKnob::closeValueEntry()
{
    if (activeValueBox != nullptr)
    {
        // Editör kapanırken LookAndFeel'imiz yok olabilir: önce varsayılana dön,
        // sonra balonu kapat (kendini asenkron siler).
        activeValueBox->setLookAndFeel (nullptr);
        activeValueBox->dismiss();
    }
}

//==============================================================================
void PhlyKnob::setValueDisplay (std::function<juce::String (float)> formatter,
                                juce::String unitText)
{
    displayFormatter = std::move (formatter);
    displayUnit      = std::move (unitText);
    unitProvider     = nullptr;
    repaint();
}

void PhlyKnob::setValueDisplay (std::function<juce::String (float)> formatter,
                                std::function<juce::String (float)> dynamicUnitProvider)
{
    displayFormatter = std::move (formatter);
    unitProvider     = std::move (dynamicUnitProvider);
    displayUnit.clear();
    repaint();
}

juce::String PhlyKnob::getDisplayValueText() const
{
    return displayFormatter != nullptr
        ? displayFormatter (static_cast<float> (getValue()))
        : juce::String::formatted ("%+.2f", getValue());
}

void PhlyKnob::setArcOrigin (double originValue)
{
    hasArcOrigin = true;
    arcOriginValue = originValue;
    repaint();
}

double PhlyKnob::getArcOriginProportion() const
{
    return hasArcOrigin ? juce::jlimit (0.0, 1.0, getNormalisableRange().convertTo0to1 (arcOriginValue)) : 0.0;
}

juce::String PhlyKnob::getDisplayUnitText() const
{
    if (unitProvider != nullptr)
        return unitProvider (static_cast<float> (getValue()));

    return displayUnit;
}

//==============================================================================
void PhlyKnob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onRightClick && onRightClick())
            return; // route menüsü açıldı; değer girişi açılmasın

        showValueEntry();
        return; // sağ tık sürükleme başlatmasın
    }

    // "Armed" bir modülasyon kaynağı varsa tıklama route kurar: değer
    // değişmez, sürükleme başlamaz.
    if (onArmedClick && onArmedClick())
        return;

    dragLastPos    = e.getPosition();
    dragProportion = valueToProportionOfLength (getValue());

    juce::Slider::mouseDown (e); // temel sınıf: çift tık, odak, drag bildirimi
}

void PhlyKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (! isEnabled() || e.mods.isPopupMenu())
        return; // sağ tuş / pasif durum: değer değişmez

    const auto pos = e.getPosition();

    // JUCE "absolute drag" hissi: yatay hareket + dikey hareket (yukarı = artı).
    // Olay bazlı birikim: Shift anında devreye girer/çıkar; değer atlamaz.
    const auto pixelStep = static_cast<double> (pos.x - dragLastPos.x)
                             + static_cast<double> (dragLastPos.y - pos.y);
    dragLastPos = pos;

    if (juce::approximatelyEqual (pixelStep, 0.0))
        return;

    const auto fine = e.mods.isShiftDown() ? fineDragFactor : 1.0;

    dragProportion += pixelStep * fine / static_cast<double> (getMouseDragSensitivity());

    setValue (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, dragProportion)),
              juce::sendNotificationSync);
}

//==============================================================================
void PhlyKnob::showValueEntry()
{
    if (activeValueBox != nullptr)
        return; // balon zaten açık

    auto entry = std::make_unique<ValueEntry> (*this);

    // Metin balonu ayrı bir masaüstü penceresidir; markalı görünüm için
    // balonun kendisine LookAndFeel'imizi veriyoruz (içeriği miras alır).
    activeValueBox = &juce::CallOutBox::launchAsynchronously (std::move (entry),
                                                             getScreenBounds(),
                                                             nullptr);
    activeValueBox->setLookAndFeel (&getLookAndFeel());
}

//==============================================================================
PhlyKnob::ValueEntry::ValueEntry (PhlyKnob& knobToControl)
    : knob (knobToControl)
{
    editor.setJustification (juce::Justification::centred);
    editor.setFont (phly::ui::font (14.0f));
    editor.setText (knob.getTextFromValue (knob.getValue()), false);
    editor.selectAll();

    editor.onReturnKey = [this] { commit(); };
    editor.onEscapeKey = [this] { dismiss(); };

    addAndMakeVisible (editor);
    setSize (150, 42);
}

void PhlyKnob::ValueEntry::paint (juce::Graphics& g)
{
    juce::ignoreUnused (g); // zemin ve oku CallOutBox çizer
}

void PhlyKnob::ValueEntry::resized()
{
    editor.setBounds (getLocalBounds().reduced (10, 8));
}

void PhlyKnob::ValueEntry::parentHierarchyChanged()
{
    tryGrabKeyboardFocus();
}

void PhlyKnob::ValueEntry::visibilityChanged()
{
    tryGrabKeyboardFocus();
}

void PhlyKnob::ValueEntry::tryGrabKeyboardFocus()
{
    if (! isShowing())
        return;

    // Hiyerarşi kurulurken odak istemek güvenilir değil; bir sonraki mesaj
    // döngüsünde tekrar dene (SafePointer yaşam süresini korur).
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<ValueEntry> (this)]
    {
        if (safe != nullptr && safe->isShowing())
            safe->editor.grabKeyboardFocus();
    });
}

void PhlyKnob::ValueEntry::commit()
{
    const auto text = editor.getText().trim();

    // Anlamsız girişte değeri değiştirme (ör. yanlışlıkla "abc").
    const auto hasDigit = text.retainCharacters ("0123456789").isNotEmpty();
    const auto hasInf   = text.containsIgnoreCase ("inf")
                            || text.containsChar (static_cast<juce::juce_wchar> (0x221E));

    if (! hasDigit && ! hasInf)
    {
        dismiss();
        return;
    }

    // Metni, parametrenin dönüşümleriyle dB değerine çevir ("-inf dB", "+3" ...).
    knob.setValue (knob.getValueFromText (text), juce::sendNotificationSync);
    dismiss();
}

void PhlyKnob::ValueEntry::dismiss()
{
    if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();
}
