# ==============================================================================
# PhlyWave — PhlyAudio'nun ilk wavetable enstrümanı (v0.1)
#
# IS_SYNTH TRUE + NEEDS_MIDI_INPUT TRUE: DAW'lar plugin'i enstrüman olarak
# listeler; ses girişi yoktur, stereo çıkış üretir.
# ==============================================================================

juce_add_plugin(PhlyWave
    COMPANY_NAME                "PhlyAudio"
    COMPANY_WEBSITE             "https://github.com/ceahmetcicek/PhlyAudio"
    COMPANY_EMAIL               "ahmetbjk0786@gmail.com"
    BUNDLE_ID                   "com.phlyaudio.phlywave"
    PLUGIN_NAME                 "PhlyWave"
    PLUGIN_MANUFACTURER_CODE    Phly
    PLUGIN_CODE                 Plwv
    PRODUCT_NAME                "PhlyWave"
    DESCRIPTION                 "PhlyAudio wavetable synthesizer"
    VERSION                     0.1.0
    FORMATS                     VST3 Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    VST3_CATEGORIES             "Instrument|Synth"
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE)

# --- Kaynak dosyalar ----------------------------------------------------------
target_sources(PhlyWave
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/PhlyWavePresets.cpp
        Source/PhlyWavePresets.h)

# --- Önişlemci tanımları ------------------------------------------------------
target_compile_definitions(PhlyWave
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

# --- Derleyici ayarları -------------------------------------------------------
target_compile_options(PhlyWave
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# --- Kütüphaneler -------------------------------------------------------------
target_link_libraries(PhlyWave
    PRIVATE
        juce::juce_audio_utils
        phly_core
        phly_ui
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
