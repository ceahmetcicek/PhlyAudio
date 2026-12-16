# ==============================================================================
# nest_state — PhlyNest işlemcisi için başsız doğrulama testi (v0.2)
#
# Gerçek işlemciyi (PhlyNestProcessor) plugin paketlemesi olmadan örnekler:
# çok bantlı durum ağacının kurallarını (bant ekle/sil, crossover kırpma,
# bantlar arası taşıma), v0.1 projelerinin taşınmasını ve kaydet/yükle
# round-trip'ini KANITLAR. Editör kaynakları yalnızca linkleme için derlenir
# (createEditor); test pencere açmaz.
#
# Çalıştırma: build\tests\nest_state\NestStateTest_artefacts\Release\
#             NestStateTest.exe        (çıkış kodu 0 = tüm testler geçti)
# ==============================================================================

juce_add_console_app(NestStateTest
    PRODUCT_NAME "NestStateTest")

set(phlynestSourceDir ${CMAKE_CURRENT_SOURCE_DIR}/../../plugins/PhlyNest/Source)

target_sources(NestStateTest
    PRIVATE
        main.cpp
        ${phlynestSourceDir}/PluginProcessor.cpp
        ${phlynestSourceDir}/PluginEditor.cpp
        ${phlynestSourceDir}/BandStrip.cpp
        ${phlynestSourceDir}/MotionInspector.cpp
        ${phlynestSourceDir}/MotionStrip.cpp
        ${phlynestSourceDir}/NestPresets.cpp)

target_include_directories(NestStateTest
    PRIVATE
        ${phlynestSourceDir})

target_compile_definitions(NestStateTest
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JucePlugin_VersionString="test")

# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(NestStateTest
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_link_libraries(NestStateTest
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        phly_core
        phly_ui
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
