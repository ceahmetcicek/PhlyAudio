# ==============================================================================
# PhlyComp — PhlyAudio'nun odaklı kompresör modülü
#
# juce_add_plugin, tek bir kaynak koddan birden fazla plugin formatı üretir:
#   VST3        -> DAW'lar için (Ableton, Reaper, Cubase...)
#   Standalone  -> DAW'sız test edilebilen bağımsız uygulama
#
# DSP çekirdeği phly_core'dadır (CompModule): aynı çekirdek PhlyNest'te
# COMP kartı olarak da çalışır ("bir modül, iki yer").
# ==============================================================================

juce_add_plugin(PhlyComp
    COMPANY_NAME                "PhlyAudio"
    COMPANY_WEBSITE             "https://github.com/ceahmetcicek/PhlyAudio"
    COMPANY_EMAIL               "ahmetbjk0786@gmail.com"
    BUNDLE_ID                   "com.phlyaudio.phlycomp"
    PLUGIN_NAME                 "PhlyComp"
    PLUGIN_MANUFACTURER_CODE    Phly
    PLUGIN_CODE                 Plcp
    PRODUCT_NAME                "PhlyComp"
    DESCRIPTION                 "PhlyAudio focused compressor"
    VERSION                     1.0.0
    FORMATS                     VST3 Standalone
    IS_SYNTH                    FALSE
    VST3_CATEGORIES             Fx Dynamics
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE)

# --- Kaynak dosyalar ----------------------------------------------------------
target_sources(PhlyComp
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h)

# --- Önişlemci tanımları ------------------------------------------------------
target_compile_definitions(PhlyComp
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_STRICT_REFCOUNTEDPOINTER=1)

# --- Derleyici ayarları -------------------------------------------------------
# /utf-8: kaynak dosyalar ve metinler UTF-8 kabul edilir (Türkçe yorumlar).
target_compile_options(PhlyComp
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# --- Kütüphaneler -------------------------------------------------------------
target_link_libraries(PhlyComp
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
    juce_add_console_app(PhlyCompSnapshot PRODUCT_NAME "PhlyCompSnapshot")

    target_sources(PhlyCompSnapshot
        PRIVATE
            tools/snapshot.cpp
            Source/PluginProcessor.cpp
            Source/PluginEditor.cpp)

    target_include_directories(PhlyCompSnapshot PRIVATE Source)

    target_compile_definitions(PhlyCompSnapshot
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JucePlugin_VersionString="1.0.0"
            JUCE_MODAL_LOOPS_PERMITTED=1)   # gösterge zamanlayıcısı için olay döngüsü

    target_compile_options(PhlyCompSnapshot PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

    target_link_libraries(PhlyCompSnapshot
        PRIVATE
            juce::juce_audio_utils
            phly_core
            phly_ui
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
