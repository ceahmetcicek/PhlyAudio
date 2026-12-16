#pragma once

#include <functional>
#include <map>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

namespace phly::core
{
//==============================================================================
/**
    PresetManager — PhlyAudio plugin'lerinin ortak preset sistemi.

    GUI'den bağımsızdır; plugin yalnızca durumu nasıl YAKALAYIP GERİ
    YÜKLEYECEĞİNİ söyler (Callbacks). Böylece aynı sistem APVTS'li modüllerde
    (parametre durumu) ve PhlyNest'te (rack ağacı) çalışır.

    - Fabrika presetleri: kodda tanımlı (Factory: ad + durum üreticisi).
    - Kullanıcı presetleri: `<kullanıcı veri klasörü>/PhlyAudio/Presets/
      <Plugin>/<ad>.phlypreset` — XML: <PHLYPRESET plugin="…" version="1"
      name="…"> + durum ağacı. Yüklerken plugin adı doğrulanır (başka
      plugin'in dosyası yüklenmez).
    - Seçili preset adı plugin durumunda saklanır (getName / setName):
      proje açılınca çubukta yine görünür.
    - Değişiklik: yüklenen/kaydedilen durumun anlık görüntüsü tutulur;
      yakalanan durum ondan farklıysa `isModified()` true (çubukta "*").

    İş parçacığı: yalnızca mesaj iş parçacığı.
*/
class PresetManager
{
public:
    struct Callbacks
    {
        std::function<juce::ValueTree()> capture;              // kaydedilecek durum
        std::function<void (const juce::ValueTree&)> restore;  // durumu uygula
        std::function<juce::String()> getName;                 // seçili preset adı (durumdan)
        std::function<void (const juce::String&)> setName;     // ... ve durum içine yaz
    };

    struct Factory
    {
        juce::String name;
        std::function<juce::ValueTree()> build;

        /** Menü grubu (ör. "Bass"). Boş bırakılırsa preset düz listede
            görünür — ürünlerin çoğunda preset sayısı az olduğu için
            varsayılan budur. */
        juce::String category;
    };

    struct Entry
    {
        juce::String name;
        bool isFactory = false;
        juce::File file;       // kullanıcı presetinde
        juce::String category; // fabrika presetinde, isteğe bağlı (menü grubu)
    };

    static constexpr const char* fileExtension = ".phlypreset";

    PresetManager (juce::String pluginName, Callbacks callbacks, std::vector<Factory> factoryPresets,
                   juce::File userDirectory = {});

    /** Varsayılan kullanıcı klasörü: <AppData>/PhlyAudio/Presets/<Plugin>. */
    static juce::File defaultUserDirectory (const juce::String& pluginName);

    const juce::String& getPluginName() const noexcept { return pluginName; }
    juce::File getUserDirectory() const { return userDirectory; }

    /** Önce fabrika (tanım sırası), sonra kullanıcı (ada göre) presetleri. */
    std::vector<Entry> getEntries() const;

    bool load (const Entry& entry);
    bool loadByName (const juce::String& name);

    /** Kullanıcı preseti olarak kaydeder (aynı ad varsa üzerine yazar). */
    bool save (const juce::String& name);

    /** Kullanıcı presetini siler (fabrika presetleri silinemez). */
    bool remove (const juce::String& name);

    /** Listede sonraki / önceki presete geç (başa/sona sarar). */
    bool next();
    bool previous();

    juce::String getCurrentName() const;
    bool isCurrentUserPreset() const;
    bool isModified();

    //==========================================================================
    /** APVTS yardımcısı: tüm parametreleri varsayılana çekip `values`
        (id -> gerçek değer) ile değiştirilmiş bir durum ağacı üretir. */
    static juce::ValueTree buildApvtsState (juce::AudioProcessorValueTreeState& state,
                                            const std::map<juce::String, float>& values);

    /** APVTS'li plugin'ler için hazır geri çağırmalar (ad, kök niteliği
        "presetName" olarak saklanır; yakalanan durumdan çıkarılır). */
    static Callbacks apvtsCallbacks (juce::AudioProcessorValueTreeState& state);

private:
    bool loadFile (const juce::File& file);
    void applyLoaded (const juce::ValueTree& stateTree, const juce::String& name);
    juce::String snapshotOf (const juce::ValueTree& tree) const;
    int indexOfCurrent (const std::vector<Entry>& entries) const;

    juce::String pluginName;
    Callbacks callbacks;
    std::vector<Factory> factoryPresets;
    juce::File userDirectory;
    juce::String loadedSnapshot;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};
} // namespace phly::core
