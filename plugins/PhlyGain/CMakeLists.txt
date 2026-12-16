# ==============================================================================
# PhlyGain — PhlyAudio'nun odaklı gain/trim modülü
#
# juce_add_plugin, tek bir kaynak koddan birden fazla plugin formatı üretir:
#   VST3        -> DAW'lar için (Ableton, Reaper, Cubase...)
#   Standalone  -> DAW'sız test edilebilen bağımsız uygulama
# ==============================================================================

juce_add_plugin(PhlyGain
    COMPANY_NAME                "PhlyAudio"
    COMPANY_WEBSITE             "https://github.com/ceahmetcicek/PhlyAudio"
    COMPANY_EMAIL               "ahmetbjk0786@gmail.com"
    BUNDLE_ID                   "com.phlyaudio.phlygain"
    PLUGIN_NAME                 "PhlyGain"
    PLUGIN_MANUFACTURER_CODE    Phly
    PLUGIN_CODE                 Plgn
    PRODUCT_NAME                "PhlyGain"
    DESCRIPTION                 "PhlyAudio precision gain/trim utility"
    VERSION                     1.0.0
    FORMATS                     VST3 Standalone
    IS_SYNTH                    FALSE
    VST3_CATEGORIES             Fx Tools
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE)

# --- Kaynak dosyalar ----------------------------------------------------------
target_sources(PhlyGain
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h)

# Not: Marka fontu ve ortak arayüz bileşenleri artık `modules/phly_ui`
# kütüphanesinde yaşar (bkz. modules/phly_ui/CMakeLists.txt).

# --- Önişlemci tanımları ------------------------------------------------------
# Kullanmadığımız özellikleri kapatıyoruz; böylece derleme hızlı ve çıktı sade kalır.
target_compile_definitions(PhlyGain
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

# --- Derleyici ayarları -------------------------------------------------------
# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe UI metinleri).
target_compile_options(PhlyGain
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# --- Kütüphaneler -------------------------------------------------------------
# juce_audio_utils: ses işleme + arayüz + hazır bileşenleri getirir.
# phly_core: ortak DSP çekirdeği (modül kontratı + Gain/Width/Filter modülleri).
# phly_ui: ortak arayüz kütüphanesi (tema, PhlyKnob, PhlyEditorBase, fontlar).
# juce_recommended_*: JUCE'nin önerdiği derleyici ayarları (uyarılar, optimizasyon).
target_link_libraries(PhlyGain
    PRIVATE
        juce::juce_audio_utils
        phly_core
        phly_ui
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# ==============================================================================
# Geliştirici aracı (isteğe bağlı): marka fontu render doğrulaması.
# Derlemek için:  cmake -B build -DPHLY_BUILD_FONTCHECK=ON
# Çıktı: ölçümler (mürekkep/ilerleme) + doğrulama PNG'si.
# ==============================================================================
option(PHLY_BUILD_FONTCHECK "Marka fontu dogrulama aracini derle" OFF)

if(PHLY_BUILD_FONTCHECK)
    juce_add_console_app(PhlyFontCheck PRODUCT_NAME "PhlyFontCheck")
    target_sources(PhlyFontCheck PRIVATE tools/fontcheck.cpp)
    target_compile_definitions(PhlyFontCheck PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_compile_options(PhlyFontCheck PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
    target_include_directories(PhlyFontCheck PRIVATE "${CMAKE_SOURCE_DIR}/modules/phly_ui")
    target_link_libraries(PhlyFontCheck PRIVATE PhlyUiAssets juce::juce_graphics juce::juce_events)
endif()

# --- Gecici: ekran goruntusu araci -------------------------------------------
if(PHLY_BUILD_SNAPSHOTS)
    juce_add_console_app(PhlyGainSnapshot PRODUCT_NAME "PhlyGainSnapshot")
    target_sources(PhlyGainSnapshot PRIVATE tools/snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(PhlyGainSnapshot PRIVATE Source)
    target_compile_definitions(PhlyGainSnapshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0"
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_compile_options(PhlyGainSnapshot PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
    target_link_libraries(PhlyGainSnapshot PRIVATE
        juce::juce_audio_utils phly_core phly_ui
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()


