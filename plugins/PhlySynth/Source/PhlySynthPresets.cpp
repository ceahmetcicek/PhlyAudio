#include "PhlySynthPresets.h"

#include "SynthEngine.h"
#include "SynthRandomizer.h"

#include <map>
#include <utility>

namespace
{
    using Values = std::map<juce::String, float>;

    /** Fabrika preseti: tüm parametreler varsayılan, `values` ile değiştirilmiş. */
    phly::core::PresetManager::Factory makeFactory (juce::AudioProcessorValueTreeState& state,
                                                    juce::String name, Values values,
                                                    juce::String category = {})
    {
        return { std::move (name),
                 [&state, values = std::move (values)]
                 {
                     return phly::core::PresetManager::buildApvtsState (state, values);
                 },
                 std::move (category) };
    }

    //--------------------------------------------------------------------------
    /** "Surprise Me": randomizer'dan TOHUMLU üretilen hazır fikir.

        Neden tohum? Preset her açılışta aynı olmalı — proje kaydı, preset
        karşılaştırması ve kullanıcının "bu sesi beğendim" demesi buna bağlı.
        Rastgele ama TEKRARLANABİLİR.

        Çıkış kazancı elle verilir: üreteç `output`a dokunmaz ve fabrika
        presetlerinin seviye bandı (≤ 8 dB) korunmalıdır. Değerler ölçülerek
        bulundu (bkz. SynthPresetTest seviye kapısı). */
    phly::core::PresetManager::Factory makeSurprise (juce::AudioProcessorValueTreeState& state,
                                                     juce::String name, int seed, float outputDb)
    {
        return { std::move (name),
                 [&state, seed, outputDb]
                 {
                     juce::Random random (seed);

                     auto values = phly::core::SynthRandomizer::generate (
                         phly::core::SynthEngine::getParamType(), {},
                         phly::core::SynthRandomizer::Mode::randomize, 1.0f, random);

                     values["output"] = outputDb;

                     return phly::core::PresetManager::buildApvtsState (state, values);
                 },
                 "Surprise Me" };
    }
} // namespace

//==============================================================================
std::vector<phly::core::PresetManager::Factory>
    createSynthFactoryPresets (juce::AudioProcessorValueTreeState& state)
{
    return {
        //--- Init -----------------------------------------------------------------
        makeFactory (state, "Init", {}),

        //--- Analog Core (v0.2) ---------------------------------------------------
        makeFactory (state, "Triple Saw", {
            { "osc1Level", 80.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 60.0f },
            { "osc3Tune", -7.0f }, { "osc3Level", 55.0f },
            { "cutoff", 4200.0f }, { "resonance", 15.0f }, { "filterEnvAmount", 1.0f },
            { "filterDrive", 18.0f },
            { "filterBOn", 1.0f }, { "filterBCutoff", 5200.0f }, { "filterBResonance", 8.0f },
            { "filterBMode", 1.0f }, { "filterRouting", 1.0f },
            { "ampAttack", 20.0f }, { "ampDecay", 800.0f }, { "ampSustain", 75.0f },
            { "ampRelease", 600.0f }, { "output", -1.6f }
        }, "Analog Core"),

        makeFactory (state, "Sub Bass", {
            { "osc1Octave", -1.0f }, { "osc1Level", 70.0f }, { "osc2Level", 0.0f },
            { "subLevel", 70.0f }, { "subWave", 1.0f }, { "subOctave", 0.0f },
            { "cutoff", 300.0f }, { "resonance", 16.0f }, { "filterEnvAmount", 1.4f },
            { "filterDecay", 420.0f }, { "filterSustain", 18.0f }, { "filterRelease", 260.0f },
            { "ampAttack", 4.0f }, { "ampDecay", 650.0f }, { "ampSustain", 88.0f },
            { "ampRelease", 240.0f }, { "output", -7.1f }
        }, "Analog Core"),

        makeFactory (state, "Dual Filter Pad", {
            { "osc1Level", 70.0f }, { "osc2Tune", 9.0f }, { "osc2Level", 60.0f },
            { "osc3Wave", 1.0f }, { "osc3Tune", -9.0f }, { "osc3Level", 40.0f },
            { "cutoff", 1800.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.8f },
            { "filterDrive", 12.0f },
            { "filterBOn", 1.0f }, { "filterBCutoff", 6000.0f }, { "filterBResonance", 24.0f },
            { "filterBMode", 2.0f }, { "filterBEnvAmount", 0.6f }, { "filterRouting", 1.0f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f },
            { "filterSustain", 65.0f }, { "filterRelease", 2600.0f },
            { "ampAttack", 900.0f }, { "ampDecay", 1400.0f }, { "ampSustain", 84.0f },
            { "ampRelease", 2600.0f },
            { "lfoRate", 0.28f }, { "lfoToCutoff", 0.45f }, { "output", -0.5f }
        }, "Analog Core"),

        makeFactory (state, "Notch Motion", {
            { "osc1Level", 80.0f }, { "osc2Tune", -12.0f }, { "osc2Level", 55.0f },
            { "osc3Tune", 12.0f }, { "osc3Level", 45.0f },
            { "cutoff", 7000.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 0.4f },
            { "filterBOn", 1.0f }, { "filterBCutoff", 1400.0f }, { "filterBResonance", 32.0f },
            { "filterBMode", 3.0f }, { "filterBEnvAmount", 1.6f }, { "filterRouting", 0.0f },
            { "filterDecay", 900.0f }, { "filterSustain", 40.0f }, { "filterRelease", 700.0f },
            { "ampAttack", 30.0f }, { "ampDecay", 900.0f }, { "ampSustain", 78.0f },
            { "ampRelease", 800.0f }, { "lfoRate", 0.42f }, { "lfoToCutoff", 0.8f },
            { "output", -8.0f }
        }, "Analog Core"),

        //--- v0.2b: unison, mono/legato, mod matrisi, karakter ----------------
        makeFactory (state, "Unison Stack", {
            { "osc1Level", 82.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 58.0f },
            { "osc3Tune", -7.0f }, { "osc3Level", 48.0f },
            { "cutoff", 5200.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 0.7f },
            { "ampAttack", 18.0f }, { "ampDecay", 750.0f }, { "ampSustain", 80.0f },
            { "ampRelease", 700.0f }, { "unisonCount", 3.0f }, { "unisonDetune", 18.0f },
            { "drift", 12.0f }, { "output", -8.0f }
        }, "Analog Core"),

        makeFactory (state, "Mono Legato Lead", {
            { "osc1Level", 86.0f }, { "osc2Tune", 12.0f }, { "osc2Level", 48.0f },
            { "cutoff", 3300.0f }, { "resonance", 18.0f }, { "filterEnvAmount", 1.2f },
            { "filterDecay", 420.0f }, { "filterSustain", 45.0f }, { "filterRelease", 350.0f },
            { "ampAttack", 8.0f }, { "ampDecay", 500.0f }, { "ampSustain", 82.0f },
            { "ampRelease", 420.0f }, { "glide", 90.0f }, { "voiceMode", 2.0f },
            { "unisonCount", 1.0f }, { "unisonDetune", 8.0f }, { "drift", 6.0f },
            { "output", -2.0f }
        }, "Analog Core"),

        makeFactory (state, "Mono Bass", {
            { "osc1Octave", -1.0f }, { "osc1Level", 90.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 4.0f }, { "osc2Level", 38.0f },
            { "subLevel", 28.0f },
            { "cutoff", 460.0f }, { "resonance", 28.0f }, { "filterEnvAmount", 2.2f },
            { "filterAttack", 1.0f }, { "filterDecay", 320.0f }, { "filterSustain", 12.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 3.0f }, { "ampDecay", 420.0f },
            { "ampSustain", 86.0f }, { "ampRelease", 220.0f }, { "glide", 28.0f },
            { "voiceMode", 1.0f }, { "unisonCount", 1.0f }, { "unisonDetune", 6.0f },
            { "drift", 9.0f }, { "output", -4.0f }
        }, "Analog Core"),

        makeFactory (state, "Sync Lead", {
            { "osc1Wave", 2.0f }, { "osc1Level", 82.0f },
            { "osc2Wave", 2.0f }, { "osc2Tune", 19.0f }, { "osc2Level", 46.0f },
            { "syncOsc2", 1.0f },
            { "cutoff", 4600.0f }, { "resonance", 16.0f }, { "filterEnvAmount", 1.6f },
            { "filterDecay", 380.0f }, { "filterSustain", 35.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 4.0f }, { "ampDecay", 420.0f }, { "ampSustain", 76.0f },
            { "ampRelease", 300.0f }, { "drift", 7.0f }, { "output", -7.0f }
        }, "Analog Core"),

        makeFactory (state, "Ring Motion", {
            { "osc1Wave", 2.0f }, { "osc1Level", 34.0f },
            { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 0.0f },
            { "ringMod", 68.0f }, { "cutoff", 5400.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 0.8f }, { "ampAttack", 12.0f }, { "ampDecay", 900.0f },
            { "ampSustain", 74.0f }, { "ampRelease", 700.0f },
            { "lfo2Rate", 0.35f }, { "mod1Source", 2.0f }, { "mod1Dest", 10.0f },
            { "mod1Amount", 35.0f }, { "output", -1.3f }
        }, "Analog Core"),

        makeFactory (state, "LFO2 Pad", {
            { "osc1Level", 72.0f }, { "osc2Tune", -9.0f }, { "osc2Level", 54.0f },
            { "osc3Wave", 1.0f }, { "osc3Tune", 9.0f }, { "osc3Level", 36.0f },
            { "cutoff", 2300.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.8f },
            { "filterAttack", 900.0f }, { "filterDecay", 1600.0f },
            { "filterSustain", 62.0f }, { "filterRelease", 2400.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1600.0f },
            { "ampSustain", 82.0f }, { "ampRelease", 2800.0f },
            { "lfo2Rate", 0.18f }, { "lfo2Fade", 800.0f },
            { "mod1Source", 2.0f }, { "mod1Dest", 10.0f }, { "mod1Amount", 42.0f },
            { "mod2Source", 2.0f }, { "mod2Dest", 14.0f }, { "mod2Amount", 20.0f },
            { "output", -5.6f }
        }, "Analog Core"),

        makeFactory (state, "Velocity Morph", {
            { "osc1Wave", 2.0f }, { "osc1Level", 82.0f },
            { "osc2Tune", -12.0f }, { "osc2Level", 42.0f },
            { "cutoff", 720.0f }, { "resonance", 24.0f }, { "filterEnvAmount", 1.0f },
            { "filterDecay", 520.0f }, { "filterSustain", 48.0f }, { "filterRelease", 380.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 650.0f }, { "ampSustain", 70.0f },
            { "ampRelease", 420.0f }, { "mod1Source", 6.0f }, { "mod1Dest", 10.0f },
            { "mod1Amount", 70.0f }, { "output", -6.0f }
        }, "Analog Core"),

        makeFactory (state, "Drift Pad", {
            { "osc1Level", 66.0f }, { "osc2Tune", 9.0f }, { "osc2Level", 54.0f },
            { "osc3Tune", -9.0f }, { "osc3Level", 46.0f },
            { "cutoff", 3000.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 0.6f },
            { "ampAttack", 1400.0f }, { "ampDecay", 1800.0f }, { "ampSustain", 82.0f },
            { "ampRelease", 3200.0f }, { "lfoRate", 0.2f }, { "lfoToCutoff", 0.4f },
            { "unisonCount", 3.0f }, { "unisonDetune", 22.0f }, { "drift", 35.0f },
            { "output", -6.4f }
        }, "Analog Core"),

        //--- Klasikler (v0.1) -----------------------------------------------------
        makeFactory (state, "Warm Saw", {
            { "cutoff", 4200.0f }, { "filterEnvAmount", 1.2f }
        }, "Classics"),

        makeFactory (state, "Detuned Wide", {
            { "osc2Tune", 14.0f }, { "osc2Level", 70.0f },
            { "cutoff", 7500.0f }, { "resonance", 10.0f }, { "output", -5.0f }
        }, "Classics"),

        makeFactory (state, "Pluck", {
            { "ampAttack", 1.0f }, { "ampDecay", 250.0f }, { "ampSustain", 0.0f }, { "ampRelease", 250.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 0.0f }, { "filterRelease", 200.0f },
            { "filterEnvAmount", 3.0f }, { "cutoff", 900.0f }, { "resonance", 25.0f }, { "output", 1.0f }
        }, "Classics"),

        makeFactory (state, "Acid", {
            { "osc1Wave", 3.0f }, { "osc1Width", 32.0f }, { "osc2Level", 0.0f },
            { "cutoff", 300.0f }, { "resonance", 58.0f }, { "filterEnvAmount", 4.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 200.0f }, { "filterSustain", 0.0f }, { "filterRelease", 180.0f },
            { "ampDecay", 280.0f }, { "ampSustain", 35.0f }, { "ampRelease", 180.0f },
            { "glide", 60.0f }, { "output", -4.0f }
        }, "Classics"),

        makeFactory (state, "Pad", {
            { "ampAttack", 900.0f }, { "ampDecay", 1200.0f }, { "ampSustain", 80.0f }, { "ampRelease", 2500.0f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1500.0f }, { "filterSustain", 60.0f }, { "filterRelease", 2500.0f },
            { "cutoff", 2200.0f }, { "filterEnvAmount", 1.2f },
            { "osc2Tune", -9.0f }, { "lfoRate", 0.4f }, { "lfoToCutoff", 0.6f }, { "output", -7.0f }
        }, "Classics"),

        makeFactory (state, "Bass", {
            { "osc1Octave", -1.0f }, { "osc2Wave", 3.0f }, { "osc2Octave", -1.0f },
            { "osc2Tune", 4.0f }, { "osc2Level", 45.0f },
            { "cutoff", 420.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 2.5f },
            { "filterDecay", 300.0f }, { "filterSustain", 10.0f }, { "filterRelease", 200.0f },
            { "ampDecay", 400.0f }, { "ampSustain", 70.0f }, { "ampRelease", 200.0f },
            { "output", -7.0f }
        }, "Classics"),

        makeFactory (state, "Soft Keys", {
            { "osc1Wave", 0.0f }, { "osc1Level", 70.0f },
            { "osc2Wave", 1.0f }, { "osc2Tune", 7.0f },
            { "cutoff", 4500.0f }, { "resonance", 5.0f }, { "filterEnvAmount", 0.8f },
            { "ampAttack", 5.0f }, { "ampDecay", 800.0f }, { "ampSustain", 50.0f }, { "ampRelease", 900.0f },
            { "output", -5.0f }
        }, "Classics"),

        //--- Bass -----------------------------------------------------------------
        makeFactory (state, "Deep Sub", {
            { "osc1Wave", 0.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 100.0f }, { "osc2Level", 0.0f },
            { "cutoff", 220.0f }, { "resonance", 8.0f }, { "filterEnvAmount", 1.0f },
            { "filterDecay", 300.0f }, { "filterSustain", 20.0f }, { "filterRelease", 250.0f },
            { "ampAttack", 8.0f }, { "ampDecay", 600.0f }, { "ampSustain", 85.0f }, { "ampRelease", 300.0f },
            { "glide", 25.0f }, { "output", -5.4f }
        }, "Bass"),

        makeFactory (state, "Reese Bass", {
            { "osc1Octave", -1.0f }, { "osc1Level", 80.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", -18.0f }, { "osc2Level", 75.0f },
            { "cutoff", 650.0f }, { "resonance", 22.0f }, { "filterEnvAmount", 1.4f },
            { "filterDecay", 600.0f }, { "filterSustain", 35.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 800.0f }, { "ampSustain", 88.0f }, { "ampRelease", 350.0f },
            { "lfoRate", 0.22f }, { "lfoToCutoff", 0.35f }, { "output", -8.8f }
        }, "Bass"),

        makeFactory (state, "Rubber Bass", {
            { "osc1Wave", 3.0f }, { "osc1Octave", -1.0f }, { "osc1Width", 38.0f }, { "osc1Level", 90.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 5.0f }, { "osc2Level", 35.0f },
            { "cutoff", 330.0f }, { "resonance", 38.0f }, { "filterEnvAmount", 3.2f },
            { "filterAttack", 1.0f }, { "filterDecay", 260.0f }, { "filterSustain", 5.0f }, { "filterRelease", 200.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 380.0f }, { "ampSustain", 62.0f }, { "ampRelease", 180.0f },
            { "output", -8.4f }
        }, "Bass"),

        makeFactory (state, "Growl Bass", {
            { "osc1Octave", -1.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", -1.0f }, { "osc2Tune", -8.0f },
            { "osc2Width", 32.0f }, { "osc2Level", 65.0f },
            { "noiseLevel", 4.0f },
            { "cutoff", 300.0f }, { "resonance", 42.0f }, { "filterEnvAmount", 2.8f },
            { "filterAttack", 1.0f }, { "filterDecay", 400.0f }, { "filterSustain", 10.0f }, { "filterRelease", 250.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 600.0f }, { "ampSustain", 80.0f }, { "ampRelease", 220.0f },
            { "lfoWave", 1.0f }, { "lfoRate", 6.5f }, { "lfoToCutoff", 0.7f },
            { "output", -9.0f }
        }, "Bass"),

        makeFactory (state, "Pick Bass", {
            { "osc1Octave", -1.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", -1.0f }, { "osc2Tune", 12.0f },
            { "osc2Width", 28.0f }, { "osc2Level", 45.0f },
            { "noiseLevel", 2.0f },
            { "cutoff", 750.0f }, { "resonance", 16.0f }, { "filterEnvAmount", 2.6f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 0.0f }, { "filterRelease", 150.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 320.0f }, { "ampSustain", 55.0f }, { "ampRelease", 160.0f },
            { "output", -6.4f }
        }, "Bass"),

        makeFactory (state, "Wobble Bass", {
            { "osc1Octave", -1.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", -1.0f }, { "osc2Tune", 6.0f }, { "osc2Level", 50.0f },
            { "cutoff", 320.0f }, { "resonance", 40.0f }, { "filterEnvAmount", 1.8f },
            { "filterDecay", 500.0f }, { "filterSustain", 40.0f }, { "filterRelease", 250.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 500.0f }, { "ampSustain", 92.0f }, { "ampRelease", 220.0f },
            { "lfoWave", 3.0f }, { "lfoRate", 2.8f }, { "lfoToCutoff", 1.4f }, { "output", -9.5f }
        }, "Bass"),

        //--- Lead -----------------------------------------------------------------
        makeFactory (state, "Saw Lead", {
            { "osc1Level", 90.0f }, { "osc2Tune", 12.0f }, { "osc2Level", 60.0f },
            { "cutoff", 5200.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.2f },
            { "filterDecay", 400.0f }, { "filterSustain", 40.0f }, { "filterRelease", 350.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 350.0f },
            { "glide", 20.0f }, { "output", -5.0f }
        }, "Lead"),

        makeFactory (state, "Square Lead", {
            { "osc1Wave", 3.0f }, { "osc1Width", 50.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Width", 30.0f }, { "osc2Tune", -7.0f }, { "osc2Level", 45.0f },
            { "cutoff", 4200.0f }, { "resonance", 22.0f }, { "filterEnvAmount", 1.6f },
            { "filterDecay", 350.0f }, { "filterSustain", 35.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 8.0f }, { "ampDecay", 300.0f }, { "ampSustain", 72.0f }, { "ampRelease", 260.0f },
            { "output", -10.5f }
        }, "Lead"),

        makeFactory (state, "Octave Lead", {
            { "osc1Level", 90.0f },
            { "osc2Octave", 1.0f }, { "osc2Tune", 3.0f }, { "osc2Level", 40.0f },
            { "cutoff", 6000.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 1.0f },
            { "filterDecay", 400.0f }, { "filterSustain", 50.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 72.0f }, { "ampRelease", 300.0f },
            { "output", -6.0f }
        }, "Lead"),

        makeFactory (state, "Portamento Lead", {
            { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Width", 40.0f }, { "osc2Tune", -12.0f }, { "osc2Level", 40.0f },
            { "cutoff", 3200.0f }, { "resonance", 28.0f }, { "filterEnvAmount", 1.8f },
            { "filterDecay", 500.0f }, { "filterSustain", 45.0f }, { "filterRelease", 400.0f },
            { "ampAttack", 10.0f }, { "ampDecay", 600.0f }, { "ampSustain", 82.0f }, { "ampRelease", 400.0f },
            { "glide", 220.0f }, { "output", -7.4f }
        }, "Lead"),

        makeFactory (state, "Screamer", {
            { "osc1Level", 90.0f }, { "osc2Tune", 25.0f }, { "osc2Level", 70.0f },
            { "cutoff", 7200.0f }, { "resonance", 42.0f }, { "filterEnvAmount", 2.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 300.0f }, { "filterSustain", 50.0f }, { "filterRelease", 250.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 300.0f }, { "ampSustain", 85.0f }, { "ampRelease", 250.0f },
            { "lfoRate", 5.6f }, { "lfoToPitch", 0.15f }, { "output", -6.0f }
        }, "Lead"),

        makeFactory (state, "Whistle Lead", {
            { "osc1Wave", 0.0f }, { "osc1Level", 90.0f },
            { "osc2Wave", 0.0f }, { "osc2Tune", 4.0f }, { "osc2Level", 30.0f },
            { "cutoff", 9000.0f }, { "resonance", 5.0f }, { "filterEnvAmount", 0.5f },
            { "filterAttack", 20.0f }, { "filterDecay", 400.0f }, { "filterSustain", 60.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 60.0f }, { "ampDecay", 400.0f }, { "ampSustain", 85.0f }, { "ampRelease", 300.0f },
            { "lfoRate", 5.8f }, { "lfoToPitch", 0.25f },
            { "glide", 120.0f }, { "output", -8.8f }
        }, "Lead"),

        makeFactory (state, "Pulse Lead", {
            { "osc1Wave", 3.0f }, { "osc1Width", 20.0f }, { "osc1Level", 90.0f },
            { "osc2Wave", 3.0f }, { "osc2Width", 65.0f }, { "osc2Tune", -7.0f }, { "osc2Level", 50.0f },
            { "cutoff", 5000.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 1.4f },
            { "filterAttack", 1.0f }, { "filterDecay", 250.0f }, { "filterSustain", 40.0f }, { "filterRelease", 200.0f },
            { "ampAttack", 3.0f }, { "ampDecay", 250.0f }, { "ampSustain", 70.0f }, { "ampRelease", 200.0f },
            { "output", -11.0f }
        }, "Lead"),

        makeFactory (state, "Hard Lead", {
            { "osc1Level", 90.0f },
            { "osc2Wave", 3.0f }, { "osc2Tune", 35.0f }, { "osc2Width", 45.0f }, { "osc2Level", 60.0f },
            { "cutoff", 2600.0f }, { "resonance", 45.0f }, { "filterEnvAmount", 2.4f },
            { "filterAttack", 1.0f }, { "filterDecay", 300.0f }, { "filterSustain", 45.0f }, { "filterRelease", 200.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 300.0f }, { "ampSustain", 82.0f }, { "ampRelease", 200.0f },
            { "output", -9.4f }
        }, "Lead"),

        //--- Pad ------------------------------------------------------------------
        makeFactory (state, "Warm Pad", {
            { "osc1Level", 75.0f }, { "osc2Tune", -12.0f }, { "osc2Level", 65.0f },
            { "cutoff", 1800.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 1500.0f }, { "filterDecay", 2000.0f }, { "filterSustain", 60.0f }, { "filterRelease", 3000.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 85.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.25f }, { "lfoToCutoff", 0.4f }, { "output", -8.0f }
        }, "Pad"),

        makeFactory (state, "Glass Pad", {
            { "osc1Wave", 0.0f }, { "osc1Level", 80.0f },
            { "osc2Wave", 1.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 5.0f }, { "osc2Level", 45.0f },
            { "cutoff", 7000.0f }, { "resonance", 8.0f }, { "filterEnvAmount", 0.8f },
            { "filterAttack", 1000.0f }, { "filterDecay", 1500.0f }, { "filterSustain", 55.0f }, { "filterRelease", 2500.0f },
            { "ampAttack", 800.0f }, { "ampDecay", 1200.0f }, { "ampSustain", 80.0f }, { "ampRelease", 2500.0f },
            { "lfoRate", 0.35f }, { "lfoToCutoff", 0.5f }, { "output", -7.0f }
        }, "Pad"),

        makeFactory (state, "String Pad", {
            { "osc1Level", 80.0f }, { "osc2Tune", 9.0f }, { "osc2Level", 70.0f },
            { "cutoff", 3000.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 800.0f }, { "filterDecay", 1200.0f }, { "filterSustain", 60.0f }, { "filterRelease", 1800.0f },
            { "ampAttack", 600.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 82.0f }, { "ampRelease", 1800.0f },
            { "lfoWave", 1.0f }, { "lfoRate", 0.5f }, { "lfoToCutoff", 0.3f }, { "output", -8.0f }
        }, "Pad"),

        makeFactory (state, "Choir Pad", {
            { "osc1Wave", 1.0f }, { "osc1Level", 85.0f },
            { "osc2Tune", -10.0f }, { "osc2Level", 40.0f },
            { "noiseLevel", 2.0f },
            { "cutoff", 2200.0f }, { "resonance", 15.0f }, { "filterEnvAmount", 0.8f },
            { "filterAttack", 1500.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 60.0f }, { "filterRelease", 3000.0f },
            { "ampAttack", 1500.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 85.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.2f }, { "lfoToCutoff", 0.35f }, { "output", -7.0f }
        }, "Pad"),

        makeFactory (state, "Drone Pad", {
            { "osc1Octave", -1.0f }, { "osc1Level", 80.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f },
            { "osc2Width", 45.0f }, { "osc2Level", 55.0f },
            { "cutoff", 900.0f }, { "resonance", 24.0f }, { "filterEnvAmount", 0.6f },
            { "filterAttack", 2500.0f }, { "filterDecay", 3000.0f }, { "filterSustain", 70.0f }, { "filterRelease", 5000.0f },
            { "ampAttack", 2500.0f }, { "ampDecay", 2000.0f }, { "ampSustain", 90.0f }, { "ampRelease", 5000.0f },
            { "lfoRate", 0.08f }, { "lfoToCutoff", 0.8f }, { "output", -9.0f }
        }, "Pad"),

        makeFactory (state, "Shimmer Pad", {
            { "osc1Wave", 0.0f }, { "osc1Octave", 1.0f }, { "osc1Level", 60.0f },
            { "osc2Wave", 1.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 8.0f }, { "osc2Level", 55.0f },
            { "noiseLevel", 1.0f },
            { "cutoff", 9000.0f }, { "resonance", 5.0f }, { "filterEnvAmount", 0.5f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1500.0f }, { "filterSustain", 60.0f }, { "filterRelease", 3000.0f },
            { "ampAttack", 1000.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 78.0f }, { "ampRelease", 3500.0f },
            { "lfoRate", 0.45f }, { "lfoToCutoff", 0.7f }, { "output", -5.8f }
        }, "Pad"),

        makeFactory (state, "Dark Pad", {
            { "osc1Octave", -1.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", -1.0f }, { "osc2Tune", -10.0f },
            { "osc2Width", 38.0f }, { "osc2Level", 55.0f },
            { "cutoff", 700.0f }, { "resonance", 18.0f }, { "filterEnvAmount", 0.8f },
            { "filterAttack", 1800.0f }, { "filterDecay", 2000.0f }, { "filterSustain", 65.0f }, { "filterRelease", 4000.0f },
            { "ampAttack", 1800.0f }, { "ampDecay", 1600.0f }, { "ampSustain", 82.0f }, { "ampRelease", 4000.0f },
            { "lfoWave", 1.0f }, { "lfoRate", 0.15f }, { "lfoToCutoff", 0.3f }, { "output", -8.0f }
        }, "Pad"),

        makeFactory (state, "Motion Pad", {
            { "osc1Level", 80.0f }, { "osc2Tune", 15.0f }, { "osc2Level", 70.0f },
            { "cutoff", 2600.0f }, { "resonance", 22.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 1000.0f }, { "filterDecay", 1200.0f }, { "filterSustain", 60.0f }, { "filterRelease", 2600.0f },
            { "ampAttack", 900.0f }, { "ampDecay", 1200.0f }, { "ampSustain", 80.0f }, { "ampRelease", 2600.0f },
            { "lfoWave", 1.0f }, { "lfoRate", 0.65f }, { "lfoToCutoff", 1.2f }, { "output", -8.0f }
        }, "Pad"),

        //--- Keys -----------------------------------------------------------------
        makeFactory (state, "Bell Keys", {
            { "osc1Wave", 0.0f }, { "osc1Level", 75.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 3.0f }, { "osc2Level", 55.0f },
            { "cutoff", 8000.0f }, { "resonance", 5.0f }, { "filterEnvAmount", 0.5f },
            { "filterAttack", 1.0f }, { "filterDecay", 900.0f }, { "filterSustain", 20.0f }, { "filterRelease", 1000.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 900.0f }, { "ampSustain", 30.0f }, { "ampRelease", 1200.0f },
            { "output", -5.0f }
        }, "Keys"),

        makeFactory (state, "Organ Keys", {
            { "osc1Wave", 3.0f }, { "osc1Width", 50.0f }, { "osc1Level", 70.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f }, { "osc2Level", 50.0f },
            { "cutoff", 5000.0f }, { "resonance", 8.0f }, { "filterEnvAmount", 0.6f },
            { "filterAttack", 1.0f }, { "filterDecay", 100.0f }, { "filterSustain", 95.0f }, { "filterRelease", 150.0f },
            { "ampAttack", 3.0f }, { "ampDecay", 100.0f }, { "ampSustain", 95.0f }, { "ampRelease", 150.0f },
            { "lfoRate", 6.0f }, { "lfoToCutoff", 0.15f }, { "output", -9.7f }
        }, "Keys"),

        makeFactory (state, "Clav Keys", {
            { "osc1Wave", 3.0f }, { "osc1Width", 15.0f }, { "osc1Level", 90.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", -5.0f },
            { "osc2Width", 32.0f }, { "osc2Level", 40.0f },
            { "cutoff", 3500.0f }, { "resonance", 30.0f }, { "filterEnvAmount", 2.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 200.0f }, { "filterSustain", 10.0f }, { "filterRelease", 180.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 300.0f }, { "ampSustain", 45.0f }, { "ampRelease", 200.0f },
            { "output", -10.8f }
        }, "Keys"),

        makeFactory (state, "Electric Keys", {
            { "osc1Wave", 1.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 5.0f }, { "osc2Level", 35.0f },
            { "cutoff", 4000.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 30.0f }, { "filterRelease", 700.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 900.0f }, { "ampSustain", 45.0f }, { "ampRelease", 800.0f },
            { "output", -3.3f }
        }, "Keys"),

        makeFactory (state, "Toy Piano", {
            { "osc1Wave", 0.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", -7.0f }, { "osc2Level", 40.0f },
            { "cutoff", 7000.0f }, { "resonance", 5.0f }, { "filterEnvAmount", 0.5f },
            { "filterAttack", 1.0f }, { "filterDecay", 300.0f }, { "filterSustain", 0.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 350.0f }, { "ampSustain", 15.0f }, { "ampRelease", 400.0f },
            { "output", 1.1f }
        }, "Keys"),

        makeFactory (state, "Music Box", {
            { "osc1Wave", 0.0f }, { "osc1Octave", 1.0f }, { "osc1Level", 70.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 2.0f }, { "osc2Tune", 2.0f }, { "osc2Level", 30.0f },
            { "cutoff", 10000.0f }, { "resonance", 3.0f }, { "filterEnvAmount", 0.3f },
            { "filterAttack", 1.0f }, { "filterDecay", 600.0f }, { "filterSustain", 0.0f }, { "filterRelease", 700.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 700.0f }, { "ampSustain", 0.0f }, { "ampRelease", 900.0f },
            { "output", 1.8f }
        }, "Keys"),

        //--- Pluck ----------------------------------------------------------------
        makeFactory (state, "Kalimba", {
            { "osc1Wave", 0.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 1.0f }, { "osc2Octave", 1.0f }, { "osc2Level", 30.0f },
            { "cutoff", 5000.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 250.0f }, { "filterSustain", 0.0f }, { "filterRelease", 200.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 350.0f }, { "ampSustain", 0.0f }, { "ampRelease", 350.0f },
            { "output", 0.5f }
        }, "Pluck"),

        makeFactory (state, "Marimba", {
            { "osc1Wave", 1.0f }, { "osc1Level", 90.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f }, { "osc2Level", 25.0f },
            { "cutoff", 3000.0f }, { "resonance", 8.0f }, { "filterEnvAmount", 1.5f },
            { "filterAttack", 1.0f }, { "filterDecay", 300.0f }, { "filterSustain", 0.0f }, { "filterRelease", 250.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 450.0f }, { "ampSustain", 0.0f }, { "ampRelease", 450.0f },
            { "output", 0.5f }
        }, "Pluck"),

        makeFactory (state, "Harp", {
            { "osc1Wave", 1.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 2.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 3.0f }, { "osc2Level", 25.0f },
            { "cutoff", 4000.0f }, { "resonance", 15.0f }, { "filterEnvAmount", 2.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 400.0f }, { "filterSustain", 0.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 600.0f }, { "ampSustain", 0.0f }, { "ampRelease", 600.0f },
            { "output", 2.9f }
        }, "Pluck"),

        makeFactory (state, "Muted Pluck", {
            { "osc1Wave", 3.0f }, { "osc1Width", 30.0f }, { "osc1Level", 85.0f },
            { "osc2Tune", -8.0f }, { "osc2Level", 30.0f },
            { "cutoff", 1200.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 2.5f },
            { "filterAttack", 1.0f }, { "filterDecay", 150.0f }, { "filterSustain", 0.0f }, { "filterRelease", 120.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 220.0f }, { "ampSustain", 0.0f }, { "ampRelease", 180.0f },
            { "output", -1.2f }
        }, "Pluck"),

        makeFactory (state, "Ping Pluck", {
            { "osc1Wave", 0.0f }, { "osc1Level", 75.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 12.0f }, { "osc2Level", 35.0f },
            { "cutoff", 9000.0f }, { "resonance", 8.0f }, { "filterEnvAmount", 1.2f },
            { "filterAttack", 1.0f }, { "filterDecay", 120.0f }, { "filterSustain", 0.0f }, { "filterRelease", 200.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 300.0f }, { "ampSustain", 0.0f }, { "ampRelease", 400.0f },
            { "output", 1.4f }
        }, "Pluck"),

        //--- Brass ----------------------------------------------------------------
        makeFactory (state, "Brass Stab", {
            { "osc1Level", 85.0f }, { "osc2Tune", 12.0f }, { "osc2Level", 60.0f },
            { "cutoff", 1800.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 2.2f },
            { "filterAttack", 20.0f }, { "filterDecay", 500.0f }, { "filterSustain", 40.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 20.0f }, { "ampDecay", 500.0f }, { "ampSustain", 60.0f }, { "ampRelease", 300.0f },
            { "output", -5.0f }
        }, "Brass"),

        makeFactory (state, "Horn Section", {
            { "osc1Level", 80.0f },
            { "osc2Wave", 3.0f }, { "osc2Width", 60.0f }, { "osc2Tune", -7.0f }, { "osc2Level", 50.0f },
            { "cutoff", 1400.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 2.0f },
            { "filterAttack", 80.0f }, { "filterDecay", 600.0f }, { "filterSustain", 50.0f }, { "filterRelease", 400.0f },
            { "ampAttack", 80.0f }, { "ampDecay", 600.0f }, { "ampSustain", 70.0f }, { "ampRelease", 400.0f },
            { "output", -6.0f }
        }, "Brass"),

        makeFactory (state, "Fanfare", {
            { "osc1Level", 90.0f },
            { "osc2Octave", 1.0f }, { "osc2Tune", 4.0f }, { "osc2Level", 50.0f },
            { "cutoff", 3000.0f }, { "resonance", 15.0f }, { "filterEnvAmount", 1.8f },
            { "filterAttack", 10.0f }, { "filterDecay", 400.0f }, { "filterSustain", 60.0f }, { "filterRelease", 350.0f },
            { "ampAttack", 10.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 350.0f },
            { "output", -5.0f }
        }, "Brass"),

        makeFactory (state, "Soft Brass", {
            { "osc1Level", 80.0f },
            { "osc2Wave", 1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 50.0f },
            { "cutoff", 1600.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 1.5f },
            { "filterAttack", 60.0f }, { "filterDecay", 700.0f }, { "filterSustain", 55.0f }, { "filterRelease", 500.0f },
            { "ampAttack", 60.0f }, { "ampDecay", 700.0f }, { "ampSustain", 65.0f }, { "ampRelease", 500.0f },
            { "output", -6.0f }
        }, "Brass"),

        //--- FX -------------------------------------------------------------------
        makeFactory (state, "Riser", {
            { "osc1Level", 80.0f }, { "osc2Tune", 25.0f }, { "osc2Level", 70.0f },
            { "noiseLevel", 8.0f },
            { "cutoff", 200.0f }, { "resonance", 30.0f }, { "filterEnvAmount", 4.5f },
            { "filterAttack", 2000.0f }, { "filterDecay", 4000.0f }, { "filterSustain", 100.0f }, { "filterRelease", 1000.0f },
            { "ampAttack", 1500.0f }, { "ampDecay", 2000.0f }, { "ampSustain", 100.0f }, { "ampRelease", 1500.0f },
            { "output", -8.0f }
        }, "FX"),

        makeFactory (state, "Siren", {
            { "osc1Wave", 0.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Width", 40.0f }, { "osc2Tune", 10.0f }, { "osc2Level", 40.0f },
            { "cutoff", 4000.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 20.0f }, { "filterDecay", 500.0f }, { "filterSustain", 80.0f }, { "filterRelease", 400.0f },
            { "ampAttack", 20.0f }, { "ampDecay", 500.0f }, { "ampSustain", 90.0f }, { "ampRelease", 400.0f },
            { "lfoWave", 1.0f }, { "lfoRate", 0.8f }, { "lfoToPitch", 6.0f }, { "output", -9.6f }
        }, "FX"),

        makeFactory (state, "Laser Zap", {
            { "osc1Octave", 1.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 20.0f },
            { "osc2Width", 35.0f }, { "osc2Level", 50.0f },
            { "cutoff", 2000.0f }, { "resonance", 55.0f }, { "filterEnvAmount", 4.5f },
            { "filterAttack", 1.0f }, { "filterDecay", 120.0f }, { "filterSustain", 0.0f }, { "filterRelease", 100.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 150.0f }, { "ampSustain", 0.0f }, { "ampRelease", 120.0f },
            { "output", -0.2f }
        }, "FX"),

        makeFactory (state, "Wind Noise", {
            { "osc1Level", 0.0f }, { "osc2Level", 0.0f }, { "noiseLevel", 100.0f },
            { "cutoff", 800.0f }, { "resonance", 30.0f }, { "filterEnvAmount", 1.5f },
            { "filterAttack", 1500.0f }, { "filterDecay", 2000.0f }, { "filterSustain", 80.0f }, { "filterRelease", 2500.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 90.0f }, { "ampRelease", 2500.0f },
            { "lfoRate", 0.18f }, { "lfoToCutoff", 1.0f }, { "output", -1.9f }
        }, "FX"),

        makeFactory (state, "Alarm", {
            { "osc1Wave", 3.0f }, { "osc1Width", 50.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 3.0f }, { "osc2Width", 25.0f }, { "osc2Tune", 8.0f }, { "osc2Level", 45.0f },
            { "cutoff", 5000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 100.0f }, { "filterSustain", 100.0f }, { "filterRelease", 100.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 100.0f }, { "ampSustain", 100.0f }, { "ampRelease", 100.0f },
            { "lfoWave", 3.0f }, { "lfoRate", 3.5f }, { "lfoToCutoff", 2.5f }, { "output", -13.2f }
        }, "FX"),

        makeFactory (state, "Impact Drop", {
            { "osc1Octave", -1.0f }, { "osc1Level", 90.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", -12.0f }, { "osc2Level", 70.0f },
            { "noiseLevel", 5.0f },
            { "cutoff", 3000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 5.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 0.0f }, { "filterRelease", 500.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 0.0f }, { "ampRelease", 1000.0f },
            { "lfoWave", 2.0f }, { "lfoRate", 0.4f }, { "lfoToPitch", -12.0f }, { "output", -4.0f }
        }, "FX"),

        makeFactory (state, "Noise Sweep", {
            { "osc1Level", 0.0f }, { "osc2Level", 0.0f }, { "noiseLevel", 100.0f },
            { "cutoff", 12000.0f }, { "resonance", 40.0f }, { "filterEnvAmount", -4.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 2200.0f }, { "filterSustain", 0.0f }, { "filterRelease", 1500.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 2500.0f }, { "ampSustain", 0.0f }, { "ampRelease", 1500.0f },
            { "output", 1.0f }
        }, "FX"),

        makeFactory (state, "Radio Static", {
            { "osc1Level", 0.0f }, { "osc2Level", 0.0f }, { "noiseLevel", 100.0f },
            { "cutoff", 1500.0f }, { "resonance", 60.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 100.0f }, { "filterSustain", 100.0f }, { "filterRelease", 100.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 100.0f }, { "ampSustain", 100.0f }, { "ampRelease", 100.0f },
            { "lfoWave", 3.0f }, { "lfoRate", 8.0f }, { "lfoToCutoff", 2.0f }, { "output", -7.5f }
        }, "FX"),

        //--- Sequence -------------------------------------------------------------
        makeFactory (state, "Pulse Sequence", {
            { "osc1Wave", 3.0f }, { "osc1Width", 20.0f }, { "osc1Level", 90.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 5.0f },
            { "osc2Width", 50.0f }, { "osc2Level", 30.0f },
            { "cutoff", 1800.0f }, { "resonance", 35.0f }, { "filterEnvAmount", 3.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 150.0f }, { "filterSustain", 0.0f }, { "filterRelease", 100.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 180.0f }, { "ampSustain", 0.0f }, { "ampRelease", 100.0f },
            { "output", -3.9f }
        }, "Sequence"),

        makeFactory (state, "Bubble Seq", {
            { "osc1Wave", 1.0f }, { "osc1Level", 85.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f }, { "osc2Level", 30.0f },
            { "cutoff", 1500.0f }, { "resonance", 50.0f }, { "filterEnvAmount", 4.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 100.0f }, { "filterSustain", 0.0f }, { "filterRelease", 80.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 150.0f }, { "ampSustain", 0.0f }, { "ampRelease", 120.0f },
            { "glide", 40.0f }, { "output", 0.5f }
        }, "Sequence"),

        //--- Step sequencer (v0.7) ------------------------------------------------
        // Notalar arp deseninin yerine calar; kok = tutulan en alcak nota.
        makeFactory (state, "Pulse Steps", {
            { "osc1Wave", 3.0f }, { "osc1Width", 22.0f }, { "osc1Level", 90.0f },
            { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f }, { "osc2Width", 42.0f },
            { "osc2Level", 25.0f },
            { "cutoff", 1600.0f }, { "resonance", 42.0f }, { "filterEnvAmount", 3.2f },
            { "filterAttack", 1.0f }, { "filterDecay", 150.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 90.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 170.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 90.0f },
            { "seqOn", 1.0f }, { "seqLength", 8.0f },
            { "seqNote1", 0.0f }, { "seqNote2", 0.0f }, { "seqNote3", 12.0f },
            { "seqNote4", 0.0f }, { "seqNote5", 7.0f }, { "seqNote6", 0.0f },
            { "seqNote7", 3.0f }, { "seqNote8", 10.0f },
            { "seqStepOn6", 0.0f },
            { "arpRate", 6.0f }, { "arpGate", 35.0f }, { "arpSwing", 0.0f },
            { "output", -1.5f }
        }, "Sequence"),

        makeFactory (state, "Octave Runner", {
            { "osc1Wave", 2.0f }, { "osc1Level", 82.0f },
            { "osc2Wave", 2.0f }, { "osc2Octave", 1.0f }, { "osc2Level", 30.0f },
            { "cutoff", 3200.0f }, { "resonance", 16.0f }, { "filterEnvAmount", 2.2f },
            { "filterAttack", 1.0f }, { "filterDecay", 220.0f }, { "filterSustain", 12.0f },
            { "filterRelease", 160.0f },
            { "ampAttack", 3.0f }, { "ampDecay", 240.0f }, { "ampSustain", 35.0f },
            { "ampRelease", 160.0f },
            { "seqOn", 1.0f }, { "seqLength", 8.0f },
            { "seqNote1", 0.0f }, { "seqNote2", 12.0f }, { "seqNote3", 0.0f },
            { "seqNote4", 12.0f }, { "seqNote5", 7.0f }, { "seqNote6", 12.0f },
            { "seqNote7", 0.0f }, { "seqNote8", 12.0f },
            { "arpRate", 4.0f }, { "arpGate", 55.0f },
            { "drift", 6.0f }, { "output", 2.0f }
        }, "Sequence"),

        makeFactory (state, "Seq Bass", {
            { "osc1Wave", 2.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 90.0f },
            { "osc2Wave", 2.0f }, { "osc2Octave", -1.0f }, { "osc2Tune", 4.0f },
            { "osc2Level", 30.0f }, { "subLevel", 25.0f },
            { "cutoff", 380.0f }, { "resonance", 26.0f }, { "filterEnvAmount", 2.6f },
            { "filterAttack", 1.0f }, { "filterDecay", 260.0f }, { "filterSustain", 8.0f },
            { "filterRelease", 180.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 350.0f }, { "ampSustain", 70.0f },
            { "ampRelease", 180.0f },
            { "glide", 22.0f }, { "voiceMode", 1.0f }, { "unisonCount", 1.0f },
            { "seqOn", 1.0f }, { "seqLength", 8.0f },
            { "seqNote1", 0.0f }, { "seqNote2", 0.0f }, { "seqNote3", 12.0f },
            { "seqNote4", 0.0f }, { "seqNote5", 7.0f }, { "seqNote6", 0.0f },
            { "seqNote7", -12.0f }, { "seqNote8", 0.0f },
            { "arpRate", 6.0f }, { "arpGate", 45.0f },
            { "output", -3.0f }
        }, "Sequence"),

        makeFactory (state, "Glass Steps", {
            { "osc1Wave", 0.0f }, { "osc1Level", 70.0f },
            { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 35.0f },
            { "cutoff", 4200.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 1.2f },
            { "filterAttack", 1.0f }, { "filterDecay", 600.0f }, { "filterSustain", 8.0f },
            { "filterRelease", 500.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 600.0f }, { "ampSustain", 8.0f },
            { "ampRelease", 500.0f },
            { "seqOn", 1.0f }, { "seqLength", 8.0f },
            { "seqNote1", 0.0f }, { "seqNote2", 7.0f }, { "seqNote3", 12.0f },
            { "seqNote4", 16.0f }, { "seqNote5", 12.0f }, { "seqNote6", 7.0f },
            { "seqNote7", 3.0f }, { "seqNote8", 7.0f },
            { "arpRate", 4.0f }, { "arpGate", 65.0f },
            { "drift", 4.0f }, { "output", 0.5f }
        }, "Sequence"),
        //--- Expanded: Analog Core ---------------------------------------------
        makeFactory (state, "Folded Saw", {
            { "osc1Wave", 2.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 19.0f },
            { "osc2Level", 45.0f }, { "osc3Wave", 2.0f }, { "osc3Tune", -7.0f }, { "osc3Level", 40.0f },
            { "cutoff", 3200.0f }, { "resonance", 32.0f }, { "filterEnvAmount", 2.0f }, { "filterAttack", 3.0f },
            { "filterDecay", 600.0f }, { "filterSustain", 50.0f }, { "filterRelease", 450.0f }, { "ampAttack", 10.0f },
            { "ampDecay", 700.0f }, { "ampSustain", 78.0f }, { "ampRelease", 600.0f }, { "output", -6.5f },
            { "syncOsc2", 1.0f }, { "filterDrive", 35.0f }, { "filterBOn", 1.0f }, { "filterBCutoff", 400.0f },
            { "filterBResonance", 12.0f }, { "filterBMode", 1.0f }, { "filterRouting", 1.0f }, { "lfo2Rate", 0.25f },
            { "mod1Source", 2.0f }, { "mod1Dest", 11.0f }, { "mod1Amount", 30.0f }
        }, "Analog Core"),
        makeFactory (state, "Parallel Universe", {
            { "osc1Wave", 2.0f }, { "osc1Level", 75.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 60.0f }, { "osc3Wave", 1.0f }, { "osc3Tune", 7.0f }, { "osc3Level", 40.0f },
            { "cutoff", 2600.0f }, { "resonance", 15.0f }, { "filterEnvAmount", 1.1f }, { "filterAttack", 3.0f },
            { "filterDecay", 600.0f }, { "filterSustain", 50.0f }, { "filterRelease", 450.0f }, { "ampAttack", 10.0f },
            { "ampDecay", 700.0f }, { "ampSustain", 78.0f }, { "ampRelease", 600.0f }, { "output", -4.7f },
            { "filterBOn", 1.0f }, { "filterBCutoff", 350.0f }, { "filterBResonance", 18.0f }, { "filterBMode", 1.0f },
            { "filterBEnvAmount", -0.4f }, { "filterRouting", 1.0f }, { "unisonCount", 1.0f }, { "unisonDetune", 10.0f },
            { "stereoSpread", 55.0f }, { "mod1Source", 1.0f }, { "mod1Dest", 10.0f }, { "mod1Amount", 25.0f }
        }, "Analog Core"),
        makeFactory (state, "Pulse Cascade", {
            { "osc1Wave", 3.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "osc3Wave", 3.0f }, { "osc3Tune", -12.0f }, { "osc3Level", 35.0f },
            { "cutoff", 3800.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 0.8f }, { "filterAttack", 3.0f },
            { "filterDecay", 600.0f }, { "filterSustain", 50.0f }, { "filterRelease", 450.0f }, { "ampAttack", 10.0f },
            { "ampDecay", 700.0f }, { "ampSustain", 78.0f }, { "ampRelease", 600.0f }, { "output", -9.1f },
            { "osc1Width", 22.0f }, { "osc2Width", 50.0f }, { "osc3Width", 65.0f }, { "lfo2Rate", 0.4f },
            { "mod1Source", 2.0f }, { "mod1Dest", 7.0f }, { "mod1Amount", 45.0f }, { "mod2Source", 2.0f },
            { "mod2Dest", 8.0f }, { "mod2Amount", -35.0f }
        }, "Analog Core"),
        makeFactory (state, "Subharmonic Engine", {
            { "osc1Wave", 2.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 50.0f }, { "cutoff", 800.0f },
            { "resonance", 18.0f }, { "filterEnvAmount", 1.8f }, { "filterAttack", 1.0f }, { "filterDecay", 300.0f },
            { "filterSustain", 10.0f }, { "filterRelease", 220.0f }, { "ampAttack", 3.0f }, { "ampDecay", 500.0f },
            { "ampSustain", 75.0f }, { "ampRelease", 250.0f }, { "output", -7.0f }, { "subLevel", 55.0f },
            { "subWave", 1.0f }, { "subOctave", 1.0f }, { "glide", 40.0f }, { "voiceMode", 1.0f }
        }, "Analog Core"),
        makeFactory (state, "Resonant Divide", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 45.0f }, { "osc3Wave", 2.0f }, { "osc3Tune", -7.0f }, { "osc3Level", 40.0f },
            { "cutoff", 1200.0f }, { "resonance", 48.0f }, { "filterEnvAmount", 1.0f }, { "filterAttack", 3.0f },
            { "filterDecay", 600.0f }, { "filterSustain", 50.0f }, { "filterRelease", 450.0f }, { "ampAttack", 10.0f },
            { "ampDecay", 700.0f }, { "ampSustain", 78.0f }, { "ampRelease", 600.0f }, { "output", -5.5f },
            { "osc2Width", 35.0f }, { "filterBOn", 1.0f }, { "filterBCutoff", 2400.0f }, { "filterBResonance", 38.0f },
            { "filterBMode", 2.0f }, { "filterBEnvAmount", 0.8f }, { "filterRouting", 1.0f }, { "lfoRate", 0.55f },
            { "lfoToCutoff", 0.8f }
        }, "Analog Core"),
        makeFactory (state, "Phase Drift", {
            { "osc1Wave", 2.0f }, { "osc1Level", 65.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 11.0f },
            { "osc2Level", 55.0f }, { "osc3Wave", 2.0f }, { "osc3Tune", -11.0f }, { "osc3Level", 45.0f },
            { "cutoff", 2800.0f }, { "resonance", 14.0f }, { "filterEnvAmount", 0.7f }, { "filterAttack", 3.0f },
            { "filterDecay", 600.0f }, { "filterSustain", 50.0f }, { "filterRelease", 450.0f }, { "ampAttack", 10.0f },
            { "ampDecay", 700.0f }, { "ampSustain", 78.0f }, { "ampRelease", 600.0f }, { "output", -7.5f },
            { "unisonCount", 3.0f }, { "unisonDetune", 26.0f }, { "drift", 50.0f }, { "stereoSpread", 70.0f },
            { "lfoRate", 0.18f }
        }, "Analog Core"),
        makeFactory (state, "Aftertouch Bloom", {
            { "osc1Wave", 1.0f }, { "osc1Level", 75.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 40.0f }, { "osc3Wave", 2.0f }, { "osc3Tune", -7.0f }, { "osc3Level", 40.0f },
            { "cutoff", 1500.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.0f }, { "filterAttack", 3.0f },
            { "filterDecay", 600.0f }, { "filterSustain", 50.0f }, { "filterRelease", 450.0f }, { "ampAttack", 400.0f },
            { "ampDecay", 1400.0f }, { "ampSustain", 78.0f }, { "ampRelease", 2200.0f }, { "output", -5.0f },
            { "filterBOn", 1.0f }, { "filterBCutoff", 3000.0f }, { "filterBResonance", 30.0f }, { "filterBMode", 2.0f },
            { "filterBEnvAmount", 0.6f }, { "filterRouting", 1.0f }, { "mod1Source", 8.0f }, { "mod1Dest", 10.0f },
            { "mod1Amount", 55.0f }, { "mod2Source", 8.0f }, { "mod2Dest", 14.0f }, { "mod2Amount", 40.0f },
            { "mod3Source", 5.0f }, { "mod3Dest", 11.0f }, { "mod3Amount", 35.0f }
        }, "Analog Core"),

        //--- Expanded: Classics ------------------------------------------------
        makeFactory (state, "Mono Mini", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", -7.0f },
            { "osc2Level", 50.0f }, { "cutoff", 1800.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 2.0f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -5.5f }, { "voiceMode", 2.0f }, { "glide", 60.0f }
        }, "Classics"),
        makeFactory (state, "String Machine", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 55.0f }, { "cutoff", 2400.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.45f }, { "lfoToCutoff", 0.4f }, { "output", -7.0f }, { "unisonCount", 1.0f },
            { "unisonDetune", 8.0f }, { "stereoSpread", 35.0f }
        }, "Classics"),
        makeFactory (state, "Organ Drawbar", {
            { "osc1Wave", 3.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 0.0f }, { "osc2Level", 40.0f }, { "cutoff", 5000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 0.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 3.0f }, { "ampDecay", 800.0f }, { "ampSustain", 45.0f },
            { "ampRelease", 300.0f }, { "output", -6.5f }, { "osc1Width", 50.0f }, { "osc3Wave", 0.0f },
            { "osc3Octave", 2.0f }, { "osc3Level", 30.0f }
        }, "Classics"),
        makeFactory (state, "Juno Breeze", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 55.0f }, { "cutoff", 2400.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.35f }, { "lfoToCutoff", 0.7f }, { "output", -8.9f }, { "osc2Width", 40.0f },
            { "unisonCount", 1.0f }, { "unisonDetune", 6.0f }
        }, "Classics"),

        //--- Expanded: Bass ----------------------------------------------------
        makeFactory (state, "808 Slide", {
            { "osc1Wave", 0.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 0.0f }, { "cutoff", 250.0f },
            { "resonance", 8.0f }, { "filterEnvAmount", 1.0f }, { "filterAttack", 1.0f }, { "filterDecay", 600.0f },
            { "filterSustain", 40.0f }, { "filterRelease", 220.0f }, { "ampAttack", 2.0f }, { "ampDecay", 1200.0f },
            { "ampSustain", 85.0f }, { "ampRelease", 400.0f }, { "output", -5.5f }, { "subLevel", 0.0f },
            { "glide", 120.0f }, { "voiceMode", 1.0f }
        }, "Bass"),
        makeFactory (state, "909 Sub", {
            { "osc1Wave", 0.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 0.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 20.0f }, { "cutoff", 180.0f },
            { "resonance", 6.0f }, { "filterEnvAmount", 1.2f }, { "filterAttack", 1.0f }, { "filterDecay", 250.0f },
            { "filterSustain", 15.0f }, { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 400.0f },
            { "ampSustain", 85.0f }, { "ampRelease", 200.0f }, { "output", -5.5f }, { "subLevel", 40.0f },
            { "subWave", 1.0f }, { "subOctave", 1.0f }
        }, "Bass"),
        makeFactory (state, "Acid Squelch", {
            { "osc1Wave", 3.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 0.0f }, { "cutoff", 260.0f },
            { "resonance", 65.0f }, { "filterEnvAmount", 4.2f }, { "filterAttack", 1.0f }, { "filterDecay", 180.0f },
            { "filterSustain", 0.0f }, { "filterRelease", 220.0f }, { "ampAttack", 3.0f }, { "ampDecay", 250.0f },
            { "ampSustain", 40.0f }, { "ampRelease", 250.0f }, { "output", -3.7f }, { "osc1Width", 28.0f },
            { "glide", 35.0f }, { "voiceMode", 1.0f }
        }, "Bass"),
        makeFactory (state, "Neuro Reese", {
            { "osc1Wave", 2.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", -22.0f }, { "osc2Level", 80.0f }, { "cutoff", 420.0f },
            { "resonance", 30.0f }, { "filterEnvAmount", 1.8f }, { "filterAttack", 1.0f }, { "filterDecay", 300.0f },
            { "filterSustain", 10.0f }, { "filterRelease", 220.0f }, { "ampAttack", 3.0f }, { "ampDecay", 500.0f },
            { "ampSustain", 75.0f }, { "ampRelease", 250.0f }, { "output", -6.4f }, { "ringMod", 12.0f },
            { "filterBOn", 1.0f }, { "filterBCutoff", 1300.0f }, { "filterBResonance", 40.0f }, { "filterBMode", 2.0f },
            { "filterBEnvAmount", 0.8f }, { "filterRouting", 1.0f }, { "lfo2Rate", 0.22f }, { "mod1Source", 2.0f },
            { "mod1Dest", 11.0f }, { "mod1Amount", 40.0f }
        }, "Bass"),
        makeFactory (state, "Dub Foundation", {
            { "osc1Wave", 0.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 0.0f }, { "cutoff", 120.0f },
            { "resonance", 10.0f }, { "filterEnvAmount", 0.8f }, { "filterAttack", 1.0f }, { "filterDecay", 400.0f },
            { "filterSustain", 50.0f }, { "filterRelease", 220.0f }, { "ampAttack", 8.0f }, { "ampDecay", 900.0f },
            { "ampSustain", 90.0f }, { "ampRelease", 500.0f }, { "output", -6.0f }, { "subLevel", 50.0f },
            { "subWave", 1.0f }, { "subOctave", 1.0f }
        }, "Bass"),
        makeFactory (state, "Funk Finger", {
            { "osc1Wave", 2.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 3.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 12.0f }, { "osc2Level", 50.0f }, { "cutoff", 550.0f },
            { "resonance", 24.0f }, { "filterEnvAmount", 2.8f }, { "filterAttack", 1.0f }, { "filterDecay", 150.0f },
            { "filterSustain", 0.0f }, { "filterRelease", 220.0f }, { "ampAttack", 3.0f }, { "ampDecay", 300.0f },
            { "ampSustain", 55.0f }, { "ampRelease", 250.0f }, { "output", -6.5f }, { "osc2Width", 35.0f }
        }, "Bass"),
        makeFactory (state, "Industrial Pulse", {
            { "osc1Wave", 3.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", -7.0f }, { "osc2Level", 55.0f }, { "cutoff", 700.0f },
            { "resonance", 35.0f }, { "filterEnvAmount", 2.0f }, { "filterAttack", 1.0f }, { "filterDecay", 300.0f },
            { "filterSustain", 10.0f }, { "filterRelease", 220.0f }, { "ampAttack", 3.0f }, { "ampDecay", 500.0f },
            { "ampSustain", 75.0f }, { "ampRelease", 250.0f }, { "output", -8.4f }, { "osc1Width", 30.0f },
            { "noiseLevel", 8.0f }, { "filterDrive", 60.0f }, { "ringMod", 30.0f }
        }, "Bass"),
        makeFactory (state, "Sync Bass", {
            { "osc1Wave", 2.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 19.0f }, { "osc2Level", 45.0f }, { "cutoff", 500.0f },
            { "resonance", 30.0f }, { "filterEnvAmount", 2.5f }, { "filterAttack", 1.0f }, { "filterDecay", 240.0f },
            { "filterSustain", 10.0f }, { "filterRelease", 220.0f }, { "ampAttack", 3.0f }, { "ampDecay", 500.0f },
            { "ampSustain", 75.0f }, { "ampRelease", 250.0f }, { "output", -7.0f }, { "syncOsc2", 1.0f }
        }, "Bass"),
        makeFactory (state, "Mono Rubber", {
            { "osc1Wave", 3.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 0.0f }, { "cutoff", 350.0f },
            { "resonance", 38.0f }, { "filterEnvAmount", 3.0f }, { "filterAttack", 1.0f }, { "filterDecay", 260.0f },
            { "filterSustain", 5.0f }, { "filterRelease", 220.0f }, { "ampAttack", 3.0f }, { "ampDecay", 350.0f },
            { "ampSustain", 65.0f }, { "ampRelease", 250.0f }, { "output", -6.5f }, { "osc1Width", 30.0f },
            { "glide", 25.0f }, { "voiceMode", 1.0f }
        }, "Bass"),
        makeFactory (state, "Sub Pluck", {
            { "osc1Wave", 0.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 0.0f }, { "cutoff", 300.0f },
            { "resonance", 12.0f }, { "filterEnvAmount", 1.5f }, { "filterAttack", 1.0f }, { "filterDecay", 150.0f },
            { "filterSustain", 0.0f }, { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 220.0f },
            { "ampSustain", 0.0f }, { "ampRelease", 180.0f }, { "output", -2.3f }, { "subLevel", 45.0f },
            { "subWave", 1.0f }, { "subOctave", 1.0f }
        }, "Bass"),

        //--- Expanded: Lead ----------------------------------------------------
        makeFactory (state, "Hyper Saw", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 50.0f }, { "cutoff", 6000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.3f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -7.0f }, { "osc3Wave", 2.0f }, { "osc3Tune", -7.0f }, { "osc3Level", 35.0f },
            { "unisonCount", 3.0f }, { "unisonDetune", 30.0f }, { "stereoSpread", 60.0f }
        }, "Lead"),
        makeFactory (state, "Retro Sync", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 24.0f },
            { "osc2Level", 50.0f }, { "cutoff", 3200.0f }, { "resonance", 28.0f }, { "filterEnvAmount", 2.5f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -7.4f }, { "syncOsc2", 1.0f }
        }, "Lead"),
        makeFactory (state, "Chip Lead", {
            { "osc1Wave", 3.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 40.0f }, { "cutoff", 7000.0f }, { "resonance", 15.0f }, { "filterEnvAmount", 0.8f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 220.0f }, { "ampSustain", 65.0f }, { "ampRelease", 300.0f },
            { "output", -8.0f }, { "osc1Width", 25.0f }, { "osc2Width", 50.0f }
        }, "Lead"),
        makeFactory (state, "Formant Cry", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 1200.0f }, { "resonance", 55.0f }, { "filterEnvAmount", 1.3f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -4.8f }, { "osc1Width", 35.0f }, { "filterMode", 2.0f }, { "filterBOn", 1.0f },
            { "filterBCutoff", 2200.0f }, { "filterBResonance", 45.0f }, { "filterBMode", 2.0f }, { "filterBEnvAmount", 0.6f },
            { "filterRouting", 1.0f }, { "lfo2Rate", 0.35f }, { "mod1Source", 2.0f }, { "mod1Dest", 10.0f },
            { "mod1Amount", 40.0f }
        }, "Lead"),
        makeFactory (state, "Vocal Lead", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 50.0f }, { "cutoff", 800.0f }, { "resonance", 48.0f }, { "filterEnvAmount", 1.3f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -4.0f }, { "osc2Width", 45.0f }, { "filterMode", 2.0f }, { "filterBOn", 1.0f },
            { "filterBCutoff", 1600.0f }, { "filterBResonance", 42.0f }, { "filterBMode", 2.0f }, { "filterBEnvAmount", 0.8f },
            { "filterRouting", 1.0f }, { "lfo2Rate", 0.35f }, { "mod1Source", 2.0f }, { "mod1Dest", 10.0f },
            { "mod1Amount", 40.0f }
        }, "Lead"),
        makeFactory (state, "Acid Scream", {
            { "osc1Wave", 3.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 20.0f }, { "cutoff", 320.0f }, { "resonance", 68.0f }, { "filterEnvAmount", 4.5f },
            { "filterAttack", 2.0f }, { "filterDecay", 200.0f }, { "filterSustain", 10.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 250.0f }, { "ampSustain", 65.0f }, { "ampRelease", 300.0f },
            { "output", -8.0f }, { "osc1Width", 35.0f }
        }, "Lead"),
        makeFactory (state, "Trance Gate", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 50.0f }, { "cutoff", 5000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.3f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -6.5f }, { "unisonCount", 2.0f }, { "unisonDetune", 18.0f }, { "lfoWave", 4.0f },
            { "lfoRate", 8.0f }, { "mod1Source", 1.0f }, { "mod1Dest", 15.0f }, { "mod1Amount", -55.0f }
        }, "Lead"),
        makeFactory (state, "Soft Solo", {
            { "osc1Wave", 1.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 35.0f }, { "cutoff", 3500.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 1.3f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 30.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -7.0f }, { "glide", 150.0f }
        }, "Lead"),
        makeFactory (state, "Laser Lead", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 35.0f }, { "cutoff", 6000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.3f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -8.0f }, { "osc1Width", 20.0f }, { "osc2Width", 50.0f }, { "lfoWave", 5.0f },
            { "lfoRate", 9.0f }, { "lfoToPitch", 1.5f }
        }, "Lead"),
        makeFactory (state, "Mono Whistle", {
            { "osc1Wave", 0.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 30.0f }, { "cutoff", 8000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.3f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 400.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -7.0f }, { "glide", 180.0f }, { "lfoRate", 5.5f }, { "lfoToPitch", 0.25f },
            { "voiceMode", 1.0f }
        }, "Lead"),

        //--- Expanded: Pad -----------------------------------------------------
        makeFactory (state, "Nebula Pad", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 50.0f }, { "cutoff", 900.0f }, { "resonance", 18.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.3f }, { "lfoToCutoff", 0.4f }, { "output", -7.0f }, { "osc1Octave", -1.0f },
            { "drift", 30.0f }
        }, "Pad"),
        makeFactory (state, "Frozen Choir", {
            { "osc1Wave", 0.0f }, { "osc1Level", 75.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 50.0f }, { "cutoff", 2500.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.3f }, { "lfoToCutoff", 0.4f }, { "output", -6.5f }, { "noiseLevel", 2.0f }
        }, "Pad"),
        makeFactory (state, "Warm Horizon", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 55.0f }, { "cutoff", 1800.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.3f }, { "lfoToCutoff", 0.4f }, { "output", -7.0f }, { "unisonCount", 1.0f },
            { "unisonDetune", 6.0f }
        }, "Pad"),
        makeFactory (state, "Cosmic Drift", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "cutoff", 2400.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.3f }, { "lfoToCutoff", 0.4f }, { "output", -8.0f }, { "osc3Wave", 1.0f },
            { "osc3Tune", -12.0f }, { "osc3Level", 40.0f }, { "unisonCount", 2.0f }, { "unisonDetune", 20.0f },
            { "stereoSpread", 70.0f }, { "lfo2Rate", 0.12f }, { "mod1Source", 2.0f }, { "mod1Dest", 10.0f },
            { "mod1Amount", 30.0f }, { "mod2Source", 2.0f }, { "mod2Dest", 14.0f }, { "mod2Amount", 35.0f }
        }, "Pad"),
        makeFactory (state, "Breathing Pad", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "cutoff", 2400.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.3f }, { "lfoToCutoff", 0.4f }, { "output", -7.7f }, { "lfo2Rate", 0.15f },
            { "lfo2Polarity", 1.0f }, { "mod1Source", 2.0f }, { "mod1Dest", 15.0f }, { "mod1Amount", 35.0f }
        }, "Pad"),
        makeFactory (state, "Glass Cathedral", {
            { "osc1Wave", 0.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 45.0f }, { "cutoff", 8000.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.25f }, { "lfoToCutoff", 0.4f }, { "output", -5.5f }, { "filterBOn", 1.0f },
            { "filterBCutoff", 900.0f }, { "filterBResonance", 10.0f }, { "filterBMode", 1.0f }, { "filterRouting", 1.0f }
        }, "Pad"),
        makeFactory (state, "Muted Tape Pad", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 50.0f }, { "cutoff", 650.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.3f }, { "lfoToCutoff", 0.4f }, { "output", -6.0f }, { "filterDrive", 20.0f },
            { "noiseLevel", 2.0f }, { "drift", 40.0f }
        }, "Pad"),
        makeFactory (state, "Deep Space", {
            { "osc1Wave", 0.0f }, { "osc1Level", 75.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "cutoff", 500.0f }, { "resonance", 14.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.3f }, { "lfoToCutoff", 0.4f }, { "output", -7.1f }, { "osc1Octave", -1.0f },
            { "subLevel", 30.0f }, { "subWave", 1.0f }, { "subOctave", 1.0f }, { "noiseLevel", 4.0f }
        }, "Pad"),
        makeFactory (state, "Vapor Pad", {
            { "osc1Wave", 1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 2200.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.4f }, { "lfoToCutoff", 0.4f }, { "output", -6.5f }, { "unisonCount", 1.0f },
            { "unisonDetune", 8.0f }
        }, "Pad"),
        makeFactory (state, "Polar Night", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 50.0f }, { "cutoff", 1400.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 1200.0f }, { "filterDecay", 1800.0f }, { "filterSustain", 65.0f }, { "filterRelease", 2800.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 82.0f }, { "ampRelease", 3000.0f },
            { "lfoRate", 0.3f }, { "lfoToCutoff", 0.4f }, { "output", -6.5f }, { "osc1Octave", -1.0f },
            { "osc2Width", 30.0f }, { "filterBOn", 1.0f }, { "filterBCutoff", 1200.0f }, { "filterBResonance", 20.0f },
            { "filterBMode", 1.0f }, { "filterRouting", 1.0f }
        }, "Pad"),

        //--- Expanded: Keys ----------------------------------------------------
        makeFactory (state, "Wurly Keys", {
            { "osc1Wave", 1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 40.0f }, { "cutoff", 3000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 1.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 2.0f }, { "ampDecay", 800.0f }, { "ampSustain", 45.0f },
            { "ampRelease", 800.0f }, { "output", -5.5f }, { "lfoRate", 5.0f }, { "mod1Source", 1.0f },
            { "mod1Dest", 15.0f }, { "mod1Amount", 18.0f }
        }, "Keys"),
        makeFactory (state, "FM Piano", {
            { "osc1Wave", 0.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 40.0f }, { "cutoff", 5000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 1.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 2.0f }, { "ampDecay", 800.0f }, { "ampSustain", 45.0f },
            { "ampRelease", 800.0f }, { "output", -5.5f }, { "ringMod", 35.0f }
        }, "Keys"),
        makeFactory (state, "Clavinet Funk", {
            { "osc1Wave", 3.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 40.0f }, { "cutoff", 2500.0f }, { "resonance", 28.0f },
            { "filterEnvAmount", 2.0f }, { "filterAttack", 1.0f }, { "filterDecay", 200.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 2.0f }, { "ampDecay", 250.0f }, { "ampSustain", 25.0f },
            { "ampRelease", 800.0f }, { "output", -6.0f }, { "osc1Width", 15.0f }, { "osc2Width", 30.0f }
        }, "Keys"),
        makeFactory (state, "Cathedral Organ", {
            { "osc1Wave", 0.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 0.0f }, { "osc2Level", 40.0f }, { "cutoff", 6000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 0.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 30.0f }, { "ampDecay", 800.0f }, { "ampSustain", 95.0f },
            { "ampRelease", 500.0f }, { "output", -7.7f }, { "osc3Wave", 0.0f }, { "osc3Octave", 2.0f },
            { "osc3Level", 35.0f }
        }, "Keys"),
        makeFactory (state, "Celesta", {
            { "osc1Wave", 0.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 2.0f },
            { "osc2Tune", 0.0f }, { "osc2Level", 40.0f }, { "cutoff", 9000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 1.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 2.0f }, { "ampDecay", 500.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 800.0f }, { "output", 0.5f }
        }, "Keys"),
        makeFactory (state, "Vibraphone", {
            { "osc1Wave", 0.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 40.0f }, { "cutoff", 4000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 1.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 2.0f }, { "ampDecay", 1400.0f }, { "ampSustain", 15.0f },
            { "ampRelease", 800.0f }, { "output", -4.0f }, { "lfoRate", 4.5f }, { "mod1Source", 1.0f },
            { "mod1Dest", 15.0f }, { "mod1Amount", 20.0f }
        }, "Keys"),
        makeFactory (state, "Tack Piano", {
            { "osc1Wave", 3.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 40.0f }, { "cutoff", 6000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 1.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 2.0f }, { "ampDecay", 500.0f }, { "ampSustain", 5.0f },
            { "ampRelease", 800.0f }, { "output", -5.0f }, { "osc1Width", 20.0f }, { "filterDrive", 20.0f }
        }, "Keys"),
        makeFactory (state, "Harmonium", {
            { "osc1Wave", 2.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 1.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 40.0f }, { "cutoff", 2600.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 1.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 80.0f }, { "ampDecay", 800.0f }, { "ampSustain", 90.0f },
            { "ampRelease", 800.0f }, { "output", -6.0f }
        }, "Keys"),
        makeFactory (state, "Mallet Keys", {
            { "osc1Wave", 1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 40.0f }, { "cutoff", 6000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 1.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 2.0f }, { "ampDecay", 450.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 800.0f }, { "output", 0.5f }
        }, "Keys"),

        //--- Expanded: Pluck ---------------------------------------------------
        makeFactory (state, "Nylon Pluck", {
            { "osc1Wave", 1.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 30.0f }, { "cutoff", 2500.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 3.0f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 380.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f }, { "output", 1.0f }
        }, "Pluck"),
        makeFactory (state, "Steel String", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 30.0f }, { "cutoff", 6000.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 2.5f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 380.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f }, { "output", 0.5f }
        }, "Pluck"),
        makeFactory (state, "Koto", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 30.0f }, { "cutoff", 3000.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 2.2f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 450.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f }, { "output", -0.3f }, { "osc1Width", 25.0f }
        }, "Pluck"),
        makeFactory (state, "Banjo", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 30.0f }, { "cutoff", 7000.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 2.8f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 180.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f }, { "output", 0.5f }, { "osc2Width", 30.0f }, { "ringMod", 15.0f }
        }, "Pluck"),
        makeFactory (state, "Wood Tap", {
            { "osc1Wave", 1.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 30.0f }, { "cutoff", 1800.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 2.5f }, { "filterAttack", 1.0f }, { "filterDecay", 500.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 700.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f }, { "output", 1.5f }, { "noiseLevel", 25.0f }
        }, "Pluck"),
        makeFactory (state, "Bass Pluck", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Octave", -1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 30.0f }, { "cutoff", 700.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 3.0f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 380.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f }, { "output", 0.5f }, { "osc1Octave", -1.0f }
        }, "Pluck"),
        makeFactory (state, "Ice Drop", {
            { "osc1Wave", 0.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 30.0f }, { "cutoff", 9000.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 2.5f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 380.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f }, { "output", 1.5f }, { "lfoWave", 5.0f }, { "lfoRate", 7.0f },
            { "lfoToPitch", 1.5f }
        }, "Pluck"),

        //--- Expanded: Brass ---------------------------------------------------
        makeFactory (state, "French Horn", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "cutoff", 1200.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.8f },
            { "filterAttack", 70.0f }, { "filterDecay", 500.0f }, { "filterSustain", 50.0f }, { "filterRelease", 350.0f },
            { "ampAttack", 70.0f }, { "ampDecay", 500.0f }, { "ampSustain", 70.0f }, { "ampRelease", 350.0f },
            { "output", -6.0f }
        }, "Brass"),
        makeFactory (state, "Trumpet Solo", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 55.0f }, { "cutoff", 2500.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 2.5f },
            { "filterAttack", 15.0f }, { "filterDecay", 500.0f }, { "filterSustain", 50.0f }, { "filterRelease", 350.0f },
            { "ampAttack", 15.0f }, { "ampDecay", 500.0f }, { "ampSustain", 70.0f }, { "ampRelease", 350.0f },
            { "output", -6.0f }
        }, "Brass"),
        makeFactory (state, "Trombone", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 55.0f }, { "cutoff", 900.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 2.2f },
            { "filterAttack", 40.0f }, { "filterDecay", 500.0f }, { "filterSustain", 50.0f }, { "filterRelease", 350.0f },
            { "ampAttack", 40.0f }, { "ampDecay", 500.0f }, { "ampSustain", 70.0f }, { "ampRelease", 350.0f },
            { "output", -6.5f }, { "osc1Octave", -1.0f }, { "osc2Width", 35.0f }
        }, "Brass"),
        makeFactory (state, "Muted Trumpet", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 55.0f }, { "cutoff", 1800.0f }, { "resonance", 35.0f }, { "filterEnvAmount", 2.0f },
            { "filterAttack", 30.0f }, { "filterDecay", 500.0f }, { "filterSustain", 50.0f }, { "filterRelease", 350.0f },
            { "ampAttack", 30.0f }, { "ampDecay", 500.0f }, { "ampSustain", 70.0f }, { "ampRelease", 350.0f },
            { "output", -1.7f }, { "osc1Width", 35.0f }, { "filterMode", 2.0f }
        }, "Brass"),
        makeFactory (state, "Synth Horn", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "cutoff", 1500.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 2.5f },
            { "filterAttack", 25.0f }, { "filterDecay", 500.0f }, { "filterSustain", 50.0f }, { "filterRelease", 350.0f },
            { "ampAttack", 25.0f }, { "ampDecay", 500.0f }, { "ampSustain", 70.0f }, { "ampRelease", 350.0f },
            { "output", -8.2f }, { "osc2Width", 40.0f }
        }, "Brass"),

        //--- Expanded: FX ------------------------------------------------------
        makeFactory (state, "Alien Chatter", {
            { "osc1Wave", 3.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 2500.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 10.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 800.0f },
            { "output", -7.0f }, { "osc1Width", 20.0f }, { "osc2Width", 40.0f }, { "ringMod", 40.0f },
            { "lfoWave", 5.0f }, { "lfoRate", 6.0f }, { "lfoToPitch", 2.5f }
        }, "FX"),
        makeFactory (state, "Black Hole", {
            { "osc1Wave", 0.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 300.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 2000.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 800.0f },
            { "output", -6.0f }, { "osc1Octave", -1.0f }, { "noiseLevel", 10.0f }, { "lfoRate", 0.1f },
            { "lfoToPitch", -2.0f }
        }, "FX"),
        makeFactory (state, "Data Stream", {
            { "osc1Wave", 3.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 45.0f }, { "cutoff", 3000.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 10.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 800.0f },
            { "output", -6.5f }, { "osc1Width", 10.0f }, { "osc2Width", 50.0f }, { "lfoWave", 5.0f },
            { "lfoRate", 12.0f }, { "mod1Source", 1.0f }, { "mod1Dest", 10.0f }, { "mod1Amount", 45.0f }
        }, "FX"),
        makeFactory (state, "Ghost Choir", {
            { "osc1Wave", 0.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 1200.0f }, { "resonance", 40.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 10.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 800.0f },
            { "output", 3.9f }, { "noiseLevel", 6.0f }, { "filterMode", 2.0f }, { "lfo2Rate", 0.15f },
            { "mod1Source", 2.0f }, { "mod1Dest", 10.0f }, { "mod1Amount", 30.0f }
        }, "FX"),
        makeFactory (state, "Malfunction", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 1800.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 10.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 800.0f },
            { "output", -7.0f }, { "ringMod", 60.0f }, { "lfoWave", 5.0f }, { "lfoRate", 8.0f },
            { "lfoToPitch", 4.0f }
        }, "FX"),
        makeFactory (state, "Rotor Wash", {
            { "osc1Wave", 2.0f }, { "osc1Level", 0.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 800.0f }, { "resonance", 50.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 10.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 800.0f },
            { "output", -0.6f }, { "noiseLevel", 100.0f }, { "filterMode", 2.0f }, { "lfo2Rate", 0.25f },
            { "mod1Source", 2.0f }, { "mod1Dest", 14.0f }, { "mod1Amount", 60.0f }
        }, "FX"),
        makeFactory (state, "Sub Drop", {
            { "osc1Wave", 0.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 400.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 1.0f }, { "ampDecay", 1200.0f }, { "ampSustain", 0.0f }, { "ampRelease", 800.0f },
            { "output", -4.0f }, { "osc1Octave", -1.0f }, { "lfoWave", 3.0f }, { "lfoRate", 0.5f },
            { "lfoToPitch", -12.0f }
        }, "FX"),
        makeFactory (state, "White Out", {
            { "osc1Wave", 2.0f }, { "osc1Level", 0.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 3000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 1000.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 800.0f },
            { "output", -5.4f }, { "noiseLevel", 100.0f }, { "filterMode", 1.0f }
        }, "FX"),
        makeFactory (state, "Glitch Burst", {
            { "osc1Wave", 3.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 2500.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 10.0f }, { "ampDecay", 180.0f }, { "ampSustain", 0.0f }, { "ampRelease", 800.0f },
            { "output", -3.0f }, { "osc1Width", 5.0f }, { "noiseLevel", 40.0f }, { "lfoWave", 5.0f },
            { "lfoRate", 14.0f }, { "lfoToCutoff", 2.5f }
        }, "FX"),
        makeFactory (state, "Deep Rumble", {
            { "osc1Wave", 0.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 150.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 500.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 800.0f },
            { "output", -5.1f }, { "osc1Octave", -2.0f }, { "noiseLevel", 15.0f }
        }, "FX"),

        //--- Expanded: Sequence ------------------------------------------------
        makeFactory (state, "Acid Line", {
            { "osc1Wave", 3.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 300.0f }, { "resonance", 65.0f }, { "filterEnvAmount", 4.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 220.0f }, { "ampSustain", 20.0f }, { "ampRelease", 160.0f },
            { "seqOn", 1.0f }, { "seqLength", 8.0f }, { "arpRate", 6.0f }, { "arpGate", 45.0f },
            { "output", 1.6f }, { "osc1Width", 28.0f }, { "seqNote1", 0.0f }, { "seqNote2", 0.0f },
            { "seqNote3", 12.0f }, { "seqNote4", 0.0f }, { "seqNote5", 7.0f }, { "seqNote6", 0.0f },
            { "seqNote7", 3.0f }, { "seqNote8", 10.0f }
        }, "Sequence"),
        makeFactory (state, "Pixel Arp", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 30.0f }, { "cutoff", 4000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 200.0f }, { "ampSustain", 10.0f }, { "ampRelease", 160.0f },
            { "seqOn", 0.0f }, { "seqLength", 8.0f }, { "arpRate", 6.0f }, { "arpGate", 35.0f },
            { "output", 2.0f }, { "arpOn", 1.0f }, { "osc1Width", 25.0f }, { "osc2Width", 50.0f },
            { "arpMode", 0.0f }, { "arpOctaves", 1.0f }
        }, "Sequence"),
        makeFactory (state, "Dream Arp", {
            { "osc1Wave", 1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 35.0f }, { "cutoff", 3500.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.8f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 10.0f }, { "ampDecay", 700.0f }, { "ampSustain", 30.0f }, { "ampRelease", 160.0f },
            { "seqOn", 0.0f }, { "seqLength", 8.0f }, { "arpRate", 4.0f }, { "arpGate", 70.0f },
            { "output", 1.5f }, { "arpOn", 1.0f }, { "arpMode", 2.0f }, { "arpOctaves", 1.0f }
        }, "Sequence"),
        makeFactory (state, "Chrome Arp", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 5000.0f }, { "resonance", 30.0f }, { "filterEnvAmount", 2.5f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 220.0f }, { "ampSustain", 20.0f }, { "ampRelease", 160.0f },
            { "seqOn", 0.0f }, { "seqLength", 8.0f }, { "arpRate", 7.0f }, { "arpGate", 40.0f },
            { "output", 1.0f }, { "arpOn", 1.0f }, { "unisonCount", 1.0f }, { "unisonDetune", 8.0f },
            { "arpMode", 0.0f }, { "arpOctaves", 2.0f }
        }, "Sequence"),
        makeFactory (state, "Bassline 303", {
            { "osc1Wave", 2.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 350.0f }, { "resonance", 58.0f }, { "filterEnvAmount", 3.8f },
            { "filterAttack", 1.0f }, { "filterDecay", 160.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 200.0f }, { "ampSustain", 10.0f }, { "ampRelease", 160.0f },
            { "seqOn", 1.0f }, { "seqLength", 8.0f }, { "arpRate", 6.0f }, { "arpGate", 45.0f },
            { "output", 2.5f }, { "osc1Octave", -1.0f }, { "seqNote1", 0.0f }, { "seqNote2", 0.0f },
            { "seqNote3", 0.0f }, { "seqNote4", 7.0f }, { "seqNote5", 0.0f }, { "seqNote6", 0.0f },
            { "seqNote7", 10.0f }, { "seqNote8", 0.0f }
        }, "Sequence"),
        makeFactory (state, "Octal Arp", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 40.0f }, { "cutoff", 4500.0f }, { "resonance", 30.0f }, { "filterEnvAmount", 2.5f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 220.0f }, { "ampSustain", 20.0f }, { "ampRelease", 160.0f },
            { "seqOn", 0.0f }, { "seqLength", 8.0f }, { "arpRate", 6.0f }, { "arpGate", 30.0f },
            { "output", 1.5f }, { "arpOn", 1.0f }, { "arpMode", 2.0f }, { "arpOctaves", 3.0f }
        }, "Sequence"),
        makeFactory (state, "Swing Steps", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 30.0f }, { "cutoff", 2500.0f }, { "resonance", 28.0f }, { "filterEnvAmount", 2.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 220.0f }, { "ampSustain", 20.0f }, { "ampRelease", 160.0f },
            { "seqOn", 1.0f }, { "seqLength", 8.0f }, { "arpRate", 6.0f }, { "arpGate", 45.0f },
            { "output", 1.6f }, { "osc1Width", 35.0f }, { "osc2Width", 45.0f }, { "arpSwing", 55.0f },
            { "seqNote1", 0.0f }, { "seqNote2", 7.0f }, { "seqNote3", 0.0f }, { "seqNote4", 10.0f },
            { "seqNote5", 3.0f }, { "seqNote6", 7.0f }, { "seqNote7", 0.0f }, { "seqNote8", 12.0f }
        }, "Sequence"),
        makeFactory (state, "Random Walk Arp", {
            { "osc1Wave", 1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 30.0f }, { "cutoff", 3000.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 1.5f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 220.0f }, { "ampSustain", 20.0f }, { "ampRelease", 160.0f },
            { "seqOn", 0.0f }, { "seqLength", 8.0f }, { "arpRate", 5.0f }, { "arpGate", 50.0f },
            { "output", 3.0f }, { "arpOn", 1.0f }, { "osc2Width", 60.0f }, { "arpMode", 4.0f },
            { "arpOctaves", 2.0f }
        }, "Sequence"),

        //--- Expanded: Analog Core ---------------------------------------------
        makeFactory (state, "Ring Bell", {
            { "osc1Wave", 0.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", 19.0f },
            { "osc2Level", 60.0f }, { "osc3Wave", 2.0f }, { "osc3Tune", -7.0f }, { "osc3Level", 0.0f },
            { "cutoff", 7000.0f }, { "resonance", 8.0f }, { "filterEnvAmount", 0.4f }, { "filterAttack", 1.0f },
            { "filterDecay", 900.0f }, { "filterSustain", 0.0f }, { "filterRelease", 700.0f }, { "ampAttack", 1.0f },
            { "ampDecay", 1500.0f }, { "ampSustain", 0.0f }, { "ampRelease", 1200.0f }, { "output", -4.0f },
            { "ringMod", 65.0f }
        }, "Analog Core"),
        makeFactory (state, "Sync Sweep", {
            { "osc1Wave", 2.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 24.0f },
            { "osc2Level", 60.0f }, { "osc3Wave", 2.0f }, { "osc3Tune", -7.0f }, { "osc3Level", 40.0f },
            { "cutoff", 900.0f }, { "resonance", 40.0f }, { "filterEnvAmount", 3.2f }, { "filterAttack", 800.0f },
            { "filterDecay", 2500.0f }, { "filterSustain", 20.0f }, { "filterRelease", 1500.0f }, { "ampAttack", 20.0f },
            { "ampDecay", 2000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 1500.0f }, { "output", -9.5f },
            { "syncOsc2", 1.0f }, { "lfo2Rate", 0.18f }, { "mod1Source", 2.0f }, { "mod1Dest", 10.0f },
            { "mod1Amount", 45.0f }
        }, "Analog Core"),
        makeFactory (state, "PWM Choir", {
            { "osc1Wave", 3.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", -7.0f },
            { "osc2Level", 60.0f }, { "osc3Wave", 3.0f }, { "osc3Tune", 7.0f }, { "osc3Level", 35.0f },
            { "cutoff", 2200.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.5f }, { "filterAttack", 900.0f },
            { "filterDecay", 1800.0f }, { "filterSustain", 70.0f }, { "filterRelease", 2200.0f }, { "ampAttack", 700.0f },
            { "ampDecay", 1800.0f }, { "ampSustain", 85.0f }, { "ampRelease", 2500.0f }, { "output", -10.0f },
            { "osc1Width", 45.0f }, { "osc2Width", 55.0f }, { "osc3Width", 35.0f }, { "lfo2Rate", 0.12f },
            { "mod1Source", 2.0f }, { "mod1Dest", 7.0f }, { "mod1Amount", 35.0f }, { "mod2Source", 2.0f },
            { "mod2Dest", 8.0f }, { "mod2Amount", -25.0f }, { "unisonCount", 2.0f }, { "unisonDetune", 18.0f },
            { "stereoSpread", 65.0f }
        }, "Analog Core"),
        makeFactory (state, "Sub Harmonic", {
            { "osc1Wave", 2.0f }, { "osc1Level", 75.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 55.0f }, { "osc3Wave", 2.0f }, { "osc3Tune", -7.0f }, { "osc3Level", 0.0f },
            { "cutoff", 500.0f }, { "resonance", 25.0f }, { "filterEnvAmount", 1.8f }, { "filterAttack", 5.0f },
            { "filterDecay", 700.0f }, { "filterSustain", 30.0f }, { "filterRelease", 500.0f }, { "ampAttack", 5.0f },
            { "ampDecay", 800.0f }, { "ampSustain", 80.0f }, { "ampRelease", 600.0f }, { "output", -6.0f },
            { "osc1Octave", -1.0f }, { "subLevel", 60.0f }, { "subWave", 0.0f }, { "subOctave", 1.0f },
            { "voiceMode", 1.0f }, { "glide", 60.0f }, { "ringMod", 12.0f }
        }, "Analog Core"),

        //--- Expanded: Classics ------------------------------------------------
        makeFactory (state, "Harpsichord", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 30.0f }, { "cutoff", 7000.0f }, { "resonance", 10.0f },
            { "filterEnvAmount", 1.2f }, { "filterAttack", 1.0f }, { "filterDecay", 300.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 250.0f }, { "ampAttack", 1.0f }, { "ampDecay", 500.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 300.0f }, { "output", -4.0f }, { "osc1Width", 10.0f }, { "osc2Width", 20.0f }
        }, "Classics"),
        makeFactory (state, "Accordion", {
            { "osc1Wave", 3.0f }, { "osc1Level", 75.0f }, { "osc2Wave", 2.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 50.0f }, { "cutoff", 3000.0f }, { "resonance", 18.0f },
            { "filterEnvAmount", 0.6f }, { "filterAttack", 20.0f }, { "filterDecay", 600.0f }, { "filterSustain", 60.0f },
            { "filterRelease", 500.0f }, { "ampAttack", 40.0f }, { "ampDecay", 600.0f }, { "ampSustain", 80.0f },
            { "ampRelease", 500.0f }, { "output", -8.5f }, { "osc1Width", 30.0f }, { "lfoRate", 5.5f },
            { "mod1Source", 1.0f }, { "mod1Dest", 15.0f }, { "mod1Amount", 12.0f }
        }, "Classics"),
        makeFactory (state, "Cello Section", {
            { "osc1Wave", 2.0f }, { "osc1Level", 75.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "cutoff", 1800.0f }, { "resonance", 16.0f }, { "filterEnvAmount", 0.8f },
            { "filterAttack", 300.0f }, { "filterDecay", 1200.0f }, { "filterSustain", 65.0f }, { "filterRelease", 1200.0f },
            { "ampAttack", 350.0f }, { "ampDecay", 1200.0f }, { "ampSustain", 80.0f }, { "ampRelease", 1500.0f },
            { "lfoRate", 4.8f }, { "lfoToCutoff", 0.4f }, { "output", -7.0f }, { "osc1Octave", -1.0f },
            { "lfoToPitch", 0.15f }, { "mod1Source", 1.0f }, { "mod1Dest", 10.0f }, { "mod1Amount", 15.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 14.0f }, { "stereoSpread", 45.0f }
        }, "Classics"),
        makeFactory (state, "Hollow Flute", {
            { "osc1Wave", 0.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 20.0f }, { "cutoff", 5000.0f }, { "resonance", 8.0f }, { "filterEnvAmount", 0.5f },
            { "filterAttack", 40.0f }, { "filterDecay", 500.0f }, { "filterSustain", 70.0f }, { "filterRelease", 400.0f },
            { "ampAttack", 60.0f }, { "ampDecay", 400.0f }, { "ampSustain", 85.0f }, { "ampRelease", 500.0f },
            { "output", -7.0f }, { "noiseLevel", 6.0f }, { "lfoRate", 5.0f }, { "lfoToPitch", 0.12f },
            { "voiceMode", 1.0f }, { "glide", 100.0f }
        }, "Classics"),
        makeFactory (state, "Piccolo", {
            { "osc1Wave", 1.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 25.0f }, { "cutoff", 8000.0f }, { "resonance", 8.0f }, { "filterEnvAmount", 0.6f },
            { "filterAttack", 15.0f }, { "filterDecay", 300.0f }, { "filterSustain", 75.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 15.0f }, { "ampDecay", 300.0f }, { "ampSustain", 75.0f }, { "ampRelease", 300.0f },
            { "output", -5.0f }, { "osc1Octave", 1.0f }, { "noiseLevel", 8.0f }, { "lfoRate", 5.5f },
            { "lfoToPitch", 0.1f }, { "voiceMode", 1.0f }, { "glide", 30.0f }
        }, "Classics"),
        makeFactory (state, "Choir Aah", {
            { "osc1Wave", 2.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 50.0f }, { "cutoff", 800.0f }, { "resonance", 45.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 500.0f }, { "filterDecay", 1500.0f }, { "filterSustain", 70.0f }, { "filterRelease", 2000.0f },
            { "ampAttack", 600.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 85.0f }, { "ampRelease", 2500.0f },
            { "lfoRate", 4.6f }, { "lfoToCutoff", 0.4f }, { "output", 1.0f }, { "noiseLevel", 3.0f },
            { "filterMode", 2.0f }, { "filterBOn", 1.0f }, { "filterBCutoff", 1800.0f }, { "filterBResonance", 35.0f },
            { "filterBMode", 2.0f }, { "filterBEnvAmount", 0.5f }, { "filterRouting", 1.0f }, { "lfoToPitch", 0.1f },
            { "mod1Source", 1.0f }, { "mod1Dest", 10.0f }, { "mod1Amount", 20.0f }, { "unisonCount", 2.0f },
            { "unisonDetune", 12.0f }, { "stereoSpread", 55.0f }
        }, "Classics"),

        //--- Expanded: Bass ----------------------------------------------------
        makeFactory (state, "FM Bass", {
            { "osc1Wave", 0.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 12.0f }, { "osc2Level", 55.0f }, { "cutoff", 600.0f },
            { "resonance", 20.0f }, { "filterEnvAmount", 2.0f }, { "filterAttack", 1.0f }, { "filterDecay", 220.0f },
            { "filterSustain", 10.0f }, { "filterRelease", 180.0f }, { "ampAttack", 1.0f }, { "ampDecay", 400.0f },
            { "ampSustain", 70.0f }, { "ampRelease", 220.0f }, { "output", -8.5f }, { "ringMod", 55.0f }
        }, "Bass"),
        makeFactory (state, "Donk Bass", {
            { "osc1Wave", 3.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 3.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 12.0f }, { "osc2Level", 35.0f }, { "cutoff", 350.0f },
            { "resonance", 55.0f }, { "filterEnvAmount", 3.5f }, { "filterAttack", 1.0f }, { "filterDecay", 120.0f },
            { "filterSustain", 0.0f }, { "filterRelease", 100.0f }, { "ampAttack", 1.0f }, { "ampDecay", 180.0f },
            { "ampSustain", 40.0f }, { "ampRelease", 150.0f }, { "output", -5.0f }, { "osc1Width", 15.0f },
            { "osc2Width", 25.0f }
        }, "Bass"),
        makeFactory (state, "Upright Bass", {
            { "osc1Wave", 1.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 0.0f },
            { "osc2Octave", -1.0f }, { "osc2Tune", 7.0f }, { "osc2Level", 25.0f }, { "cutoff", 900.0f },
            { "resonance", 8.0f }, { "filterEnvAmount", 1.2f }, { "filterAttack", 5.0f }, { "filterDecay", 400.0f },
            { "filterSustain", 20.0f }, { "filterRelease", 300.0f }, { "ampAttack", 8.0f }, { "ampDecay", 600.0f },
            { "ampSustain", 65.0f }, { "ampRelease", 400.0f }, { "output", -6.0f }, { "noiseLevel", 3.0f },
            { "voiceMode", 1.0f }, { "glide", 30.0f }
        }, "Bass"),
        makeFactory (state, "Octave Bass", {
            { "osc1Wave", 2.0f }, { "osc1Octave", -1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f },
            { "osc2Octave", 1.0f }, { "osc2Tune", 0.0f }, { "osc2Level", 50.0f }, { "cutoff", 800.0f },
            { "resonance", 18.0f }, { "filterEnvAmount", 2.2f }, { "filterAttack", 1.0f }, { "filterDecay", 300.0f },
            { "filterSustain", 15.0f }, { "filterRelease", 220.0f }, { "ampAttack", 2.0f }, { "ampDecay", 450.0f },
            { "ampSustain", 75.0f }, { "ampRelease", 300.0f }, { "output", -6.5f }, { "unisonCount", 1.0f },
            { "unisonDetune", 6.0f }
        }, "Bass"),

        //--- Expanded: Lead ----------------------------------------------------
        makeFactory (state, "Theremin", {
            { "osc1Wave", 0.0f }, { "osc1Level", 90.0f }, { "osc2Wave", 1.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 15.0f }, { "cutoff", 6000.0f }, { "resonance", 10.0f }, { "filterEnvAmount", 0.5f },
            { "filterAttack", 20.0f }, { "filterDecay", 400.0f }, { "filterSustain", 60.0f }, { "filterRelease", 400.0f },
            { "ampAttack", 80.0f }, { "ampDecay", 400.0f }, { "ampSustain", 90.0f }, { "ampRelease", 600.0f },
            { "output", -7.0f }, { "lfoRate", 5.2f }, { "lfoToPitch", 0.35f }, { "mod1Source", 1.0f },
            { "mod1Dest", 1.0f }, { "mod1Amount", 15.0f }, { "glide", 220.0f }, { "voiceMode", 2.0f }
        }, "Lead"),
        makeFactory (state, "Reed Lead", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 2200.0f }, { "resonance", 38.0f }, { "filterEnvAmount", 1.5f },
            { "filterAttack", 10.0f }, { "filterDecay", 350.0f }, { "filterSustain", 50.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 20.0f }, { "ampDecay", 350.0f }, { "ampSustain", 80.0f }, { "ampRelease", 350.0f },
            { "output", -7.0f }, { "osc1Width", 20.0f }, { "lfoRate", 5.5f }, { "lfoToPitch", 0.12f },
            { "voiceMode", 2.0f }, { "glide", 50.0f }
        }, "Lead"),
        makeFactory (state, "Harmonica", {
            { "osc1Wave", 3.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 50.0f }, { "cutoff", 1200.0f }, { "resonance", 35.0f }, { "filterEnvAmount", 1.0f },
            { "filterAttack", 2.0f }, { "filterDecay", 400.0f }, { "filterSustain", 45.0f }, { "filterRelease", 300.0f },
            { "ampAttack", 20.0f }, { "ampDecay", 250.0f }, { "ampSustain", 70.0f }, { "ampRelease", 250.0f },
            { "output", 1.0f }, { "osc1Width", 30.0f }, { "filterMode", 2.0f }, { "lfoRate", 5.2f },
            { "lfoToPitch", 0.08f }, { "voiceMode", 2.0f }, { "glide", 20.0f }
        }, "Lead"),

        //--- Expanded: Pad -----------------------------------------------------
        makeFactory (state, "Vocal Pad", {
            { "osc1Wave", 3.0f }, { "osc1Level", 65.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "cutoff", 1000.0f }, { "resonance", 30.0f }, { "filterEnvAmount", 0.9f },
            { "filterAttack", 900.0f }, { "filterDecay", 1600.0f }, { "filterSustain", 70.0f }, { "filterRelease", 2500.0f },
            { "ampAttack", 1000.0f }, { "ampDecay", 1600.0f }, { "ampSustain", 85.0f }, { "ampRelease", 2800.0f },
            { "lfoRate", 0.25f }, { "lfoToCutoff", 0.3f }, { "output", 0.0f }, { "osc1Width", 35.0f },
            { "noiseLevel", 3.0f }, { "filterMode", 2.0f }, { "filterBOn", 1.0f }, { "filterBCutoff", 2000.0f },
            { "filterBResonance", 25.0f }, { "filterBMode", 2.0f }, { "filterBEnvAmount", 0.4f }, { "filterRouting", 1.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 20.0f }, { "stereoSpread", 60.0f }
        }, "Pad"),
        makeFactory (state, "Metallic Pad", {
            { "osc1Wave", 0.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", 19.0f },
            { "osc2Level", 55.0f }, { "cutoff", 6000.0f }, { "resonance", 15.0f }, { "filterEnvAmount", 0.4f },
            { "filterAttack", 1500.0f }, { "filterDecay", 2000.0f }, { "filterSustain", 60.0f }, { "filterRelease", 3000.0f },
            { "ampAttack", 1500.0f }, { "ampDecay", 2000.0f }, { "ampSustain", 80.0f }, { "ampRelease", 3500.0f },
            { "lfoRate", 0.15f }, { "lfoToCutoff", 0.4f }, { "output", -7.0f }, { "ringMod", 45.0f },
            { "osc3Wave", 2.0f }, { "osc3Tune", 12.0f }, { "osc3Level", 30.0f }, { "unisonCount", 2.0f },
            { "unisonDetune", 16.0f }, { "stereoSpread", 75.0f }
        }, "Pad"),
        makeFactory (state, "Sub Pad", {
            { "osc1Wave", 0.0f }, { "osc1Level", 75.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 35.0f }, { "cutoff", 450.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.5f },
            { "filterAttack", 1200.0f }, { "filterDecay", 2000.0f }, { "filterSustain", 70.0f }, { "filterRelease", 3000.0f },
            { "ampAttack", 1500.0f }, { "ampDecay", 2000.0f }, { "ampSustain", 85.0f }, { "ampRelease", 3500.0f },
            { "lfoRate", 0.2f }, { "lfoToCutoff", 0.2f }, { "output", -8.5f }, { "osc1Octave", -1.0f },
            { "subLevel", 45.0f }, { "subWave", 1.0f }, { "subOctave", 1.0f }
        }, "Pad"),

        //--- Expanded: Keys ----------------------------------------------------
        makeFactory (state, "FM Bell", {
            { "osc1Wave", 0.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 19.0f }, { "osc2Level", 60.0f }, { "cutoff", 8000.0f }, { "resonance", 5.0f },
            { "filterEnvAmount", 0.5f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 1.0f }, { "ampDecay", 1800.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 1500.0f }, { "output", -4.0f }, { "ringMod", 60.0f }
        }, "Keys"),
        makeFactory (state, "Prepared Piano", {
            { "osc1Wave", 1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 35.0f }, { "cutoff", 2500.0f }, { "resonance", 30.0f },
            { "filterEnvAmount", 1.5f }, { "filterAttack", 1.0f }, { "filterDecay", 250.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 200.0f }, { "ampAttack", 1.0f }, { "ampDecay", 350.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 250.0f }, { "output", 0.5f }, { "osc2Width", 20.0f }, { "noiseLevel", 8.0f },
            { "ringMod", 20.0f }
        }, "Keys"),
        makeFactory (state, "Reed Piano", {
            { "osc1Wave", 3.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 1.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 35.0f }, { "cutoff", 2800.0f }, { "resonance", 20.0f },
            { "filterEnvAmount", 1.2f }, { "filterAttack", 5.0f }, { "filterDecay", 500.0f }, { "filterSustain", 10.0f },
            { "filterRelease", 400.0f }, { "ampAttack", 5.0f }, { "ampDecay", 700.0f }, { "ampSustain", 25.0f },
            { "ampRelease", 500.0f }, { "output", -6.0f }, { "osc1Width", 25.0f }, { "lfoRate", 5.0f },
            { "mod1Source", 1.0f }, { "mod1Dest", 15.0f }, { "mod1Amount", 10.0f }
        }, "Keys"),
        makeFactory (state, "Toy Glockenspiel", {
            { "osc1Wave", 0.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 2.0f },
            { "osc2Tune", 0.0f }, { "osc2Level", 35.0f }, { "cutoff", 10000.0f }, { "resonance", 5.0f },
            { "filterEnvAmount", 0.0f }, { "filterAttack", 1.0f }, { "filterDecay", 800.0f }, { "filterSustain", 25.0f },
            { "filterRelease", 700.0f }, { "ampAttack", 1.0f }, { "ampDecay", 600.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 500.0f }, { "output", -3.0f }, { "noiseLevel", 5.0f }, { "ringMod", 15.0f }
        }, "Keys"),

        //--- Expanded: Pluck ---------------------------------------------------
        makeFactory (state, "Sitar", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 35.0f }, { "cutoff", 4000.0f }, { "resonance", 45.0f },
            { "filterEnvAmount", 2.0f }, { "filterAttack", 1.0f }, { "filterDecay", 400.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 900.0f }, { "ampSustain", 5.0f },
            { "ampRelease", 350.0f }, { "output", -3.0f }, { "osc1Width", 20.0f }, { "ringMod", 30.0f },
            { "lfoRate", 6.0f }, { "lfoToPitch", 0.15f }
        }, "Pluck"),
        makeFactory (state, "Mandolin", {
            { "osc1Wave", 2.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 7.0f }, { "osc2Level", 55.0f }, { "cutoff", 5000.0f }, { "resonance", 18.0f },
            { "filterEnvAmount", 2.5f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 300.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 250.0f }, { "output", 5.0f }, { "unisonCount", 2.0f }, { "unisonDetune", 12.0f },
            { "stereoSpread", 35.0f }, { "lfoRate", 8.0f }, { "mod1Source", 1.0f }, { "mod1Dest", 15.0f },
            { "mod1Amount", 20.0f }
        }, "Pluck"),
        makeFactory (state, "Ukulele", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 30.0f }, { "cutoff", 3500.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 2.0f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 250.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 220.0f }, { "output", -2.0f }, { "osc1Width", 15.0f }
        }, "Pluck"),
        makeFactory (state, "Santoor", {
            { "osc1Wave", 3.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 12.0f }, { "osc2Level", 40.0f }, { "cutoff", 6000.0f }, { "resonance", 25.0f },
            { "filterEnvAmount", 2.2f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 500.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f }, { "output", -3.0f }, { "osc1Width", 10.0f }, { "ringMod", 20.0f }
        }, "Pluck"),
        makeFactory (state, "Rubber Pluck", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", -12.0f }, { "osc2Level", 40.0f }, { "cutoff", 600.0f }, { "resonance", 55.0f },
            { "filterEnvAmount", 3.5f }, { "filterAttack", 1.0f }, { "filterDecay", 200.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 150.0f }, { "ampAttack", 1.0f }, { "ampDecay", 250.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 200.0f }, { "output", -4.0f }, { "osc1Width", 30.0f }, { "osc2Width", 50.0f },
            { "glide", 20.0f }
        }, "Pluck"),
        makeFactory (state, "Metal Pluck", {
            { "osc1Wave", 0.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Octave", 1.0f },
            { "osc2Tune", 24.0f }, { "osc2Level", 50.0f }, { "cutoff", 9000.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 1.5f }, { "filterAttack", 1.0f }, { "filterDecay", 280.0f }, { "filterSustain", 0.0f },
            { "filterRelease", 220.0f }, { "ampAttack", 1.0f }, { "ampDecay", 700.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 500.0f }, { "output", -3.0f }, { "ringMod", 55.0f }
        }, "Pluck"),

        //--- Expanded: Brass ---------------------------------------------------
        makeFactory (state, "Tuba", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 45.0f }, { "cutoff", 700.0f }, { "resonance", 18.0f }, { "filterEnvAmount", 1.6f },
            { "filterAttack", 60.0f }, { "filterDecay", 600.0f }, { "filterSustain", 55.0f }, { "filterRelease", 400.0f },
            { "ampAttack", 60.0f }, { "ampDecay", 600.0f }, { "ampSustain", 75.0f }, { "ampRelease", 400.0f },
            { "output", -6.0f }, { "osc1Octave", -1.0f }, { "osc2Octave", -1.0f }
        }, "Brass"),
        makeFactory (state, "Muted Stab", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 50.0f }, { "cutoff", 1500.0f }, { "resonance", 45.0f }, { "filterEnvAmount", 2.0f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 0.0f }, { "filterRelease", 150.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 220.0f }, { "ampSustain", 0.0f }, { "ampRelease", 200.0f },
            { "output", 7.0f }, { "osc1Width", 25.0f }, { "osc2Width", 40.0f }, { "filterMode", 2.0f }
        }, "Brass"),
        makeFactory (state, "Brass Swell", {
            { "osc1Wave", 2.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 55.0f }, { "cutoff", 1000.0f }, { "resonance", 18.0f }, { "filterEnvAmount", 1.5f },
            { "filterAttack", 1200.0f }, { "filterDecay", 2000.0f }, { "filterSustain", 60.0f }, { "filterRelease", 1500.0f },
            { "ampAttack", 1200.0f }, { "ampDecay", 2000.0f }, { "ampSustain", 85.0f }, { "ampRelease", 2000.0f },
            { "output", -7.0f }, { "osc3Wave", 1.0f }, { "osc3Tune", -12.0f }, { "osc3Level", 30.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 14.0f }, { "stereoSpread", 50.0f }
        }, "Brass"),

        //--- Expanded: FX ------------------------------------------------------
        makeFactory (state, "Vinyl Crackle", {
            { "osc1Wave", 2.0f }, { "osc1Level", 0.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 2500.0f }, { "resonance", 30.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 1.0f }, { "ampDecay", 1000.0f }, { "ampSustain", 70.0f }, { "ampRelease", 500.0f },
            { "output", 5.0f }, { "noiseLevel", 35.0f }, { "filterMode", 2.0f }, { "lfoWave", 5.0f },
            { "lfoRate", 12.0f }, { "mod1Source", 1.0f }, { "mod1Dest", 15.0f }, { "mod1Amount", 25.0f }
        }, "FX"),
        makeFactory (state, "Servo", {
            { "osc1Wave", 3.0f }, { "osc1Level", 70.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 50.0f }, { "cutoff", 1800.0f }, { "resonance", 45.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 20.0f }, { "ampDecay", 500.0f }, { "ampSustain", 70.0f }, { "ampRelease", 400.0f },
            { "output", -9.5f }, { "osc1Width", 20.0f }, { "osc2Width", 80.0f }, { "ringMod", 30.0f },
            { "lfoWave", 5.0f }, { "lfoRate", 6.0f }, { "lfoToPitch", 2.5f }, { "mod1Source", 1.0f },
            { "mod1Dest", 10.0f }, { "mod1Amount", 40.0f }
        }, "FX"),
        makeFactory (state, "Rain", {
            { "osc1Wave", 2.0f }, { "osc1Level", 0.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 5000.0f }, { "resonance", 35.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 500.0f }, { "ampDecay", 1500.0f }, { "ampSustain", 80.0f }, { "ampRelease", 2000.0f },
            { "output", -2.5f }, { "noiseLevel", 60.0f }, { "filterMode", 2.0f }, { "lfoWave", 5.0f },
            { "lfoRate", 0.8f }, { "mod1Source", 1.0f }, { "mod1Dest", 15.0f }, { "mod1Amount", 35.0f }
        }, "FX"),
        makeFactory (state, "Reverse Cymbal", {
            { "osc1Wave", 2.0f }, { "osc1Level", 0.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", 7.0f },
            { "osc2Level", 0.0f }, { "cutoff", 4000.0f }, { "resonance", 20.0f }, { "filterEnvAmount", 1.5f },
            { "ampAttack", 2500.0f }, { "ampDecay", 200.0f }, { "ampSustain", 0.0f }, { "ampRelease", 50.0f },
            { "output", -6.0f }, { "noiseLevel", 80.0f }, { "filterMode", 1.0f }
        }, "FX"),

        //--- Expanded: Sequence ------------------------------------------------
        makeFactory (state, "Triplet Arp", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 35.0f }, { "cutoff", 3500.0f }, { "resonance", 22.0f }, { "filterEnvAmount", 1.2f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 180.0f }, { "ampSustain", 10.0f }, { "ampRelease", 160.0f },
            { "seqOn", 0.0f }, { "seqLength", 8.0f }, { "arpRate", 5.0f }, { "arpGate", 32.0f },
            { "output", 1.0f }, { "arpOn", 1.0f }, { "osc1Width", 30.0f }, { "osc2Width", 50.0f },
            { "arpMode", 2.0f }, { "arpOctaves", 2.0f }
        }, "Sequence"),
        makeFactory (state, "Chord Arp", {
            { "osc1Wave", 1.0f }, { "osc1Level", 80.0f }, { "osc2Wave", 0.0f }, { "osc2Tune", 12.0f },
            { "osc2Level", 40.0f }, { "cutoff", 3000.0f }, { "resonance", 12.0f }, { "filterEnvAmount", 0.8f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 20.0f }, { "ampDecay", 600.0f }, { "ampSustain", 40.0f }, { "ampRelease", 160.0f },
            { "seqOn", 0.0f }, { "seqLength", 8.0f }, { "arpRate", 4.0f }, { "arpGate", 80.0f },
            { "output", 1.0f }, { "arpOn", 1.0f }, { "arpMode", 5.0f }, { "arpOctaves", 1.0f }
        }, "Sequence"),
        makeFactory (state, "Down Arp", {
            { "osc1Wave", 2.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 3.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 45.0f }, { "cutoff", 2200.0f }, { "resonance", 30.0f }, { "filterEnvAmount", 1.8f },
            { "filterAttack", 1.0f }, { "filterDecay", 180.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 160.0f }, { "ampSustain", 5.0f }, { "ampRelease", 160.0f },
            { "seqOn", 0.0f }, { "seqLength", 8.0f }, { "arpRate", 6.0f }, { "arpGate", 40.0f },
            { "output", 1.0f }, { "arpOn", 1.0f }, { "osc2Width", 35.0f }, { "arpMode", 1.0f },
            { "arpOctaves", 3.0f }
        }, "Sequence"),
        makeFactory (state, "Euclidean Seq", {
            { "osc1Wave", 3.0f }, { "osc1Level", 85.0f }, { "osc2Wave", 2.0f }, { "osc2Tune", -12.0f },
            { "osc2Level", 35.0f }, { "cutoff", 1600.0f }, { "resonance", 35.0f }, { "filterEnvAmount", 2.8f },
            { "filterAttack", 1.0f }, { "filterDecay", 160.0f }, { "filterSustain", 5.0f }, { "filterRelease", 140.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 200.0f }, { "ampSustain", 15.0f }, { "ampRelease", 160.0f },
            { "seqOn", 1.0f }, { "seqLength", 16.0f }, { "arpRate", 6.0f }, { "arpGate", 45.0f },
            { "output", 1.5f }, { "osc1Width", 35.0f }, { "seqNote1", 0.0f }, { "seqNote2", 7.0f },
            { "seqNote3", 12.0f }, { "seqNote4", 3.0f }, { "seqNote5", 10.0f }, { "seqNote6", 0.0f },
            { "seqNote7", 7.0f }, { "seqNote8", 15.0f }, { "seqNote9", 0.0f }, { "seqNote10", 7.0f },
            { "seqNote11", 12.0f }, { "seqNote12", 5.0f }, { "seqNote13", 10.0f }, { "seqNote14", 3.0f },
            { "seqNote15", 7.0f }, { "seqNote16", 12.0f }, { "seqStepOn2", 0.0f }, { "seqStepOn3", 0.0f },
            { "seqStepOn5", 0.0f }, { "seqStepOn7", 0.0f }, { "seqStepOn8", 0.0f }, { "seqStepOn10", 0.0f },
            { "seqStepOn12", 0.0f }, { "seqStepOn13", 0.0f }, { "seqStepOn15", 0.0f }, { "seqStepOn16", 0.0f }
        }, "Sequence"),

        //--- Surprise Me (v0.9; randomizer'dan tohumlu) ---------------------------
        makeSurprise (state, "Lucky Dice", 10241, -3.9f),
        makeSurprise (state, "Happy Accident", 20483, -5.2f),
        makeSurprise (state, "Coin Toss", 30727, 0.4f),
        makeSurprise (state, "Wild Card", 40961, -3.9f),
        makeSurprise (state, "Roll Again", 51251, 3.9f),
        makeSurprise (state, "Chance Pad", 61493, -4.2f),
        makeSurprise (state, "Random Walk", 71681, -6.6f),
        makeSurprise (state, "Serendipity", 81923, 0.0f),

    };
}
