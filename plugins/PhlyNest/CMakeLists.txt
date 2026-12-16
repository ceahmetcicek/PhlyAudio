# ==============================================================================
# PhlyNest — PhlyAudio'nun çok bantlı rack host'u (Multipass tarzı)
#
# juce_add_plugin, tek bir kaynak koddan birden fazla plugin formatı üretir:
#   VST3        -> DAW'lar için (Ableton, Reaper, Cubase...)
#   Standalone  -> DAW'sız test edilebilen bağımsız uygulama
# ==============================================================================

set(PHLYNEST_VERSION 1.0.0)

juce_add_plugin(PhlyNest
    COMPANY_NAME                "PhlyAudio"
    COMPANY_WEBSITE             "https://github.com/ceahmetcicek/PhlyAudio"
    COMPANY_EMAIL               "ahmetbjk0786@gmail.com"
    BUNDLE_ID                   "com.phlyaudio.phlynest"
    PLUGIN_NAME                 "PhlyNest"
    PLUGIN_MANUFACTURER_CODE    Phly
    PLUGIN_CODE                 Pnst
    PRODUCT_NAME                "PhlyNest"
    DESCRIPTION                 "PhlyAudio multiband rack host"
    VERSION                     ${PHLYNEST_VERSION}
    FORMATS                     VST3 Standalone
    IS_SYNTH                    FALSE
    VST3_CATEGORIES             Fx Tools
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE)

# --- Kaynak dosyalar ----------------------------------------------------------
target_sources(PhlyNest
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/BandStrip.cpp
        Source/BandStrip.h
        Source/MotionInspector.cpp
        Source/MotionInspector.h
        Source/MotionState.h
        Source/MotionStrip.cpp
        Source/MotionStrip.h
        Source/NestPresets.cpp
        Source/NestPresets.h)

# --- Önişlemci tanımları ------------------------------------------------------
target_compile_definitions(PhlyNest
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

# --- Derleyici ayarları -------------------------------------------------------
# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(PhlyNest
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# --- Kütüphaneler -------------------------------------------------------------
# phly_core: modül kontratı + Gain/Width/Filter modülleri (rack birimleri).
# phly_ui: ortak arayüz kütüphanesi (tema, PhlyEditorBase, fontlar).
target_link_libraries(PhlyNest
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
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
    juce_add_console_app(PhlyNestSnapshot PRODUCT_NAME "PhlyNestSnapshot")

    target_sources(PhlyNestSnapshot
        PRIVATE
            tools/snapshot.cpp
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp
            Source/BandStrip.cpp
            Source/MotionInspector.cpp
            Source/MotionState.h
            Source/MotionStrip.cpp
            Source/NestPresets.cpp)

    target_include_directories(PhlyNestSnapshot PRIVATE Source)

    target_compile_definitions(PhlyNestSnapshot
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JucePlugin_VersionString="${PHLYNEST_VERSION}"
            JUCE_MODAL_LOOPS_PERMITTED=1)   # etkileşim testi: olay döngüsü

    target_compile_options(PhlyNestSnapshot PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

    target_link_libraries(PhlyNestSnapshot
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
            phly_core
            phly_ui
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
