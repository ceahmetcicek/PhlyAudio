/*
    Geliştirici aracı (isteğe bağlı; varsayılan derlemede yer almaz):
    PhlyNest editörünü ekrana açmadan PNG'ye çizer. Arayüz değişikliklerini
    (okunurluk, yerleşim) fare betiği olmadan, birebir aynı karelerle
    doğrulamak için kullanılır.

    Derleme:  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON
              cmake --build build --config Release --target PhlyNestSnapshot
    Kullanım: PhlyNestSnapshot.exe <cikti-klasoru>

    Son senaryo bir etkileşim testidir: editör bileşenlerine doğrudan fare
    olayları gönderilir (ekrana pencere açılmaz, gerçek imleç kullanılmaz)
    ve sonuçlar işlemci durumundan doğrulanır. Çıkış kodu 0 = hepsi geçti.
*/

#include <cstdio>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Eq8Panel.h"
#include "MotionInspector.h"
#include "MotionStrip.h"
#include "PhlyPresetBar.h"
#include "PhlyEditorBase.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
bool saveComponentSnapshot (juce::Component& component, const juce::File& file)
{
    const auto image = component.createComponentSnapshot (component.getLocalBounds(), true, 1.0f);

    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat png;

    const bool ok = stream.openedOk() && png.writeImageToStream (image, stream);
    std::printf ("%s %s (%dx%d)\n", ok ? "[OK  ]" : "[HATA]",
                 file.getFileName().toRawUTF8(), image.getWidth(), image.getHeight());
    return ok;
}

bool saveSnapshot (juce::AudioProcessorEditor& editor, float scale, const juce::File& file)
{
    editor.setSize (juce::roundToInt ((float) editor.getWidth() * scale),
                    juce::roundToInt ((float) editor.getHeight() * scale));

    return saveComponentSnapshot (editor, file);
}

bool render (PhlyNestProcessor& processor, float scale, const juce::File& file)
{
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    return saveSnapshot (*editor, scale, file);
}

//==============================================================================
// Etkileşim yardımcıları
//==============================================================================
template <typename ComponentType>
ComponentType* findChild (juce::Component& root, std::function<bool (ComponentType&)> predicate = {})
{
    for (auto* child : root.getChildren())
    {
        if (auto* match = dynamic_cast<ComponentType*> (child))
            if (! predicate || predicate (*match))
                return match;

        if (auto* nested = findChild<ComponentType> (*child, predicate))
            return nested;
    }

    return nullptr;
}

/** CallOutBox masaüstü bileşeni olduğu için editör ağacında değil,
    masaüstü tepelerinde aranır. */
template <typename ComponentType>
ComponentType* findOnDesktop (std::function<bool (ComponentType&)> predicate = {})
{
    auto& desktop = juce::Desktop::getInstance();

    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* top = desktop.getComponent (i))
            if (auto* match = findChild<ComponentType> (*top, predicate))
                return match;

    return nullptr;
}

juce::TextButton* findButton (juce::Component& root, const juce::String& text, int skip = 0)
{
    juce::TextButton* found = nullptr;

    findChild<juce::TextButton> (root, [&] (juce::TextButton& button)
    {
        if (button.getButtonText() != text)
            return false;

        found = &button;
        return skip-- <= 0;
    });

    return found;
}

juce::MouseEvent mouseAt (juce::Component& target, juce::Point<float> position,
                          juce::Point<float> downPosition, bool dragged)
{
    const auto now = juce::Time::getCurrentTime();

    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), position, {},
                             0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &target, &target, now,
                             downPosition, now, 1, dragged);
}

void click (juce::Component& target, juce::Point<float> position)
{
    target.mouseDown (mouseAt (target, position, position, false));
    target.mouseUp (mouseAt (target, position, position, false));
}

/** Ertelenmiş işler (callAsync, triggerClick) için olay döngüsünü çalıştır. */
void pump()
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (80);
}

bool expect (bool ok, const juce::String& what)
{
    std::printf ("  [%s] %s\n", ok ? "OK  " : "HATA", what.toRawUTF8());
    return ok;
}

/** Bant şeridi + palet + bant düğmeleri üzerinden gerçek etkileşim akışı. */
bool interactionTest (const juce::File& outDir)
{
    std::printf ("\nEtkilesim testi (dogrudan fare olaylari):\n");

    PhlyNestProcessor processor; // yeni örnek: 200 Hz / 2 kHz
    processor.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    auto* strip = findChild<BandStrip> (*editor);
    auto* filterChip = findChild<ModulePaletteChip> (*editor, [] (ModulePaletteChip& chip)
                                                     { return chip.getTypeId() == "filter"; });

    if (strip == nullptr || filterChip == nullptr)
        return expect (false, "bilesenler bulunamadi (BandStrip / palet cipi)");

    bool ok = true;
    const float rowY = 60.0f; // bant bölgelerinin içinden bir yükseklik

    // 1) Banda tıkla: 3. bant (2 kHz üstü) seçilir.
    click (*strip, { strip->xForHz (6000.0f), rowY });
    ok &= expect (processor.getSelectedBand() == 2, "banda tiklama: 3. bant secildi");

    // 2) Palet çipi: FILTER seçili banda (3) eklenir. Not: çipin mouseUp'ı
    //    Component::contains() ister; masaüstünde olmayan bir ağaçta bu her
    //    zaman false döner. Bu yüzden tıklama sonucu (onClick) doğrudan
    //    tetiklenir — fare yolu 7c'de gerçek fareyle doğrulandı.
    filterChip->onClick();
    pump();
    ok &= expect (processor.getNumSlots (2) == 1 && processor.getSlotTypeId (2, 0) == "filter",
                  "palet cipi: FILTER secili banda eklendi");
    ok &= expect (processor.getNumSlots (0) == 0 && processor.getNumSlots (1) == 0,
                  "palet cipi: diger bantlar bos kaldi");

    // 2b) FILTER modu seçicisi: tıklama yazıyı değiştirir, düğme "açık" yanmaz.
    if (auto* mode = findButton (*editor, "Low-pass"))
    {
        mode->triggerClick();
        pump();

        ok &= expect (mode->getButtonText() == "High-pass" && ! mode->getToggleState()
                          && processor.getSlotParamValue (2, 0, 2) > 0.5f,
                      "secici: Low-pass -> High-pass (yanmadan, deger yazildi)");

        mode->triggerClick();
        pump();

        ok &= expect (mode->getButtonText() == "Low-pass" && ! mode->getToggleState()
                          && processor.getSlotParamValue (2, 0, 2) < 0.5f,
                      "secici: High-pass -> Low-pass");
    }
    else
    {
        ok &= expect (false, "secici: Low-pass dugmesi bulunamadi");
    }

    // 3) Crossover sürükle: 200 Hz çizgisini 100 px sağa.
    const auto startX = strip->xForHz (200.0f);
    const juce::Point<float> down (startX, rowY);
    const juce::Point<float> moved (startX + 100.0f, rowY);

    strip->mouseMove (mouseAt (*strip, down, down, false));
    strip->mouseDown (mouseAt (*strip, down, down, false));
    strip->mouseDrag (mouseAt (*strip, moved, down, true));

    const auto expectedHz = strip->hzForX (startX + 100.0f);
    ok &= expect (std::abs (processor.getBandHighHz (0) - expectedHz) < expectedHz * 0.02f,
                  "crossover surukleme: 1. crossover yeni konumda");
    ok &= expect (processor.getSelectedBand() == 2, "crossover surukleme: secim degismedi");

    ok &= saveSnapshot (*editor, 1.0f, outDir.getChildFile ("nest_etkilesim_surukle.png"));
    strip->mouseUp (mouseAt (*strip, moved, down, true));

    // 4) S düğmesi (1. bant): solo.
    if (auto* solo = findButton (*strip, "S"))
    {
        solo->triggerClick();
        pump();
    }

    ok &= expect (processor.isBandSoloed (0) && ! processor.isBandSoloed (1), "S dugmesi: 1. bant solo");

    // 5) + ADD BAND: seçili bant (3) ikiye bölünür.
    if (auto* add = findButton (*editor, "+ ADD BAND"))
    {
        add->triggerClick();
        pump();
        pump();
    }

    ok &= expect (processor.getNumBands() == 4 && processor.getSelectedBand() == 3,
                  "ADD BAND: 4 bant, yeni bant secili");
    ok &= expect (processor.getNumSlots (2) == 1, "ADD BAND: FILTER alt yarida kaldi");

    // 6) × düğmesi (son bant): kaldırılır.
    const auto removeText = juce::String::charToString (static_cast<juce::juce_wchar> (0x00d7));

    if (auto* remove = findButton (*strip, removeText, 3))
    {
        remove->triggerClick();
        pump();
        pump();
    }

    ok &= expect (processor.getNumBands() == 3, "x dugmesi: son bant kaldirildi");

    // 7) UNDO düğmesi: silinen bant geri gelir; REDO tekrar siler.
    if (auto* undo = findButton (*editor, "UNDO"))
    {
        undo->triggerClick();
        pump();
    }

    ok &= expect (processor.getNumBands() == 4, "UNDO dugmesi: silinen bant geri geldi");

    if (auto* redo = findButton (*editor, "REDO"))
    {
        redo->triggerClick();
        pump();
    }

    ok &= expect (processor.getNumBands() == 3, "REDO dugmesi: bant yeniden silindi");

    // 8) BAND OUT kutusu: 30 px yukarı sürükle = +3 dB (seçili bant);
    //     çift tık = 0 dB.
    if (auto* gainBox = findChild<GainValueBox> (*editor))
    {
        const auto band = processor.getSelectedBand();
        const juce::Point<float> start (20.0f, 12.0f), end (20.0f, -18.0f);

        gainBox->mouseDown (mouseAt (*gainBox, start, start, false));
        gainBox->mouseDrag (mouseAt (*gainBox, end, start, true));
        gainBox->mouseUp (mouseAt (*gainBox, end, start, true));

        ok &= expect (std::abs (processor.getBandGainDb (band) - 3.0f) < 0.01f,
                      "BAND OUT: 30 px yukari = +3 dB");

        gainBox->mouseDoubleClick (mouseAt (*gainBox, start, start, false));
        ok &= expect (std::abs (processor.getBandGainDb (band)) < 0.01f, "BAND OUT: cift tik = 0 dB");
    }
    else
    {
        ok &= expect (false, "BAND OUT kutusu bulunamadi");
    }

    // 9) EQ8 kartı: noktayı sürükle -> bant açılır, frekans + kazanç değişir;
    //    tek UNDO hepsini geri alır (düzenleme jesti).
    {
        const int band = processor.getSelectedBand();
        processor.addModule (band, "eq8");
        pump(); // editör zamanlayıcısı yapı değişimini görüp kartları kursun

        auto* display = findChild<phly::ui::Eq8Display> (*editor);

        if (display == nullptr)
        {
            ok &= expect (false, "EQ8 karti: egri ekrani bulunamadi");
        }
        else
        {
            const int slot = processor.getNumSlots (band) - 1;
            const auto start = display->nodePosition (2); // bant 3 (200 Hz çan)
            const auto end = start + juce::Point<float> (60.0f, -30.0f);

            display->mouseDown (mouseAt (*display, start, start, false));
            display->mouseDrag (mouseAt (*display, end, start, true));
            display->mouseUp (mouseAt (*display, end, start, true));

            const auto onValue = processor.getSlotParamValue (band, slot, 10);
            const auto freq = processor.getSlotParamValue (band, slot, 12);
            const auto gain = processor.getSlotParamValue (band, slot, 13);

            ok &= expect (onValue > 0.5f && freq > 250.0f && gain > 2.0f,
                          "EQ8 karti: nokta surukleme bandi acti, frekans + kazanc degisti");

            processor.undo();
            ok &= expect (processor.getSlotParamValue (band, slot, 10) < 0.5f
                              && std::abs (processor.getSlotParamValue (band, slot, 12) - 200.0f) < 0.5f
                              && std::abs (processor.getSlotParamValue (band, slot, 13)) < 0.01f,
                          "EQ8 karti: tek UNDO suruklemeyi tamamen geri aldi");
        }
    }

    // 10) Preset çubuğu: ▶ = sonraki preset (adı yoksa ilk fabrika preseti);
    //     UNDO preset yüklemesini tek adımda geri alır.
    if (auto* bar = findChild<phly::ui::PhlyPresetBar> (*editor))
    {
        const int bandsBefore = processor.getNumBands();
        const auto nextText = juce::String::charToString (static_cast<juce::juce_wchar> (0x25B6));

        if (auto* next = findButton (*bar, nextText))
        {
            next->triggerClick();
            pump();
            pump();
        }

        ok &= expect (processor.getPresetManager().getCurrentName() == "Init (3 Bands)"
                          && processor.getNumBands() == 3 && processor.getNumSlots (0) == 0,
                      "preset cubugu: sonraki = Init (3 Bands) yuklendi");

        processor.undo();
        ok &= expect (processor.getNumBands() == bandsBefore, "preset cubugu: UNDO preset yuklemesini geri aldi");
    }
    else
    {
        ok &= expect (false, "preset cubugu bulunamadi");
    }

    // 11) PhlyMotion: çipi knob'a sürükle -> route; halka çizilir; sağ tık
    //     menüsü yerine API ile derinlik; CLEAR hepsini siler.
    {
        // Seçili bantta knob'lu bir modül olsun (önceki adımlar bandı
        // değiştirmiş olabilir).
        processor.addModule (processor.getSelectedBand(), "gain");
        pump();

        auto* motion = findChild<MotionStrip> (*editor);
        auto* chip = findChild<ModSourceChip> (*editor, [] (ModSourceChip& c)
                                               { return c.getSourceId() == 1; }); // LFO 1
        auto* card = findChild<ModuleCard> (*editor);

        if (motion == nullptr || chip == nullptr || card == nullptr)
        {
            ok &= expect (false, juce::String ("MOTION: bulunamadi -")
                                     + (motion == nullptr ? " serit" : "")
                                     + (chip == nullptr ? " cip" : "")
                                     + (card == nullptr ? " kart" : ""));
        }
        else
        {
            const int slotUid = card->getSlotUid();

            // Sürükle-bırak: çipten kartın ilk knob'una.
            auto* knob = findChild<PhlyKnob> (*card);

            if (knob == nullptr)
            {
                ok &= expect (false, "MOTION: kartta knob bulunamadi");
            }
            else
            {
                const auto drop = knob->getBounds().getCentre().toFloat();
                juce::DragAndDropTarget::SourceDetails details ("mod:1", chip, drop.roundToInt());

                card->itemDragEnter (details);
                card->itemDropped (details);
                pump();

                const auto route = processor.findModulationRoute (slotUid, 0, false);
                ok &= expect (route.sourceId == 1 && route.targetUid == slotUid && route.depth > 0.0f,
                              "MOTION: cip knob'a birakilinca route kuruldu");
                ok &= expect (processor.getMotionState().numRoutes == 1, "MOTION: tek route");
            }

            // "Armed" akışı: çipe tıkla, sonra knob'a tıkla.
            chip->onClick();
            ok &= expect (motion->getArmedSource() == 1, "MOTION: cip tiklamasi kaynagi secti");

            // Görsel: route'lu knob'ta modülasyon halkası (LFO ilerlesin).
            {
                juce::AudioBuffer<float> audio (2, 512);
                juce::MidiBuffer midi;

                for (int b2 = 0; b2 < 20; ++b2)
                {
                    audio.clear();
                    processor.processBlock (audio, midi);
                }

                pump();

                ok &= saveSnapshot (*editor, 1.0f, outDir.getChildFile ("nest_motion_route.png"));
            }

            // CLEAR: tüm route'ları sil.
            processor.clearModulationRoutes();
            motion->refresh();
            ok &= expect (processor.getMotionState().numRoutes == 0, "MOTION: CLEAR route'lari sildi");
        }
    }

    // 12) PhlyMotion A5: kaynak inspector'ı (LFO ayarları + ENV bant girişi).
    {
        auto* lfoChip = findChild<ModSourceChip> (*editor, [] (ModSourceChip& c)
                                                   { return c.getSourceId() == 1; });
        auto* envChip = findChild<ModSourceChip> (*editor, [] (ModSourceChip& c)
                                                   { return c.getSourceId() == phly::core::envelopeSourceId; });

        if (lfoChip == nullptr || envChip == nullptr)
        {
            ok &= expect (false, "MOTION inspector: kaynak cipleri bulunamadi");
        }
        else
        {
            // Çip zaten armed ise tıklama inspector'ı açar; değilse ikinci
            // tıklama açar (A4 armed akışını korur).
            lfoChip->onClick();
            pump();

            if (findOnDesktop<MotionInspector>() == nullptr)
            {
                lfoChip->onClick();
                pump();
            }

            pump();

            auto* inspector = findOnDesktop<MotionInspector>();
            ok &= expect (inspector != nullptr, "MOTION inspector: LFO ayarlari acildi");

            if (inspector != nullptr)
            {
                ok &= saveComponentSnapshot (*inspector,
                                             outDir.getChildFile ("nest_motion_inspector.png"));

                juce::ComboBox* shapeBox = nullptr;
                findChild<juce::ComboBox> (*inspector, [&shapeBox] (juce::ComboBox& box)
                {
                    if (box.getNumItems() != 6)
                        return false;

                    shapeBox = &box;
                    return true;
                });

                if (shapeBox == nullptr)
                {
                    ok &= expect (false, "MOTION inspector: shape secici bulunamadi");
                }
                else
                {
                    shapeBox->setSelectedId (2, juce::sendNotification);
                    pump();

                    ok &= expect (processor.getMotionState().lfos[0].shape
                                      == phly::core::LfoShape::triangle,
                                  "MOTION inspector: shape triangle oldu");

                    processor.undo();
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (220);
                    ok &= expect (processor.getMotionState().lfos[0].shape
                                      == phly::core::LfoShape::sine,
                                  "MOTION inspector: shape UNDO ile geri geldi");
                }

                if (auto* box = inspector->findParentComponentOfClass<juce::CallOutBox>())
                    box->dismiss();

                pump();
            }

            // ENV inspector: bant seçimi (global + 3 bant).
            envChip->onClick();
            pump();

            if (findOnDesktop<MotionInspector>() == nullptr)
            {
                envChip->onClick();
                pump();
            }

            pump();

            auto* envInspector = findOnDesktop<MotionInspector>();

            if (envInspector == nullptr)
            {
                ok &= expect (false, "MOTION inspector: ENV ayarlari acilmadi");
            }
            else
            {
                juce::ComboBox* bandBox = nullptr;
                findChild<juce::ComboBox> (*envInspector, [&bandBox] (juce::ComboBox& box)
                {
                    if (box.getNumItems() < 2)
                        return false;

                    bandBox = &box;
                    return true;
                });

                if (bandBox == nullptr)
                {
                    ok &= expect (false, "MOTION inspector: bant secici bulunamadi");
                }
                else
                {
                    bandBox->setSelectedId (2, juce::sendNotification);
                    pump();
                    ok &= expect (processor.getMotionState().envelope.bandUid
                                      == processor.getBandUid (0),
                                  "MOTION inspector: envelope bant girisi secildi");
                }

                if (auto* box = envInspector->findParentComponentOfClass<juce::CallOutBox>())
                    box->dismiss();

                pump();
            }
        }
    }

    ok &= saveSnapshot (*editor, 1.0f, outDir.getChildFile ("nest_etkilesim_son.png"));

    editor.reset();
    processor.releaseResources();
    return ok;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    const auto outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                 : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    PhlyNestProcessor processor;
    processor.prepareToPlay (48000.0, 512);

    bool ok = true;

    // 1) Yeni örnek: üç boş bant (200 Hz / 2 kHz).
    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_bos.png"));

    // 1b) Spektrum: müzik benzeri sinyal (bas + orta + tiz tonlar + hafif
    //     gürültü) işlemciden geçer; editör zamanlayıcısı birkaç tik çalışır.
    {
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        juce::Random random (7);
        double phase[5] {};
        const double freqs[5] { 55.0, 140.0, 700.0, 2600.0, 9000.0 };
        const float amps[5]   { 0.30f, 0.22f, 0.10f, 0.05f, 0.025f };

        // Çıkış girişten ayrışsın: tiz bant susturulur, orta bant −9 dB.
        processor.setBandMute (2, true);
        processor.setBandGainDb (1, -9.0f);

        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

        for (int b = 0; b < 30; ++b)
        {
            for (int i = 0; i < audio.getNumSamples(); ++i)
            {
                float value = (random.nextFloat() - 0.5f) * 0.01f;

                for (int k = 0; k < 5; ++k)
                {
                    value += amps[k] * (float) std::sin (phase[k]);
                    phase[k] += juce::MathConstants<double>::twoPi * freqs[k] / 48000.0;
                }

                audio.setSample (0, i, value);
                audio.setSample (1, i, value);
            }

            processor.processBlock (audio, midi);
        }

        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
        ok &= saveSnapshot (*editor, 1.0f, outDir.getChildFile ("nest_spektrum.png"));

        processor.setBandMute (2, false);
        processor.setBandGainDb (1, 0.0f);
    }

    // 2) Bantlara modüller: orta bantta her kart türü (tek knob, iki knob,
    //    toggle, seçici, bypass); alçak bantta GAIN; tiz bant susturulmuş.
    processor.addModule (0, "gain");
    processor.addModule (1, "gain");
    processor.addModule (1, "width");
    processor.addModule (1, "filter");
    processor.setSlotBypassed (1, 1, true);
    processor.setBandMute (2, true);
    processor.setSelectedBand (1);

    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_zincir.png"));

    // 3) Aynı rack, en küçük pencere ölçeğinde (okunurluk alt sınırı).
    ok &= render (processor, phly::ui::PhlyEditorBase::minUiScale,
                  outDir.getChildFile ("nest_zincir_min.png"));

    // 4) Beş bant (seçili bant bölünür; sınır = 5).
    processor.setBandMute (2, false);
    processor.addBand();
    processor.addBand();
    processor.setBandSolo (0, true);

    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_5bant.png"));

    std::printf ("bant sayisi: %d, yeni bant eklenebilir mi: %s\n",
                 processor.getNumBands(), processor.canAddBand() ? "evet" : "hayir");

    // 5) Uzun zincir: 12 modül -> yatay kaydırma çubuğu; FILTER seçicisi
    //    High-pass'te (yanmaz, yalnızca yazı değişir).
    processor.setSelectedBand (2);

    for (int i = 0; i < 4; ++i)
    {
        processor.addModule (2, "gain");
        processor.addModule (2, "filter");
        processor.addModule (2, "width");
    }

    processor.setSlotParamValue (2, 2, 2, 1.0f); // ilk FILTER (3. kart): High-pass
    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_uzun_zincir.png"));

    // 5b) COMP kartı (3 sütun + GR göstergesi): 2. bantta COMP + FILTER;
    //     2. bandın çıkışı −3.5 dB, 3. bandın +2 dB (BAND OUT + şerit).
    processor.setSelectedBand (1);
    processor.setBandGainDb (1, -3.5f);
    processor.setBandGainDb (2, 2.0f);
    processor.addModule (1, "comp");
    processor.addModule (1, "filter");
    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_comp.png"));

    // 5c) EQ3 kartı (3 sütun: üst kazançlar, alt frekanslar) — 4. bantta.
    processor.setSelectedBand (3);
    processor.addModule (3, "eq3");
    processor.setSlotParamValue (3, 0, 0, 4.5f);    // LOW +4.5 dB
    processor.setSlotParamValue (3, 0, 1, -3.0f);   // MID -3 dB
    processor.setSlotParamValue (3, 0, 4, 2500.0f); // MID FREQ 2.5 kHz
    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_eq3.png"));

    // 5d) EQ8 kartı (özel panel): 5. bantta; birkaç bant açık.
    processor.setSelectedBand (4);
    processor.addModule (4, "eq8");

    {
        const int s = processor.getNumSlots (4) - 1;
        processor.setSlotParamValue (4, s, 0, 1.0f);     // bant 1 (low cut) açık
        processor.setSlotParamValue (4, s, 2, 3500.0f);  // ... 3.5 kHz
        processor.setSlotParamValue (4, s, 25, 1.0f);    // bant 6 açık
        processor.setSlotParamValue (4, s, 28, 3.0f);    // ... +3 dB
        processor.setSlotParamValue (4, s, 30, 1.0f);    // bant 7 (high shelf) açık
        processor.setSlotParamValue (4, s, 33, -4.0f);   // ... -4 dB
    }

    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_eq8.png"));

    // 5e) DRIVE kartı (2 sütun: 2x2 knob + karakter seçicisi) — 1. bantta.
    processor.setSelectedBand (0);
    processor.addModule (0, "drive");

    {
        const int s = processor.getNumSlots (0) - 1;
        processor.setSlotParamValue (0, s, 0, 9.0f);   // drive +9 dB
        processor.setSlotParamValue (0, s, 1, 1.0f);   // karakter: Tape
        processor.setSlotParamValue (0, s, 3, 70.0f);  // mix %70
    }

    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_drive.png"));

    // 5f) DELAY kartı (3 sütun) — 2. bantta ping-pong açık.
    processor.setSelectedBand (1);
    processor.addModule (1, "delay");

    {
        const int s = processor.getNumSlots (1) - 1;
        processor.setSlotParamValue (1, s, 0, 250.0f);   // time
        processor.setSlotParamValue (1, s, 1, 45.0f);    // feedback
        processor.setSlotParamValue (1, s, 4, 6000.0f);  // high cut
        processor.setSlotParamValue (1, s, 5, 1.0f);     // ping pong
    }

    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_delay.png"));

    // 5g) LIMIT kartı (2 sütun + GR göstergesi) — 4. bant temizlenip eklenir
    //     (dolu bir bantta kart kaydırma dışında kalırdı).
    processor.setSelectedBand (3);

    while (processor.getNumSlots (3) > 0)
        processor.removeSlot (3, 0);

    processor.addModule (3, "limiter");

    {
        processor.setSlotParamValue (3, 0, 0, 8.0f);   // input +8 dB
        processor.setSlotParamValue (3, 0, 1, -0.5f);  // ceiling
        processor.setSlotParamValue (3, 0, 3, 1.0f);   // Warm
    }

    ok &= render (processor, 1.0f, outDir.getChildFile ("nest_limit.png"));

    processor.releaseResources();

    // 5g) VERB kartı (4 sütun: 4 + 3 knob) — ayrı, kısa zincirde; kartın
    //     tamamı görünür (uzun zincirde yatay kaydırma gerekirdi).
    {
        PhlyNestProcessor verbOnly;
        verbOnly.addModule (0, "reverb");

        verbOnly.setSlotParamValue (0, 0, 0, 75.0f);   // size
        verbOnly.setSlotParamValue (0, 0, 1, 3.5f);    // decay
        verbOnly.setSlotParamValue (0, 0, 2, 30.0f);   // pre-delay
        verbOnly.setSlotParamValue (0, 0, 3, 55.0f);   // damping
        verbOnly.setSlotParamValue (0, 0, 4, 120.0f);  // low cut
        verbOnly.setSlotParamValue (0, 0, 5, 80.0f);   // width
        verbOnly.setSlotParamValue (0, 0, 6, 35.0f);   // mix

        ok &= render (verbOnly, 1.0f, outDir.getChildFile ("nest_verb.png"));
    }

    // 6) Etkileşim testi.
    ok &= interactionTest (outDir);

    std::printf (ok ? "\nSONUC: GECTI\n" : "\nSONUC: BASARISIZ\n");
    return ok ? 0 : 1;
}
