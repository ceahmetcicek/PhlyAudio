#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>

#include "FxRackHost.h"
#include "MotionState.h"
#include "PresetManager.h"
#include "RackEngine.h"
#include "SpectrumTap.h"

//==============================================================================
/**
    PhlyNest — PhlyAudio'nun çok bantlı rack host'u (v0.2; Multipass tarzı).

    Bu sınıf "durum -> motor" köprüsüdür:
      - Rack'in TEK doğruluk kaynağı, `parameters.state` içinde yaşayan "RACK"
        ağacıdır (projeyle birlikte kaydedilir):

            RACK (selected)
              BAND (uid, split, solo, mute, gain) — alçaktan yükseğe, 1..5 bant
                SLOT (uid, type, bypass, <modül parametreleri>)  — sınırsız

      - PhlyMotion kaynakları ve route'ları `parameters.state` içinde RACK'in
        kardeşi olan MOTION ağacında yaşar (bkz. MotionState.h). Makro
        değerleri APVTS parametreleridir (`macro1`…`macro4`).
      - BAND.split: bandın üst kenarı (crossover, Hz); son bantta kullanılmaz.
      - SLOT.uid tüm bantlarda benzersizdir (kart kimliği; bantlar arası
        taşımada da korunur).
      - Ağaçtaki her yapı değişikliği (slot ekle/sil/sırala/bypass, bant
        ekle/sil, slotu başka banda taşı) motor tarifini yeniden kurar.
        Modül parametreleri, crossover frekansları ve solo/mute yapı SAYILMAZ:
        canlıya doğrudan atomik yazılır (bkz. RackEngine).
      - v0.1 durumu (RACK altında doğrudan SLOT'lar) yüklenirken tek banda
        taşınır: eski projeler birebir aynı sesle açılır.
      - Geri al / yinele (v0.4): rack'teki her düzenleme ağaç üzerinden
        `UndoManager`'a kaydedilir. Yapısal her işlem ayrı bir adımdır;
        sürekli düzenlemeler (aynı knob'u ya da crossover'ı sürüklemek) tek
        adımda birleşir. Seçili bant görünüm durumudur, kaydedilmez. Durum
        yükleme geçmişi temizler.

    Kapsam notu: rack'in kendi parametreleri yoktur; yalnızca PhlyMotion'ın
    4 makro değeri DAW otomasyonuna açıktır. Modül parametreleri doğrudan
    DAW otomasyonuna açılmaz (sonraki sürümler).
*/
class PhlyNestProcessor final : public juce::AudioProcessor,
                               public phly::ui::FxRackHost
{
public:
    PhlyNestProcessor();
    ~PhlyNestProcessor() override;

    //==========================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlockExpected) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PhlyNest"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Rack API — mesaj iş parçacığı (editör + testler)
    //==========================================================================
    static constexpr int maxBands = phly::core::RackEngine::maxBands;

    /** Spektrumun gösterim kenarları (bant şeridi ekseni). */
    static constexpr float spectrumLowHz  = 20.0f;
    static constexpr float spectrumHighHz = 20000.0f;

    /** Yapı sürümü: her YAPISAL değişiklikte (slot/bant ekle-sil-sırala,
        bypass, durum yükleme) bir artar. Editör, kartları ve bant şeridini
        bu sayaç değişince yeniden kurar. */
    int getStructureVersion() const noexcept { return structureVersion; }

    //--- Bantlar --------------------------------------------------------------
    int getNumBands() const noexcept;
    int getBandUid (int band) const;

    /** Bandın alt / üst kenarı (Hz). İlk bandın altı ve son bandın üstü
        spektrum kenarlarıdır (20 Hz / 20 kHz). */
    float getBandLowHz (int band) const;
    float getBandHighHz (int band) const;

    /** Bant `band` ile `band + 1` arasındaki crossover'ı canlı değiştirir
        (yapı değil). Kenar sınırlarına ve komşulara en az 1 oktav kalacak
        şekilde kırpılır. */
    void setCrossoverHz (int band, float hz);

    bool isBandSoloed (int band) const;
    bool isBandMuted (int band) const;
    void setBandSolo (int band, bool shouldSolo); // canlı, tıksız
    void setBandMute (int band, bool shouldMute); // canlı, tıksız

    /** Bant çıkış kazancı (dB): −24 … +12, varsayılan 0. Canlı ve tıksız;
        sürüklemeler tek geri alma adımında birleşir. */
    static constexpr float minBandGainDb = -24.0f;
    static constexpr float maxBandGainDb = 12.0f;
    float getBandGainDb (int band) const;
    void setBandGainDb (int band, float gainDb);

    /** Yeni bant: seçili bandı (yer yoksa en geniş bandı) logaritmik
        ortasından ikiye böler; mevcut zincir alt yarıda kalır, yeni (boş)
        üst yarı seçilir. Bant sınırına ulaşıldıysa ya da hiçbir bant 2
        oktavdan geniş değilse false. */
    bool addBand();

    /** Bandı kaldırır; frekans aralığı alt komşusuna (ilk bantta üst
        komşusuna) katılır. Bandın modülleri de kaldırılır. Son bant
        kaldırılamaz. */
    void removeBand (int band);

    bool canAddBand() const;

    /** Seçili bant (editörün gösterdiği zincir) — projeyle kaydedilir. */
    int getSelectedBand() const;
    void setSelectedBand (int band);

    //--- Slotlar (bant adresli) ----------------------------------------------
    /** Kartlarla ortak tip (bkz. phly_ui/FxRackHost.h). */
    using SlotAddress = phly::ui::FxSlotAddress;

    int getNumSlots (int band) const;
    juce::String getSlotTypeId (int band, int slot) const override;
    int getSlotUid (int band, int slot) const;
    SlotAddress findSlot (int uid) const override;
    bool isSlotBypassed (int band, int slot) const override;
    float getSlotParamValue (int band, int slot, int paramIndex) const override;

    /** Modülü bandın sonuna ekler; bilinmeyen türde false (sınır yok). */
    bool addModule (int band, const juce::String& typeId);

    /** Modülü verilen konuma ekler (0..getNumSlots(band); dışı sona kırpılır). */
    bool insertModule (int band, const juce::String& typeId, int insertIndex);
    void removeSlot (int band, int slot) override;
    void moveSlot (int band, int fromIndex, int toIndex);

    /** Slotu (uid) başka bir bandın sonuna taşır; değerleri ve bypass'ı
        korunur. Slot zaten o banddaysa false. */
    bool moveSlotToBand (int uid, int targetBand);

    void setSlotBypassed (int band, int slot, bool shouldBypass) override;

    //--- PhlyMotion (v0.12) --------------------------------------------------
    /** MOTION ağacının kopyası (kaynaklar + route'lar; makro değerleri APVTS). */
    juce::ValueTree getMotionTree() const { return motionTree; }

    /** Ağaçtan okunan doğrulanmış modülasyon durumu. */
    phly::core::ModulationState getMotionState() const;

    /** MOTION ağacını değiştirir ve motoru tek adımda günceller (undo'lu). */
    void setMotionState (const phly::core::ModulationState& state);

    /** MOTION yapısındaki değişiklik sayacı (editör tazeleme sinyali). */
    int getMotionVersion() const noexcept { return motionVersion; }

    /** Makro parametreleri (arayüzdeki makro knob'ları buna bağlanır).
        Not: adı `getParameters` OLAMAZ — JUCE'nin AudioProcessor::getParameters()
        metodunu gölgeler ve parametre dizisini bekleyen kodu bozar. */
    juce::AudioProcessorValueTreeState& getApvts() noexcept { return parameters; }

    /** Kaynağın anlık değeri (arayüz göstergesi; LFO −1..1, diğerleri 0..1).
        Ses iş parçacığı yazar, arayüz atomik okur. */
    float getModulationSourceValue (int sourceId) const override;

    /** Slot parametresine route ekler ya da varsa derinliğini değiştirir.
        Aynı kaynak+hedef ikilisi iki kez eklenmez. Toggle/seçici hedefleri
        reddedilir (modülasyon yalnızca sürekli parametrelerde anlamlı).
        Dolu route listesinde false döner. */
    bool addModulationRoute (int sourceId, int slotUid, int paramIndex, float depth) override;

    /** Bant çıkış kazancına route ekler (hedef: bant uid). */
    bool addBandGainRoute (int sourceId, int bandUid, float depth);

    /** Hedefteki route'u kaldırır (kaynak verilmezse hedefteki tüm route'lar). */
    bool removeModulationRoutes (int targetUid, int paramIndex, bool targetIsBandGain, int sourceId = 0) override;

    /** Hedefe bağlı ilk route (yoksa depth 0 ve sourceId 0). */
    phly::core::ModulationRoute findModulationRoute (int targetUid, int paramIndex, bool targetIsBandGain) const override;

    /** Tüm route'ları siler (tek undo adımı). */
    void clearModulationRoutes();

    //--- Presetler (v0.8) ----------------------------------------------------
    /** Preset sistemi (fabrika rack'leri + kullanıcı presetleri). */
    phly::core::PresetManager& getPresetManager();

    /** Preset geri çağırmaları (testler kendi klasörüyle yönetici kurabilsin). */
    phly::core::PresetManager::Callbacks presetCallbacks();

    /** Rack'i bir preset ağacıyla değiştirir: TEK geri alma adımı; motor
        20 ms crossfade ile yeni yapıya geçer. Seçili bant ilk banda döner.
        Eski (MOTION'suz) presetlerde PhlyMotion temizlenir. */
    void loadRackPreset (const juce::ValueTree& rack);

    //--- Geri al / yinele ----------------------------------------------------
    /** Düzenleme jesti: arasındaki tüm yazımlar (birden çok parametre bile)
        TEK geri alma adımıdır — ör. EQ8 noktası sürüklemek (frekans +
        kazanç + açma). İç içe çağrılabilir. */
    void beginEditGesture() override;
    void endEditGesture() override;

    bool canUndo() const;
    bool canRedo() const;
    bool undo(); // yapıldıysa true (motor + editör tazelenir)
    bool redo();

    /** Rack'e giren / rack'ten çıkan sinyal (mono) — bant şeridinin
        spektrum analizörleri okur. */
    phly::core::SpectrumTap& getInputTap() noexcept  { return inputTap; }
    phly::core::SpectrumTap& getOutputTap() noexcept { return outputTap; }

    /** Son prepareToPlay'in örnekleme hızı (analizör için; host
        setRateAndBufferSizeDetails çağırmasa da doğru). 0 = hazırlanmadı. */
    double getPreparedSampleRate() const noexcept override { return preparedSampleRate.load(); }

    /** PhlyNest modülasyon sunar (PhlyMotion): kartlar halka çizer. */
    bool supportsModulation() const noexcept override { return true; }

    /** Slotun kazanç azaltımı (dB, pozitif) — COMP kartının göstergesi. */
    float getSlotGainReduction (int uid) const override { return engine.getSlotGainReduction (uid); }
    void setSlotParamValue (int band, int slot, int paramIndex, float value) override;

private:
    //==========================================================================
    juce::ValueTree getBand (int band) const;
    juce::ValueTree getSlot (int band, int slot) const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void rebuildFromTree();
    void migrateAndValidateTree();
    void createDefaultBands();
    void applyMotionTree();
    void resetMotionTree();
    void loadNestPreset (const juce::ValueTree& state);
    static juce::ValueTree makeBand (int uid, float splitHz);
    static std::vector<phly::core::BandRecipe> bandsFromTree (const juce::ValueTree& tree);
    int highestSlotUid() const;
    int highestBandUid() const;
    void pushBandSoloMute (int band);

    /** Yapısal düzenleme: yeni bir geri alma adımı başlatır. */
    void beginUndoStep();

    /** Sürekli düzenleme (knob / crossover sürükleme): aynı hedefe kısa
        aralıklarla gelen yazımlar tek adımda birleşir; hedef değişirse ya
        da araya duraklama girerse yeni adım başlar. */
    void beginContinuousUndoStep (const juce::String& target);

    /** Geri al / yinele sonrası: ağaç başka bir duruma geçti, motor ve
        editör baştan kurulur (20 ms crossfade ile tıksız). */
    void afterHistoryChange();

    juce::AudioProcessorValueTreeState parameters; // makro parametreleri + RACK/MOTION
    juce::ValueTree rackTree;                      // "RACK" — rack'in kaynağı
    juce::ValueTree motionTree;                    // "MOTION" — PhlyMotion kaynağı
    int structureVersion = 0;                      // yapısal değişiklik sayacı
    int motionVersion = 0;                         // MOTION değişiklik sayacı
    std::array<std::atomic<float>*, phly::core::numMacros> macroParams {};

    juce::UndoManager undoManager;                 // rack düzenleme geçmişi
    juce::String lastContinuousTarget;             // birleşen sürekli düzenleme hedefi
    juce::uint32 lastContinuousTime = 0;           // son sürekli yazım (ms)
    int editGestureDepth = 0;                      // > 0: yazımlar tek adımda

    phly::core::RackEngine engine;
    std::unique_ptr<phly::core::PresetManager> presetManager;
    phly::core::SpectrumTap inputTap;  // giriş spektrumu (ses -> arayüz, kilitsiz)
    phly::core::SpectrumTap outputTap; // çıkış spektrumu (işlenmiş ses)
    std::atomic<double> preparedSampleRate { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhlyNestProcessor)
};
