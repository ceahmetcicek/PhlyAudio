# ==============================================================================
# PhlySynth — PhlyAudio'nun ilk enstrümanı (subtraktif / sanal analog)
#
# IS_SYNTH TRUE + NEEDS_MIDI_INPUT TRUE: DAW'lar plugin'i enstrüman olarak
# listeler; ses girişi yoktur, stereo çıkış üretir.
# ==============================================================================

juce_add_plugin(PhlySynth
    COMPANY_NAME                "PhlyAudio"
    COMPANY_WEBSITE             "https://github.com/ceahmetcicek/PhlyAudio"
    COMPANY_EMAIL               "ahmetbjk0786@gmail.com"
    BUNDLE_ID                   "com.phlyaudio.phlysynth"
    PLUGIN_NAME                 "PhlySynth"
    PLUGIN_MANUFACTURER_CODE    Phly
    PLUGIN_CODE                 Plsy
    PRODUCT_NAME                "PhlySynth"
    DESCRIPTION                 "PhlyAudio subtractive synthesizer"
    VERSION                     1.0.0
    FORMATS                     VST3 Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    VST3_CATEGORIES             "Instrument|Synth"
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE)

# --- Kaynak dosyalar ----------------------------------------------------------
target_sources(PhlySynth
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/FxAutomation.cpp
        Source/FxAutomation.h
        Source/PhlySynthPresets.cpp
        Source/PhlySynthPresets.h)

# --- Önişlemci tanımları ------------------------------------------------------
target_compile_definitions(PhlySynth
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

# --- Derleyici ayarları -------------------------------------------------------
# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(PhlySynth
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# --- Kütüphaneler -------------------------------------------------------------
# juce_audio_utils: MidiKeyboardComponent (ekran klavyesi).
# phly_core: SynthEngine + SynthVoice (8 sesli sentez çekirdeği).
# phly_ui: ortak arayüz (tema, PhlyKnob, PhlyEditorBase, preset çubuğu).
target_link_libraries(PhlySynth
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
    juce_add_console_app(PhlySynthSnapshot PRODUCT_NAME "PhlySynthSnapshot")

    target_sources(PhlySynthSnapshot
        PRIVATE
            tools/snapshot.cpp
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp
            Source/FxAutomation.cpp
            Source/PhlySynthPresets.cpp)

    target_include_directories(PhlySynthSnapshot PRIVATE Source)

    target_compile_definitions(PhlySynthSnapshot
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JucePlugin_VersionString="1.0.0")

    target_compile_options(PhlySynthSnapshot PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

    target_link_libraries(PhlySynthSnapshot
        PRIVATE
            juce::juce_audio_utils
            phly_core
            phly_ui
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
