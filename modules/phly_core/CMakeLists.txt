# ==============================================================================
# phly_core — PhlyAudio'nun ortak DSP / modül kütüphanesi (Aşama 7a)
#
# Modül kontratı (PhlyModule.h) + modüllerin ses çekirdekleri:
#   - GainModule   : PhlyGain'in gain + invert + mute çekirdeği
#   - WidthModule  : PhlyWidth'in mid/side genişlik çekirdeği
#   - FilterModule : PhlyFilter'in TPT durum-değişken filtre çekirdeği
#   - CompModule   : PhlyComp'un ileri beslemeli kompresör çekirdeği
#   - Eq3Module    : PhlyEQ3'ün 3 bant EQ çekirdeği (+ PhlyEqDsp.h: TPT raf/çan)
#   - Eq8Module    : PhlyEQ8'in 8 bant parametrik EQ çekirdeği
#   - DriveModule  : PhlyDrive'ın satürasyon çekirdeği (4x oversampling)
#   - DelayModule  : PhlyDelay'in stereo gecikme çekirdeği (ping-pong)
#   - ReverbModule : PhlyVerb'in algoritmik reverb çekirdeği (8 hatlı FDN)
#   - LimiterModule: PhlyLimit'in tavan koruyucusu (limiter + kırpıcı)
#   - CrushModule  : PhlyCrush'ın lo-fi çekirdeği (bit + örnekleme hızı)
#   - ChorusModule : PhlyChorus'un koro/ensemble çekirdeği (Hermite gecikme)
#   - PhaserModule : PhlyPhaser'ın allpass zinciri (4/8/12 kademe)
#   - FlangerModule: PhlyFlanger'ın kısa gecikme + geri besleme çekirdeği
#   - GateModule   : PhlyGate'in gürültü kapısı / expander çekirdeği
#   - FractionalDelay: ortak Hermite kesirli gecikme okuyucusu
#   - SynthEngine  : PhlySynth'in 8 sesli subtraktif sentez çekirdeği
#                    (SynthVoice + polyBLEP osilatör)
#   - WaveEngine   : PhlyWave'in 8 sesli wavetable sentez çekirdeği
#                    (WaveVoice + mipmap'li WavetableBank)
#   - Modulation   : PhlyMotion çekirdeği (LFO / envelope / makro / route)
#   - PresetManager: ortak preset sistemi (fabrika + kullanıcı dosyaları)
#   - RackEngine   : çok bantlı rack motoru (crossover + bant zincirleri +
#                    tıksız yapı geçişi); PhlyNest ve (v0.3) PhlySynth FX
#                    sekmesi aynı motoru kullanır
#   - SpectrumTap / SpectrumAnalyzer : canlı spektrum (ses -> arayüz kanalı +
#                    FFT); PhlyNest bant şeridi ve PhlyEQ8 ekranı kullanır
#
# İlke: "Bir modül = hem tek başına plugin, hem PhlyNest rack birimi."
# Tek başına plugin'ler (plugins/PhlyXxx) ve PhlyNest aynı çekirdekleri
# kullanır; parametre tanımları da (ModuleType) tek doğruluk kaynağıdır.
# ==============================================================================

cmake_minimum_required(VERSION 3.22)

add_library(phly_core STATIC
    PhlyModule.h
    PhlyModule.cpp
    PhlyFilterDsp.h
    GainModule.h
    GainModule.cpp
    WidthModule.h
    WidthModule.cpp
    FilterModule.h
    FilterModule.cpp
    CompModule.h
    CompModule.cpp
    PhlyEqDsp.h
    Eq3Module.h
    Eq3Module.cpp
    Eq8Module.h
    Eq8Module.cpp
    DriveModule.h
    DriveModule.cpp
    DelayModule.h
    DelayModule.cpp
    ReverbModule.h
    ReverbModule.cpp
    LimiterModule.h
    LimiterModule.cpp
    CrushModule.h
    CrushModule.cpp
    ChorusModule.h
    ChorusModule.cpp
    PhaserModule.h
    PhaserModule.cpp
    FlangerModule.h
    FlangerModule.cpp
    GateModule.h
    GateModule.cpp
    TransientModule.h
    TransientModule.cpp
    DeEsserModule.h
    DeEsserModule.cpp
    TapeModule.h
    TapeModule.cpp
    PitchModule.h
    PitchModule.cpp
    ConvolveModule.h
    ConvolveModule.cpp
    MeterModule.h
    MeterModule.cpp
    FractionalDelay.h
    PhlySynthOsc.h
    AnalogEnvelope.h
    SynthFilterDsp.h
    SynthVoice.h
    SynthVoice.cpp
    SynthEngine.h
    SynthEngine.cpp
    SynthArp.h
    SynthArp.cpp
    WaveTable.h
    WaveTable.cpp
    WaveVoice.h
    WaveVoice.cpp
    WaveEngine.h
    WaveEngine.cpp
    SynthRandomizer.h
    SynthRandomizer.cpp
    RandomExclusions.h
    RandomExclusions.cpp
    Modulation.h
    Modulation.cpp
    SpectrumTap.h
    SpectrumAnalyzer.h
    SpectrumAnalyzer.cpp
    PresetManager.h
    PresetManager.cpp
    ModuleRandomizer.h
    ModuleRandomizer.cpp
    RackEngine.h
    RackEngine.cpp)

# Başlıklar bu klasörden bulunur ("PhlyModule.h" gibi) — tüm kullanıcılara açık.
target_include_directories(phly_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# /utf-8: kaynak dosyalar ve yorumlar UTF-8 kabul edilir (Türkçe metinler).
target_compile_options(phly_core
    PRIVATE
        "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# juce_audio_processors: NormalisableRange + APVTS parametre düzeni üreticisi
# ve (bağımlılık olarak) audio_basics/core. Arayüz (guı) bağımlılığı YOKTUR:
# modüller başsız (headless) çalışabilir.
target_link_libraries(phly_core
    PUBLIC
        juce::juce_audio_processors
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
