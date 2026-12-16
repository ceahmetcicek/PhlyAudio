# ==============================================================================
# synth_engine — PhlySynth ses motoru (SynthEngine) için başsız doğrulama testi
#
# Motoru plugin paketlemesi olmadan örneklendirir: MIDI notaları üretir,
# çıkışı ölçer. Akort, polifoni, tık, filtre, soft limit ve osiloskop tap'i
# kanıtlanır.
#
# Çalıştırma: build\tests\synth_engine\SynthEngineTest_artefacts\Release\
#             SynthEngineTest.exe        (çıkış kodu 0 = tüm testler geçti)
# ==============================================================================

juce_add_console_app(SynthEngineTest
    PRODUCT_NAME "SynthEngineTest")

target_sources(SynthEngineTest
    PRIVATE
        main.cpp)

# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(SynthEngineTest
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_link_libraries(SynthEngineTest
    PRIVATE
        phly_core
        juce::juce_dsp
        juce::juce_events
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
