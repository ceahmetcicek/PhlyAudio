# ==============================================================================
# modulation — PhlyMotion çekirdeği için başsız doğrulama testi (Aşama A1)
#
# LFO dalga biçimleri, tempo senkronu, fade-in, envelope attack/release,
# makro kaynakları, route derinliği / invert / eğri, snapshot ve route
# silme yumuşatması ölçülür.
#
# Çalıştırma: build\tests\modulation\ModulationTest_artefacts\Release\
#             ModulationTest.exe        (çıkış kodu 0 = tüm testler geçti)
# ==============================================================================

juce_add_console_app(ModulationTest
    PRODUCT_NAME "ModulationTest")

target_sources(ModulationTest
    PRIVATE
        main.cpp)

# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(ModulationTest
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_link_libraries(ModulationTest
    PRIVATE
        phly_core
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
