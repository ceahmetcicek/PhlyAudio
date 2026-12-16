# ==============================================================================
# synth_presets — PhlySynth fabrika presetleri için başsız doğrulama testi
#
# Her fabrika presetini yükler; ad, değişiklik durumu ve ses üretimi
# (sonlu + sessiz değil) kontrol edilir. Böylece yanlış parametre kimliği
# veya sessiz kalan bir preset sessizce gözden kaçmaz.
#
# Çalıştırma: build\tests\synth_presets\SynthPresetTest_artefacts\Release\
#             SynthPresetTest.exe        (çıkış kodu 0 = tüm testler geçti)
# ==============================================================================

juce_add_console_app(SynthPresetTest
    PRODUCT_NAME "SynthPresetTest")

target_sources(SynthPresetTest
    PRIVATE
        main.cpp
        ../../plugins/PhlySynth/Source/PluginProcessor.cpp
        ../../plugins/PhlySynth/Source/PluginEditor.cpp
        ../../plugins/PhlySynth/Source/FxAutomation.cpp
        ../../plugins/PhlySynth/Source/PhlySynthPresets.cpp)

target_include_directories(SynthPresetTest
    PRIVATE
        ../../plugins/PhlySynth/Source)

target_compile_definitions(SynthPresetTest
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JucePlugin_VersionString="0.2.0")

# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(SynthPresetTest
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_link_libraries(SynthPresetTest
    PRIVATE
        juce::juce_audio_utils
        phly_core
        phly_ui
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
