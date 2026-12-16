# ==============================================================================
# PhlyCrush — PhlyAudio'nun lo-fi modülü (bit + örnekleme hızı düşürme)
#
# juce_add_plugin, tek bir kaynak koddan birden fazla plugin formatı üretir:
#   VST3        -> DAW'lar için (Ableton, Reaper, Cubase...)
#   Standalone  -> DAW'sız test edilebilen bağımsız uygulama
#
# DSP çekirdeği phly_core'dadır (CrushModule): aynı çekirdek PhlyNest'te
# CRUSH kartı olarak da çalışır ("bir modül, iki yer").
# ==============================================================================

juce_add_plugin(PhlyCrush
    COMPANY_NAME                "PhlyAudio"
    COMPANY_WEBSITE             "https://github.com/ceahmetcicek/PhlyAudio"
    COMPANY_EMAIL               "ahmetbjk0786@gmail.com"
    BUNDLE_ID                   "com.phlyaudio.phlycrush"
    PLUGIN_NAME                 "PhlyCrush"
    PLUGIN_MANUFACTURER_CODE    Phly
    PLUGIN_CODE                 Plcr
    PRODUCT_NAME                "PhlyCrush"
    DESCRIPTION                 "PhlyAudio analog-flavoured saturation"
    VERSION                     1.0.0
    FORMATS                     VST3 Standalone
    IS_SYNTH                    FALSE
    VST3_CATEGORIES             Fx Distortion
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE)

# --- Kaynak dosyalar ----------------------------------------------------------
target_sources(PhlyCrush
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h)

# --- Önişlemci tanımları ------------------------------------------------------
target_compile_definitions(PhlyCrush
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

# --- Derleyici ayarları -------------------------------------------------------
# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(PhlyCrush
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# --- Kütüphaneler -------------------------------------------------------------
target_link_libraries(PhlyCrush
    PRIVATE
        juce::juce_audio_utils
        phly_core
        phly_ui
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# ==============================================================================
# Geliştirici aracı (isteğe bağlı): editörü ekrana açmadan PNG'ye çizer.
# Derlemek için:  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON  (seçenek: üst CMakeLists)
# ==============================================================================
if(PHLY_BUILD_SNAPSHOTS)
    juce_add_console_app(PhlyCrushSnapshot PRODUCT_NAME "PhlyCrushSnapshot")

    target_sources(PhlyCrushSnapshot
        PRIVATE
            tools/snapshot.cpp
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp)

    target_include_directories(PhlyCrushSnapshot PRIVATE Source)

    target_compile_definitions(PhlyCrushSnapshot
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JucePlugin_VersionString="1.0.0")

    target_compile_options(PhlyCrushSnapshot PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

    target_link_libraries(PhlyCrushSnapshot
        PRIVATE
            juce::juce_audio_utils
            phly_core
            phly_ui
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
