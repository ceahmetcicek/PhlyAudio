#include "PhlyEditorBase.h"

#include "PhlyPresetBar.h"
#include "PhlyTheme.h"

namespace phly::ui
{
namespace
{
    // Arayüz ölçeği TÜM PhlyAudio plugin'leri için ortaktır: kullanıcı bir
    // kez %150 der, bütün pencereler öyle açılır. Preset klasörüyle aynı
    // kökte yaşar (%APPDATA%\PhlyAudio\ui.settings).
    constexpr const char* uiScaleKey = "uiScale";

    juce::PropertiesFile::Options uiSettingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "ui";
        options.filenameSuffix  = "settings";
        options.folderName      = "PhlyAudio";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }

    juce::PropertiesFile uiSettings()
    {
        const auto options = uiSettingsOptions();
        return juce::PropertiesFile (options.getDefaultFile(), options);
    }
}

//==============================================================================
PhlyEditorBase::PhlyEditorBase (juce::AudioProcessor& processor,
                                int referenceWidth, int referenceHeight,
                                juce::String versionText)
    : AudioProcessorEditor (&processor),
      refW (referenceWidth),
      refH (referenceHeight),
      version (std::move (versionText))
{
    setLookAndFeel (&lookAndFeel);
    tooltipWindow.setLookAndFeel (&lookAndFeel);

    // İçerik katmanı referans ölçüde sabittir; pencere boyutu değişince
    // yalnızca ölçek dönüşümü güncellenir (bkz. resized()).
    content.setSize (refW, refH);
    addAndMakeVisible (content);

    // Film greni dokusu: 96x96 küçük bir görüntü, zemine döşenir.
    grainTexture = juce::Image (juce::Image::ARGB, 96, 96, true);
    juce::Random rng (20261018);

    for (int y = 0; y < grainTexture.getHeight(); ++y)
        for (int x = 0; x < grainTexture.getWidth(); ++x)
            grainTexture.setPixelAt (x, y,
                juce::Colours::white.withAlpha (static_cast<float> (rng.nextInt (12)) / 255.0f));

    // Ölçeklenebilir pencere: limitten sonra en-boy oranı kilidi.
    setResizeLimits (juce::roundToInt (static_cast<float> (refW) * minUiScale),
                     juce::roundToInt (static_cast<float> (refH) * minUiScale),
                     juce::roundToInt (static_cast<float> (refW) * maxUiScale),
                     juce::roundToInt (static_cast<float> (refH) * maxUiScale));

    if (auto* boundsConstrainer = getConstrainer())
        boundsConstrainer->setFixedAspectRatio (static_cast<double> (refW) / static_cast<double> (refH));

    setResizable (true, true);

    // Kaydedilmiş ölçekle açılır: pencereyi her seferinde yeniden büyütmek
    // gerekmez (eski davranış 1.0'da sabitti).
    // Kaydedilmiş ölçekle açılır: pencereyi her açılışta yeniden büyütmek
    // gerekmez.
    //
    // ÖNEMLİ: kayıt YALNIZCA menüden yapılan seçimle güncellenir. Pencere
    // boyutunu host da değiştirebilir (proje penceresi, uyumluluk testleri,
    // ekran sığdırma); bunları kaydetseydik tek bir küçük açılış bütün
    // plugin'lerin ölçeğini kalıcı olarak düşürürdü.
    const auto storedScale = loadStoredUiScale();
    setSize (juce::roundToInt (static_cast<float> (refW) * storedScale),
             juce::roundToInt (static_cast<float> (refH) * storedScale));
}

//==============================================================================
float PhlyEditorBase::loadStoredUiScale() const
{
    auto settings = uiSettings();
    return juce::jlimit (minUiScale, maxUiScale,
                         static_cast<float> (settings.getDoubleValue (uiScaleKeyName(), 1.0)));
}

float PhlyEditorBase::getUiScale() const noexcept
{
    return juce::jlimit (minUiScale, maxUiScale,
                         juce::jmin (static_cast<float> (getWidth())  / static_cast<float> (refW),
                                     static_cast<float> (getHeight()) / static_cast<float> (refH)));
}

void PhlyEditorBase::setUiScale (float scale)
{
    const auto clamped = juce::jlimit (minUiScale, maxUiScale, scale);

    auto settings = uiSettings();
    settings.setValue (uiScaleKeyName(), (double) clamped);
    settings.saveIfNeeded();

    setSize (juce::roundToInt (static_cast<float> (refW) * clamped),
             juce::roundToInt (static_cast<float> (refH) * clamped));
}

void PhlyEditorBase::showUiScaleMenu (juce::Component* target)
{
    static constexpr int choices[] { 80, 100, 125, 150, 175, 200 };
    const auto current = getUiScale();

    juce::PopupMenu menu;
    menu.addSectionHeader ("Interface size");

    for (int i = 0; i < (int) std::size (choices); ++i)
        menu.addItem (i + 1, juce::String (choices[i]) + " %", true,
                      std::abs (current - (float) choices[i] * 0.01f) < 0.02f);

    menu.showMenuAsync (juce::PopupMenu::Options()
                            .withTargetComponent (target != nullptr ? target : this),
                        [this] (int result)
                        {
                            if (result > 0)
                                setUiScale ((float) choices[result - 1] * 0.01f);
                        });
}

void PhlyEditorBase::mouseDown (const juce::MouseEvent& e)
{
    // Zemine sağ tık: ölçek menüsü. (Knob'lar ve kartlar kendi sağ tık
    // menülerini zaten yakalar; buraya yalnızca boş alan tıklaması düşer.)
    if (e.mods.isPopupMenu())
        showUiScaleMenu();
}

void PhlyEditorBase::setPresetManager (phly::core::PresetManager& manager)
{
    presetBar = std::make_unique<PhlyPresetBar> (manager);
    content.addAndMakeVisible (*presetBar);
    layoutBrandRow();
}

void PhlyEditorBase::setRandomBar (std::unique_ptr<juce::Component> bar, int barWidth)
{
    randomBar = std::move (bar);
    randomBarWidth = barWidth;

    if (randomBar != nullptr)
        content.addAndMakeVisible (*randomBar);

    layoutBrandRow();
}

void PhlyEditorBase::layoutBrandRow()
{
    // Marka yazısı solda (~130 px), sürüm sağda (~70 px). Fikir üreteci
    // çubuğu varsa sürümün hemen solunda durur; preset çubuğu kalan alana
    // sığdırılır (dar pencerelerde daralır, geniş pencerelerde ortalanır).
    const int rightEdge = refW - 80 - (randomBar != nullptr ? randomBarWidth + 10 : 0);

    if (randomBar != nullptr)
        randomBar->setBounds (refW - 80 - randomBarWidth, 7, randomBarWidth, 24);

    if (presetBar == nullptr)
        return;

    const int available = juce::jmax (120, rightEdge - 150);
    const int width = juce::jmin (300, available);
    const int x = juce::jlimit (150, juce::jmax (150, rightEdge - width), (refW - width) / 2);

    presetBar->setBounds (x, 7, width, 24);
}

PhlyEditorBase::~PhlyEditorBase()
{
    stopTimer();
    presetBar.reset(); // LookAndFeel bağı koparılmadan önce

    // LookAndFeel, bizden uzun yaşamamalı: kapanırken bağı koparıyoruz.
    tooltipWindow.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

//==============================================================================
void PhlyEditorBase::paint (juce::Graphics& g)
{
    // Ölçek oranı tam oturmazsa kalan kenar boşlukları: Carbon tabanı.
    g.fillAll (colBackgroundBottom);
}

void PhlyEditorBase::resized()
{
    // Pencere boyutundan ölçek üret; içeriği ortala (en-boy kilitli olduğu
    // için artan alan çok küçüktür, yine de her koşulda güvenli).
    const auto scale = juce::jlimit (minUiScale, maxUiScale,
                                     juce::jmin (static_cast<float> (getWidth())  / static_cast<float> (refW),
                                                 static_cast<float> (getHeight()) / static_cast<float> (refH)));

    content.setTransform (juce::AffineTransform::scale (scale));
    content.setTopLeftPosition ((getWidth()  - juce::roundToInt (static_cast<float> (refW) * scale)) / 2,
                                (getHeight() - juce::roundToInt (static_cast<float> (refH) * scale)) / 2);
}

//==============================================================================
void PhlyEditorBase::paintFullContent (juce::Graphics& g)
{
    const auto bounds = content.getLocalBounds().toFloat(); // referans ölçü

    // Zemin: yumuşak dikey gradyan + film greni
    g.setGradientFill (juce::ColourGradient (colBackgroundTop, 0.0f, 0.0f,
                                             colBackgroundBottom, 0.0f, bounds.getBottom(), false));
    g.fillAll();

    g.setTiledImageFill (grainTexture, 0, 0, 0.5f);
    g.fillAll();

    // Alt sınıfın içeriği (knob, göstergeler, etiketler...)
    paintContent (g);

    // İnce çerçeve
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawRect (bounds, 1.0f);

    // Üst satır: marka (sol) + sürüm (sağ)
    g.setColour (colTextMuted);
    g.setFont (font (11.0f));
    g.drawText ("P H L Y A U D I O", 20, 14, 240, 16, juce::Justification::centredLeft);
    g.drawText ("v" + version, refW - 220, 14, 200, 16, juce::Justification::centredRight);
}
} // namespace phly::ui
