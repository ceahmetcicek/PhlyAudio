#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/**
    PhlyKnob — PhlyAudio'nun imza kontrolü (bkz. MARKA-KITABI).

    Çizimi PhlyLookAndFeel::drawRotarySlider yapar (yay + gövde + değer içeride).
    Bu sınıf etkileşimi ekler:

      - Sürükleme: JUCE'nin varsayılan "absolute drag" hissiyle birebir aynı
        (yatay + dikey hareket toplanır; varsayılan 220 px = tam aralık).
        Hesaplama olay bazlı birikimle yapılır; bu sayede Shift'e basınca
        değer atlamaz, duyarlık anında incelir.
      - Shift: ince ayar (duyarlık fineDragFactor kadar düşer).
      - Çift tık: varsayılan değere dön (bağlantı katmanı 0 dB'yi ayarlar).
      - Sağ tık: değer girme balonu (CallOutBox) — "-6.5", "+3 dB",
        "-inf dB" gibi girişler kabul edilir (parametrenin kendi metin
        dönüşümleri üzerinden).
*/
class PhlyKnob final : public juce::Slider
{
public:
    //==========================================================================
    PhlyKnob();

    /** İnce ayar çarpanı: Shift basılıyken duyarlık bu oranla çarpılır. */
    static constexpr double fineDragFactor = 0.1;

    /** Açık bir değer girişi balonu varsa kapatır (editör kapanışında güvenlik). */
    void closeValueEntry();

    //==========================================================================
    /** Değer göstergesini özelleştirir: büyük değer metni + küçük birim etiketi.

        Örnekler:
          - dB:    formatter = (v) -> "+0.00" / "-∞", birim = "dB"
          - yüzde: formatter = (v) -> "100",          birim = "%"

        Ayarlanmazsa "%+.2f" biçimi (birimsiz) kullanılır.

        Fonksiyonlar `float` alır: modül tanımındaki (phly_core
        ParamDescriptor) gösterim fonksiyonları doğrudan verilir; Slider'ın
        double değeri knob içinde açıkça dönüştürülür. */
    void setValueDisplay (std::function<juce::String (float)> formatter,
                          juce::String unitText = {});

    /** Değer göstergesi (dinamik birim): birim metni de değere göre üretilir.

        Örnek: cutoff — değer 1000'in altındaysa "Hz", üstündeyse "kHz". */
    void setValueDisplay (std::function<juce::String (float)> formatter,
                          std::function<juce::String (float)> unitProvider);

    /** Gösterilecek büyük değer metni (formatter varsa ondan üretilir). */
    juce::String getDisplayValueText() const;

    /** Gösterilecek küçük birim metni (boşsa çizilmez). */
    juce::String getDisplayUnitText() const;

    /** Çift yönlü yay: değer yayı bu değerden başlar (ör. EQ kazancı 0 dB).
        Ayarlanmazsa yay knob'un başından çizilir. */
    void setArcOrigin (double originValue);

    /** Sol tık yakalayıcısı: true dönerse tıklama knob'u SÜRÜKLEMEZ.
        PhlyNest'te "önce kaynağı seç, sonra knob'a tıkla" akışı bunu
        kullanır (modülasyon route'u kurar). */
    std::function<bool()> onArmedClick;

    /** Sağ tık yakalayıcısı: true dönerse değer girişi açılmaz.
        PhlyNest route'lu knob'larda derinlik/silme menüsü için kullanır. */
    std::function<bool()> onRightClick;

    /** Değer girme balonunu açar (kendi sağ tık menüsünü kuran plugin'ler
        menüden "Type value..." ile çağırır). */
    void showValueEntry();

    /** Yay başlangıcı (0…1 oran); çift yönlü değilse 0. */
    double getArcOriginProportion() const;

    //==========================================================================
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;

private:
    //==========================================================================
    /** Balonun içeriği: tek satırlık değer girişi. */
    class ValueEntry final : public juce::Component
    {
    public:
        explicit ValueEntry (PhlyKnob& knobToControl);

        void paint (juce::Graphics& g) override;
        void resized() override;

        void parentHierarchyChanged() override;
        void visibilityChanged() override;

    private:
        void tryGrabKeyboardFocus();
        void commit();
        void dismiss();

        PhlyKnob& knob;
        juce::TextEditor editor;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ValueEntry)
    };

    //==========================================================================
    juce::Point<int> dragLastPos;    // son fare konumu (olay bazlı birikim için)
    double dragProportion = 0.0;     // sürükleme boyunca biriken normalize konum

    // Değer göstergesi (LookAndFeel çizer): büyük metin üreteci + küçük birim.
    // Birim ya sabittir (displayUnit) ya da değere göre üretilir (unitProvider).
    std::function<juce::String (float)> displayFormatter;
    std::function<juce::String (float)> unitProvider;
    juce::String displayUnit;

    bool hasArcOrigin = false;
    double arcOriginValue = 0.0;

    // Balon kendini kapatınca siler; SafePointer sahipsiz kalmasın.
    juce::Component::SafePointer<juce::CallOutBox> activeValueBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyKnob)
};
