# ==============================================================================
# PhlyWidth — PhlyAudio'nun odaklı stereo genişlik modülü
#
# juce_add_plugin, tek bir kaynak koddan birden fazla plugin formatı üretir:
#   VST3        -> DAW'lar için (Ableton, Reaper, Cubase...)
#   Standalone  -> DAW'sız test edilebilen bağımsız uygulama
# ==============================================================================

juce_add_plugin(PhlyWidth
    COMPANY_NAME                "PhlyAudio"
    COMPANY_WEBSITE             "https://github.com/ceahmetcicek/PhlyAudio"
    COMPANY_EMAIL               "ahmetbjk0786@gmail.com"
    BUNDLE_ID                   "com.phlyaudio.phlywidth"
    PLUGIN_NAME                 "PhlyWidth"
    PLUGIN_MANUFACTURER_CODE    Phly
    PLUGIN_CODE                 Plwd
    PRODUCT_NAME                "PhlyWidth"
    DESCRIPTION                 "PhlyAudio stereo width utility"
    VERSION                     1.0.0
    FORMATS                     VST3 Standalone
    IS_SYNTH                    FALSE
    VST3_CATEGORIES             Fx Spatial
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE)

# --- Kaynak dosyalar ----------------------------------------------------------
target_sources(PhlyWidth
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h)

# --- Önişlemci tanımları ------------------------------------------------------
target_compile_definitions(PhlyWidth
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

# --- Derleyici ayarları -------------------------------------------------------
# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(PhlyWidth
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# --- Kütüphaneler -------------------------------------------------------------
# phly_core: ortak DSP çekirdeği (modül kontratı + Gain/Width/Filter modülleri).
# phly_ui: ortak arayüz kütüphanesi (tema, PhlyKnob, PhlyEditorBase, fontlar).
target_link_libraries(PhlyWidth
    PRIVATE
        juce::juce_audio_utils
        phly_core
        phly_ui
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# --- Gecici: ekran goruntusu araci -------------------------------------------
if(PHLY_BUILD_SNAPSHOTS)
    juce_add_console_app(PhlyWidthSnapshot PRODUCT_NAME "PhlyWidthSnapshot")
    target_sources(PhlyWidthSnapshot PRIVATE tools/snapshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(PhlyWidthSnapshot PRIVATE Source)
    target_compile_definitions(PhlyWidthSnapshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_VersionString="1.0.0"
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_compile_options(PhlyWidthSnapshot PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")
    target_link_libraries(PhlyWidthSnapshot PRIVATE
        juce::juce_audio_utils phly_core phly_ui
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()


