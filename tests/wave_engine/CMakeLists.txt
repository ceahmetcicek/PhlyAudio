# ==============================================================================
# wave_engine — PhlyWave ses motoru (WaveEngine) için başsız doğrulama testi
#
# Motoru plugin paketlemesi olmadan örnekler: MIDI üretir, çıkışı ölçer.
# Parametre sözleşmesi, sessizlik, akort, wavetable kareleri, filtre, polifoni,
# soft limit ve osiloskop tap'i kanıtlanır.
#
# Çalıştırma: build\tests\wave_engine\WaveEngineTest_artefacts\Release\
#             WaveEngineTest.exe        (çıkış kodu 0 = tüm testler geçti)
# ==============================================================================

juce_add_console_app(WaveEngineTest
    PRODUCT_NAME "WaveEngineTest")

target_sources(WaveEngineTest
    PRIVATE
        main.cpp)

# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(WaveEngineTest
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_link_libraries(WaveEngineTest
    PRIVATE
        phly_core
        juce::juce_dsp
        juce::juce_events
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
