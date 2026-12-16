# ==============================================================================
# rack_engine — PhlyNest ses motoru (RackEngine) için başsız doğrulama testi
#
# Motoru doğrudan (plugin paketlemesi olmadan) örneklendirir: sinüs sinyal
# geçirir, her yapı değişiminde örnek-örnek sıçramayı (tık göstergesi) ölçer
# ve 20 ms crossfade sayesinde sınır altında kaldığını KANITLAR.
#
# Çalıştırma: build\tests\rack_engine\RackEngineTest_artefacts\Release\
#             RackEngineTest.exe        (çıkış kodu 0 = tüm testler geçti)
# ==============================================================================

juce_add_console_app(RackEngineTest
    PRODUCT_NAME "RackEngineTest")

set(phlynestSourceDir ${CMAKE_CURRENT_SOURCE_DIR}/../../plugins/PhlyNest/Source)

target_sources(RackEngineTest
    PRIVATE
        main.cpp)

target_include_directories(RackEngineTest
    PRIVATE
        ${phlynestSourceDir})

# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(RackEngineTest
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_link_libraries(RackEngineTest
    PRIVATE
        phly_core
        juce::juce_dsp
        juce::juce_events
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
