#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <set>

#include <juce_audio_processors/juce_audio_processors.h>

#include "FxAutomation.h"
#include "FxRackHost.h"
#include "PresetManager.h"
#include "RackEngine.h"
#include "SynthEngine.h"
#include "SynthRandomizer.h"

//==============================================================================
/**
    PhlySynth işlemcisi — v0.2.0 (Analog Core).

    Kabuk yalnızca DAW yaşam döngüsünü yönetir: MIDI girişi, APVTS
    parametreleri, presetler. Sesin tamamı ortak çekirdekte üretilir
    (`phly::core::SynthEngine`).

    - Giriş yok, stereo (veya mono) çıkış var; `IS_SYNTH`.
    - Ekran klavyesi için `MidiKeyboardState` işlemcide yaşar; editör kapanıp
      açılsa da çalınan notalar kaybolmaz.
*/
class PhlySynthProcessor final : public juce::AudioProcessor,
                                 public phly::ui::FxRackHost,
                                 private juce::Timer
{
public:
    //==========================================================================
    PhlySynthProcessor();
    ~PhlySynthProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlySynth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    /** Arayüz katmanının parametrelere bağlanabilmesi için (Attachment'lar). */
    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }

    /** Ekran klavyesi (editör + işlemci aynı durumu paylaşır). */
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    /** Arpeggiator (arayüz: çalan adım göstergesi). */
    const phly::core::Arpeggiator& getArpeggiator() const noexcept { return synthEngine.getArpeggiator(); }

    /** Arayüz osiloskobu için motorun çıkış örnekleri. */
    phly::core::SpectrumTap& getScopeTap() noexcept { return synthEngine.getScopeTap(); }

    /** Preset sistemi (fabrika + kullanıcı presetleri; ilk istekte kurulur). */
    phly::core::PresetManager& getPresetManager();

    //==========================================================================
    // Rastgelelikten çıkarma (v0.7.1) — knob'a sağ tık menüsünden yönetilir.
    //
    // Liste APVTS ağacında DEĞİL, plugin durum XML'indeki "RANDOM" düğümünde
    // tutulur: preset karşılaştırması ("değişti" göstergesi) etkilenmez,
    // proje kaydıyla birlikte taşınır.

    /** Random/Vary üretecinden çıkarılan parametre kimlikleri. */
    const std::set<juce::String>& getRandomExclusions() const noexcept { return randomExcluded; }

    bool isRandomExcluded (const juce::String& paramId) const;

    /** Parametreyi üreteçten çıkarır / yeniden dahil eder (mesaj iş parçacığı). */
    void setRandomExcluded (const juce::String& paramId, bool excluded);

    //==========================================================================
    // Random/Vary KAPSAMI (v0.9) — RANDOM düğmesine sağ tıkla seçilir,
    // dışlama listesiyle aynı yerde (durum XML'indeki "RANDOM" düğümü) yaşar.

    phly::core::SynthRandomizer::Scope getRandomScope() const noexcept { return randomScope; }
    void setRandomScope (phly::core::SynthRandomizer::Scope scope);

    /** VARY sapma genişliği (0.05 … 1.0). Ses parametresi DEĞİLDİR: DAW
        otomasyonuna açılmaz, kapsamla aynı yerde (durum XML'i) yaşar. */
    float getVaryAmount() const noexcept { return varyAmount; }
    void setVaryAmount (float amount);

    /** FX zincirindeki modüllerin knob'larını rastgeler.

        Zincirin YAPISI korunur: modül eklenmez, silinmez, sırası ve bypass
        durumu değişmez — onu kullanıcı kurmuştur. Yalnızca parametreler
        yazılır ve "mix" türü değerler makul bantta tutulur (rastgele bir
        %100 wet reverb patch'i kullanılamaz hâle getirir). */
    void randomizeFxParams (juce::Random& random);

    /** Host otomasyon değerlerini FX ağacına yazar (mesaj iş parçacığı).

        Normalde 20 Hz zamanlayıcı çağırır; testler ve durum kaydı da elle
        çağırabilir. Ses motoru bu yolu kullanmaz: motor değerleri blok
        başında doğrudan ayna parametrelerden alır. */
    void flushFxAutomationToTree();

    //==========================================================================
    // FX zinciri (v0.3) — seri pedalboard: synth çıkışından sonra gelen
    // PhlyAudio modülleri (Drive / Delay / Verb / EQ / Comp / Limit ...).
    //
    // Durumun tek doğruluk kaynağı APVTS ağacındaki "FX" düğümüdür; böylece
    // proje kaydı ve presetler FX'i kendiliğinden taşır. Ses motoru ortak
    // `phly::core::RackEngine`dir (tek bant = PhlyNest'in seri rack'iyle
    // örnek-örnek aynı yol); yapı değişiklikleri 20 ms çapraz geçişle
    // uygulanır, yani çalarken modül eklemek tık yapmaz.

    /** Zincirdeki modül sayısı. */
    int getNumFxSlots() const;

    /** Slotun kalıcı kimliği (kart adresi değil, kimliği); yoksa 0. */
    int getFxSlotUid (int slot) const;

    /** Modülü zincirin sonuna ekler; bilinmeyen türde false (sınır yok). */
    bool addFxModule (const juce::String& typeId);

    /** Modülü verilen konuma ekler (sürükle-bırak). */
    bool insertFxModule (const juce::String& typeId, int insertIndex);

    /** Kartı zincirde taşır (yeniden sıralama). */
    void moveFxSlot (int fromIndex, int toIndex);

    /** Yapı sürümü: editör bunu yoklar, değiştiyse kartları yeniden kurar. */
    int getFxStructureVersion() const noexcept { return fxStructureVersion; }

    //--- phly::ui::FxRackHost (band daima 0: zincir tek bantlıdır) -----------
    juce::String getSlotTypeId (int band, int slot) const override;
    phly::ui::FxSlotAddress findSlot (int uid) const override;
    bool isSlotBypassed (int band, int slot) const override;
    float getSlotParamValue (int band, int slot, int paramIndex) const override;
    void setSlotParamValue (int band, int slot, int paramIndex, float value) override;
    void setSlotBypassed (int band, int slot, bool shouldBypass) override;
    void removeSlot (int band, int slot) override;

    /** PhlySynth'te FX geri alma yığını yok (v0.3): jestler etkisizdir. */
    void beginEditGesture() override {}
    void endEditGesture() override {}

    /** DAW otomasyon jesti: knob sürüklemesi host'ta tek düzenleme adımıdır. */
    void beginSlotParamGesture (int band, int slot, int paramIndex) override;
    void endSlotParamGesture (int band, int slot, int paramIndex) override;

    double getPreparedSampleRate() const noexcept override { return preparedSampleRate.load(); }
    float getSlotGainReduction (int uid) const override { return fxEngine.getSlotGainReduction (uid); }

private:
    //==========================================================================
    /** APVTS'teki güncel değerleri motora aktarır (blok başında bir kez). */
    void syncParamsToEngine();

    /** Synth parametreleri + FX otomasyon aynalarını içeren düzen. */
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** 20 Hz: ayna parametreleri FX ağacına yazar (arayüz + proje kaydı). */
    void timerCallback() override;

    /** Ses iş parçacığı: değişen ayna değerlerini canlı motora uygular. */
    void applyFxAutomationToEngine();

    /** Zincir değişti: aynaların hedef kimliği + adı + değeri yenilenir. */
    void syncFxAutomationTargets();

    /** (yuva, parametre) -> ayna parametre; aralık dışıysa nullptr. */
    phly::synth::FxAutomationParameter* automationParam (int slot, int paramIndex) const noexcept;

    static constexpr int fxAutoSlotCount = phly::synth::FxAutomationParameter::numSlots;
    static constexpr int fxAutoParamCount = phly::synth::FxAutomationParameter::numParams;

    std::array<phly::synth::FxAutomationParameter*, phly::synth::FxAutomationParameter::numTotal>
        fxAutoParams {};
    std::array<std::atomic<float>*, phly::synth::FxAutomationParameter::numTotal> rawFxAuto {};
    std::array<float, phly::synth::FxAutomationParameter::numTotal> lastAppliedFxAuto {};
    std::array<float, phly::synth::FxAutomationParameter::numTotal> lastTreeFxAuto {};

    std::atomic<bool> fxAutoReapply { true };
    std::atomic<bool> fxHostDisplayDirty { false };
    juce::String fxAutomationSignature;

    //--- FX zinciri (iç) -----------------------------------------------------
    /** APVTS ağacındaki "FX" düğümü; yoksa kurulur. */
    juce::ValueTree fxNode();
    juce::ValueTree fxNode() const;

    /** Slot düğümü (konuma göre); yoksa geçersiz ağaç. */
    juce::ValueTree fxSlot (int slot) const;

    /** Ağaçtan tarif üretip motora yayınlar + yapı sürümünü arttırır. */
    void rebuildFxEngine();

    /** Durum/preset yüklendikten sonra motoru ağaçla eşitler. */
    void refreshAfterStateChange();

    int highestFxSlotUid() const;

    juce::AudioProcessorValueTreeState parameters;
    std::unique_ptr<phly::core::PresetManager> presetManager;

    // Rastgelelikten çıkarılan parametre kimlikleri (yalnızca mesaj iş parçacığı).
    std::set<juce::String> randomExcluded;
    phly::core::SynthRandomizer::Scope randomScope;
    float varyAmount = 0.5f;

    // Parametre değerlerine ses iş parçacığından kilitsiz okuma için işaretçiler.
    std::array<std::atomic<float>*, phly::core::SynthEngine::numParams> rawParams {};

    phly::core::SynthEngine synthEngine;
    phly::core::RackEngine fxEngine;          // synth sonrası seri FX zinciri
    std::atomic<double> preparedSampleRate { 0.0 };
    int fxStructureVersion = 0;

    juce::MidiKeyboardState keyboardState;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlySynthProcessor)
};
