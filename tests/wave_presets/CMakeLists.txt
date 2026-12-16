# ==============================================================================
# wave_presets — PhlyWave fabrika presetleri için başsız doğrulama testi
#
# Her fabrika presetini yükler; ad, kategori, Init uyumu ve ses üretimi
# (sonlu + sessiz değil + soft limit içinde) kontrol edilir. Böylece yanlış
# parametre kimliği veya sessiz kalan bir preset sessizce gözden kaçmaz.
#
# Çalıştırma: build\tests\wave_presets\WavePresetTest_artefacts\Release\
#             WavePresetTest.exe        (çıkış kodu 0 = tüm testler geçti)
# ==============================================================================

juce_add_console_app(WavePresetTest
    PRODUCT_NAME "WavePresetTest")

target_sources(WavePresetTest
    PRIVATE
        main.cpp
        ../../plugins/PhlyWave/Source/PhlyWavePresets.cpp
        ../../plugins/PhlyWave/Source/PhlyWavePresets.h)

target_include_directories(WavePresetTest
    PRIVATE
        ../../plugins/PhlyWave/Source)

# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(WavePresetTest
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_link_libraries(WavePresetTest
    PRIVATE
        juce::juce_audio_utils
        phly_core
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
