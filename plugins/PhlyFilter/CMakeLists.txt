# ==============================================================================
# PhlyFilter — PhlyAudio'nun odaklı filtre modülü
#
# juce_add_plugin, tek bir kaynak koddan birden fazla plugin formatı üretir:
#   VST3        -> DAW'lar için (Ableton, Reaper, Cubase...)
#   Standalone  -> DAW'sız test edilebilen bağımsız uygulama
# ==============================================================================

juce_add_plugin(PhlyFilter
    COMPANY_NAME                "PhlyAudio"
    COMPANY_WEBSITE             "https://github.com/ceahmetcicek/PhlyAudio"
    COMPANY_EMAIL               "ahmetbjk0786@gmail.com"
    BUNDLE_ID                   "com.phlyaudio.phlyfilter"
    PLUGIN_NAME                 "PhlyFilter"
    PLUGIN_MANUFACTURER_CODE    Phly
    PLUGIN_CODE                 Plfl
    PRODUCT_NAME                "PhlyFilter"
    DESCRIPTION                 "PhlyAudio focused filter"
    VERSION                     1.0.0
    FORMATS                     VST3 Standalone
    IS_SYNTH                    FALSE
    VST3_CATEGORIES             Fx Filter
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE)

# --- Kaynak dosyalar ----------------------------------------------------------
target_sources(PhlyFilter
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h)

# --- Önişlemci tanımları ------------------------------------------------------
target_compile_definitions(PhlyFilter
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

# --- Derleyici ayarları -------------------------------------------------------
# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(PhlyFilter
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# --- Kütüphaneler -------------------------------------------------------------
# phly_core: ortak DSP çekirdeği (modül kontratı + Gain/Width/Filter modülleri).
# phly_ui: ortak arayüz kütüphanesi (tema, PhlyKnob, PhlyEditorBase, fontlar).
target_link_libraries(PhlyFilter
    PRIVATE
        juce::juce_audio_utils
        phly_core
        phly_ui
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# --- Gecici: ekran goruntusu araci -------------------------------------------
if(PHLY_BUILD_SNAPSHOTS)
    juce_add_console_app(PhlyFilterSnapshot PRODUCT_NAME "PhlyFilterSnapshot")
    target_sources(PhlyFilterSnapshot PRIVATE tools/snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(PhlyFilterSnapshot PRIVATE Source)
    target_compile_definitions(PhlyFilterSnapshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0"
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_compile_options(PhlyFilterSnapshot PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
    target_link_libraries(PhlyFilterSnapshot PRIVATE
        juce::juce_audio_utils phly_core phly_ui
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()


