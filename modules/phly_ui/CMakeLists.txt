# ==============================================================================
# phly_ui — PhlyAudio'nun ortak arayüz kütüphanesi (Aşama 5a)
#
# Tüm PhlyAudio plugin'lerinin paylaştığı görsel katman:
#   - PhlyTheme.h      : palet + marka tipografisi (tek kaynak)
#   - PhlyLookAndFeel  : marka çizimi + tooltip balonu
#   - PhlyKnob         : imza knob bileşeni
#   - PhlyReductionMeter: kazanç azaltımı (GR) göstergesi
#   - PhlyValueBox     : sürüklenebilir değer kutusu
#   - PhlyPresetBar    : marka satırındaki preset çubuğu (PresetManager)
#   - Eq8Panel         : PhlyEQ8 eğri ekranı + bant satırı (PhlyParamAccess ile;
#                        tek başına plugin ve PhlyNest kartı aynı paneli kullanır)
#   - fonts/           : Manrope (statik 400/700, OFL) — BinaryData ile gömülü
#
# Statik kütüphanedir: plugin'ler sadece `phly_ui` linkler, hepsi bu kadar.
# ==============================================================================

cmake_minimum_required(VERSION 3.22)

# --- Marka fontu (BinaryData) -------------------------------------------------
# Manrope statik dosyaları plugin ikilisinin içine gömülür; arayüz sistem
# fontundan bağımsız, her makinede birebir aynı görünür.
juce_add_binary_data(PhlyUiAssets
    HEADER_NAME PhlyUiAssets.h
    NAMESPACE   PhlyUiAssets
    SOURCES
        fonts/ManropeRegular.ttf
        fonts/ManropeBold.ttf)

# --- Ortak arayüz kütüphanesi -------------------------------------------------
add_library(phly_ui STATIC
    PhlyTheme.h
    PhlyKnob.cpp
    PhlyKnob.h
    PhlyLookAndFeel.cpp
    PhlyLookAndFeel.h
    PhlyEditorBase.cpp
    PhlyEditorBase.h
    PhlyReductionMeter.cpp
    PhlyReductionMeter.h
    PhlyParamAccess.h
    PhlyValueBox.cpp
    PhlyValueBox.h
    Eq8Panel.cpp
    Eq8Panel.h
    FxRackHost.h
    RandomBar.h
    RandomBar.cpp
    ModuleCard.h
    ModuleCard.cpp
    CustomCards.h
    CustomCards.cpp
    FxChainWidgets.h
    FxChainWidgets.cpp
    PhlyPresetBar.cpp
    PhlyPresetBar.h)

# Başlıklar bu klasörden bulunur ("PhlyTheme.h" gibi) — tüm kullanıcılara açık.
# PhlyUiAssets de PUBLIC: font ikili verisi kullanan herkese otomatik gelir.
target_include_directories(phly_ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# /utf-8: kaynak dosyalar ve yorumlar UTF-8 kabul edilir (Türkçe metinler).
target_compile_options(phly_ui
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_link_libraries(phly_ui
    PUBLIC
        juce::juce_audio_processors
        juce::juce_gui_basics
        PhlyUiAssets
        phly_core
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
