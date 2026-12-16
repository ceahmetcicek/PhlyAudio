# ==============================================================================
# PhlyAudio — üst düzey proje yapılandırması
#
# Bu dosya tüm PhlyAudio plugin'lerinin buluştuğu ana CMake dosyasıdır.
# Görevleri:
#   1) JUCE framework'ünü sabitlenmiş sürümle indirmek (FetchContent)
#   2) modules/ altındaki ortak kütüphaneleri ve plugins/ altındaki plugin
#      projelerini derlemeye dahil etmek
# ==============================================================================

cmake_minimum_required(VERSION 3.22)

project(PhlyAudio VERSION 0.6.0 LANGUAGES C CXX)

# --- JUCE framework -----------------------------------------------------------
# Sürümü bilerek sabitliyoruz ("pin"): her makinede ve her zaman aynı JUCE
# sürümüyle derlenir. Böylece habersiz güncellemeler projeyi bozamaz.
include(FetchContent)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.4
    GIT_SHALLOW    TRUE)

FetchContent_MakeAvailable(JUCE)

# --- Geliştirici araçları (isteğe bağlı) ---------------------------------------
# Editörleri ekrana açmadan PNG'ye çizen araçlar (PhlyNestSnapshot,
# PhlyCompSnapshot, PhlyEQ3Snapshot, PhlyEQ8Snapshot):  cmake -B build -DPHLY_BUILD_SNAPSHOTS=ON
option(PHLY_BUILD_SNAPSHOTS "Arayuz goruntu araclarini derle" OFF)

# --- Ortak kütüphaneler -------------------------------------------------------
add_subdirectory(modules/phly_core)
add_subdirectory(modules/phly_ui)

# --- Plugin'ler ---------------------------------------------------------------
add_subdirectory(plugins/PhlyGain)
add_subdirectory(plugins/PhlyWidth)
add_subdirectory(plugins/PhlyFilter)
add_subdirectory(plugins/PhlyComp)
add_subdirectory(plugins/PhlyEQ3)
add_subdirectory(plugins/PhlyEQ8)
add_subdirectory(plugins/PhlyDrive)
add_subdirectory(plugins/PhlyCrush)
add_subdirectory(plugins/PhlyChorus)
add_subdirectory(plugins/PhlyPhaser)
add_subdirectory(plugins/PhlyFlanger)
add_subdirectory(plugins/PhlyGate)
add_subdirectory(plugins/PhlyTransient)
add_subdirectory(plugins/PhlyDeEsser)
add_subdirectory(plugins/PhlyTape)
add_subdirectory(plugins/PhlyPitch)
add_subdirectory(plugins/PhlyConvolve)
add_subdirectory(plugins/PhlyMeter)
add_subdirectory(plugins/PhlyDelay)
add_subdirectory(plugins/PhlyVerb)
add_subdirectory(plugins/PhlyLimit)
add_subdirectory(plugins/PhlyNest)
add_subdirectory(plugins/PhlySynth)
add_subdirectory(plugins/PhlyWave)

# --- Testler ------------------------------------------------------------------
add_subdirectory(tests/rack_engine)
add_subdirectory(tests/nest_state)
add_subdirectory(tests/modulation)
add_subdirectory(tests/synth_engine)
add_subdirectory(tests/synth_presets)
add_subdirectory(tests/wave_engine)
add_subdirectory(tests/wave_presets)
