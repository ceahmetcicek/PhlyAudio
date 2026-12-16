#include "PhlyWavePresets.h"

#include <map>

//==============================================================================
std::vector<phly::core::PresetManager::Factory>
    createWaveFactoryPresets (juce::AudioProcessorValueTreeState& state)
{
    using Presets = phly::core::PresetManager;

    auto factory = [&state] (const juce::String& name,
                             std::map<juce::String, float> values,
                             const juce::String& category = {})
    {
        return Presets::Factory {
            name,
            [&state, values] { return Presets::buildApvtsState (state, values); },
            category
        };
    };

    std::vector<Presets::Factory> presets {
        factory ("Init", {}),

        //--- Pad --------------------------------------------------------------
        factory ("Wavetable Pad", {
            { "osc1Position", 45.0f }, { "osc2Position", 62.0f },
            { "osc2Level", 60.0f }, { "osc2Octave", -1.0f }, { "osc2Fine", -7.0f },
            { "cutoff", 4500.0f }, { "resonance", 12.0f },
            { "ampAttack", 600.0f }, { "ampSustain", 90.0f }, { "ampRelease", 2500.0f },
            { "filterAttack", 900.0f }, { "filterDecay", 1500.0f }, { "filterSustain", 70.0f },
            { "filterEnvAmount", 18.0f },
            { "lfoRate", 0.30f }, { "lfoToPosition", 25.0f },
            { "unisonCount", 3.0f }, { "unisonDetune", 12.0f }, { "stereoSpread", 60.0f },
            { "output", -3.0f }
        }, "Pad"),

        factory ("Metal Pad", {
            { "osc1Position", 85.0f }, { "osc2Position", 100.0f }, { "osc2Octave", -1.0f },
            { "osc2Level", 45.0f },
            { "cutoff", 5000.0f }, { "resonance", 20.0f },
            { "ampAttack", 900.0f }, { "ampDecay", 1200.0f }, { "ampSustain", 80.0f },
            { "ampRelease", 3000.0f },
            { "filterEnvAmount", 12.0f }, { "filterAttack", 1200.0f },
            { "lfoRate", 0.20f }, { "lfoToCutoff", 15.0f }, { "lfoToPosition", 10.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 9.0f }, { "stereoSpread", 70.0f },
            { "output", -4.0f }
        }, "Pad"),

        factory ("Hollow Poly", {
            { "osc1Position", 52.0f }, { "osc2Position", 40.0f }, { "osc2Level", 35.0f },
            { "osc2Fine", 6.0f },
            { "cutoff", 7000.0f }, { "resonance", 8.0f },
            { "ampAttack", 30.0f }, { "ampRelease", 1200.0f },
            { "unisonCount", 4.0f }, { "unisonDetune", 10.0f }, { "stereoSpread", 55.0f },
            { "output", -4.0f }
        }, "Pad"),

        factory ("Evolving Glass", {
            { "osc1Position", 78.0f }, { "osc2Position", 30.0f }, { "osc2Level", 40.0f },
            { "osc2Octave", -1.0f },
            { "cutoff", 8500.0f }, { "resonance", 15.0f },
            { "ampAttack", 400.0f }, { "ampRelease", 2600.0f },
            { "lfoRate", 0.12f }, { "lfoToPosition", 40.0f }, { "lfoToCutoff", 10.0f },
            { "unisonCount", 3.0f }, { "unisonDetune", 8.0f }, { "stereoSpread", 60.0f },
            { "output", -4.0f }
        }, "Pad"),

        factory ("Choir Cloud", {
            { "osc1Position", 58.0f }, { "osc2Position", 40.0f }, { "osc2Level", 55.0f },
            { "osc2Octave", -1.0f },
            { "cutoff", 5200.0f }, { "resonance", 10.0f },
            { "ampAttack", 800.0f }, { "ampSustain", 85.0f }, { "ampRelease", 3200.0f },
            { "filterAttack", 1200.0f }, { "filterSustain", 60.0f }, { "filterEnvAmount", 10.0f },
            { "lfoRate", 0.18f }, { "lfoToPosition", 18.0f },
            { "unisonCount", 4.0f }, { "unisonDetune", 14.0f }, { "stereoSpread", 75.0f },
            { "output", -5.0f }
        }, "Pad"),

        factory ("Frozen Lake", {
            { "osc1Position", 100.0f }, { "osc2Position", 72.0f }, { "osc2Level", 45.0f },
            { "osc2Fine", 5.0f },
            { "cutoff", 9500.0f }, { "resonance", 12.0f },
            { "ampAttack", 500.0f }, { "ampSustain", 88.0f }, { "ampRelease", 2800.0f },
            { "filterAttack", 1500.0f }, { "filterSustain", 55.0f }, { "filterEnvAmount", 8.0f },
            { "lfoRate", 0.09f }, { "lfoToPosition", 30.0f },
            { "unisonCount", 3.0f }, { "unisonDetune", 9.0f }, { "stereoSpread", 65.0f },
            { "output", -5.0f }
        }, "Pad"),

        //--- Keys -------------------------------------------------------------
        factory ("Glass Keys", {
            { "osc1Position", 100.0f },
            { "cutoff", 8000.0f }, { "resonance", 10.0f },
            { "ampAttack", 20.0f }, { "ampDecay", 1200.0f }, { "ampSustain", 35.0f },
            { "ampRelease", 900.0f },
            { "stereoSpread", 30.0f },
            { "output", -3.0f }
        }, "Keys"),

        factory ("Bell Toy", {
            { "osc1Position", 100.0f }, { "osc1Octave", 1.0f },
            { "osc2Position", 88.0f }, { "osc2Level", 30.0f }, { "osc2Fine", 4.0f },
            { "cutoff", 10000.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 900.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 700.0f },
            { "filterEnvAmount", 25.0f }, { "filterDecay", 500.0f }, { "filterSustain", 0.0f },
            { "output", -5.0f }
        }, "Keys"),

        factory ("Tine Piano", {
            { "osc1Position", 52.0f }, { "osc2Position", 100.0f }, { "osc2Level", 30.0f },
            { "cutoff", 6500.0f }, { "resonance", 8.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 1400.0f }, { "ampSustain", 25.0f },
            { "ampRelease", 700.0f },
            { "filterEnvAmount", 20.0f }, { "filterDecay", 600.0f }, { "filterSustain", 10.0f },
            { "stereoSpread", 25.0f },
            { "output", -4.0f }
        }, "Keys"),

        factory ("Wave Organ", {
            { "osc1Position", 42.0f }, { "osc2Position", 42.0f }, { "osc2Level", 60.0f },
            { "subLevel", 35.0f },
            { "cutoff", 7000.0f }, { "resonance", 6.0f },
            { "ampAttack", 5.0f }, { "ampDecay", 200.0f }, { "ampSustain", 100.0f },
            { "ampRelease", 120.0f },
            { "stereoSpread", 20.0f },
            { "output", -6.0f }
        }, "Keys"),

        //--- Bass -------------------------------------------------------------
        factory ("Morph Bass", {
            { "osc1Position", 30.0f }, { "osc1Octave", -1.0f },
            { "subLevel", 60.0f },
            { "cutoff", 1200.0f }, { "resonance", 18.0f },
            { "filterEnvAmount", 55.0f }, { "filterDecay", 300.0f }, { "filterSustain", 20.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 500.0f }, { "ampSustain", 70.0f },
            { "ampRelease", 220.0f },
            { "filterDrive", 30.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 5.0f },
            { "output", -2.0f }
        }, "Bass"),

        factory ("Square Sub", {
            { "osc1Position", 42.0f }, { "osc1Octave", -2.0f },
            { "subLevel", 80.0f },
            { "cutoff", 900.0f }, { "resonance", 6.0f },
            { "ampAttack", 4.0f }, { "ampRelease", 160.0f },
            { "output", -2.0f }
        }, "Bass"),

        factory ("Digital Growl", {
            { "osc1Position", 78.0f }, { "osc1Octave", -1.0f },
            { "subLevel", 55.0f },
            { "cutoff", 900.0f }, { "resonance", 30.0f }, { "filterDrive", 45.0f },
            { "filterEnvAmount", 65.0f }, { "filterDecay", 250.0f }, { "filterSustain", 15.0f },
            { "ampAttack", 2.0f }, { "ampDecay", 400.0f }, { "ampSustain", 65.0f },
            { "ampRelease", 180.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 6.0f },
            { "output", -3.0f }
        }, "Bass"),

        factory ("Sub Pulse", {
            { "osc1Position", 42.0f }, { "osc1Octave", -1.0f },
            { "subLevel", 70.0f },
            { "cutoff", 700.0f }, { "resonance", 8.0f },
            { "filterEnvAmount", 25.0f }, { "filterDecay", 200.0f }, { "filterSustain", 30.0f },
            { "ampAttack", 3.0f }, { "ampRelease", 140.0f },
            { "output", -3.0f }
        }, "Bass"),

        //--- Lead -------------------------------------------------------------
        factory ("Vocal Lead", {
            { "osc1Position", 70.0f }, { "osc2Position", 75.0f }, { "osc2Level", 40.0f },
            { "osc2Fine", 7.0f },
            { "cutoff", 9000.0f }, { "resonance", 25.0f },
            { "lfoRate", 5.0f }, { "lfoToPitch", 6.0f },
            { "glide", 40.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 6.0f }, { "stereoSpread", 30.0f },
            { "output", -4.0f }
        }, "Lead"),

        factory ("Formant Lead", {
            { "osc1Position", 62.0f }, { "osc2Position", 60.0f }, { "osc2Level", 45.0f },
            { "osc2Fine", 8.0f },
            { "cutoff", 8000.0f }, { "resonance", 22.0f },
            { "lfoRate", 4.5f }, { "lfoToPosition", 20.0f }, { "lfoToPitch", 5.0f },
            { "glide", 60.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 7.0f }, { "stereoSpread", 35.0f },
            { "output", -4.0f }
        }, "Lead"),

        factory ("Saw Stack", {
            { "osc1Position", 28.0f }, { "osc2Position", 30.0f }, { "osc2Level", 70.0f },
            { "osc2Fine", 12.0f },
            { "cutoff", 9000.0f }, { "resonance", 15.0f },
            { "ampAttack", 10.0f }, { "ampRelease", 250.0f },
            { "unisonCount", 4.0f }, { "unisonDetune", 16.0f }, { "stereoSpread", 55.0f },
            { "output", -7.0f }
        }, "Lead"),

        //--- Pluck ------------------------------------------------------------
        factory ("Digital Pluck", {
            { "osc1Position", 100.0f },
            { "cutoff", 3000.0f }, { "resonance", 22.0f },
            { "filterEnvAmount", 60.0f }, { "filterDecay", 180.0f }, { "filterSustain", 0.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 220.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 180.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 7.0f }, { "stereoSpread", 25.0f },
            { "output", -3.0f }
        }, "Pluck"),

        factory ("Kalimba", {
            { "osc1Position", 88.0f }, { "osc1Octave", 1.0f },
            { "cutoff", 4500.0f }, { "resonance", 18.0f },
            { "filterEnvAmount", 55.0f }, { "filterDecay", 120.0f }, { "filterSustain", 0.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 280.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 200.0f },
            { "stereoSpread", 25.0f },
            { "output", -5.0f }
        }, "Pluck"),

        factory ("Glass Harp", {
            { "osc1Position", 100.0f },
            { "cutoff", 7000.0f }, { "resonance", 12.0f },
            { "filterEnvAmount", 45.0f }, { "filterDecay", 200.0f }, { "filterSustain", 0.0f },
            { "ampAttack", 1.0f }, { "ampDecay", 400.0f }, { "ampSustain", 0.0f },
            { "ampRelease", 350.0f },
            { "unisonCount", 2.0f }, { "unisonDetune", 5.0f }, { "stereoSpread", 30.0f },
            { "output", -5.0f }
        }, "Pluck"),

        //--- FX ---------------------------------------------------------------
        factory ("Noise Sweep", {
            { "osc1Level", 0.0f }, { "noiseLevel", 30.0f },
            { "cutoff", 500.0f }, { "resonance", 40.0f },
            { "filterEnvAmount", 100.0f }, { "filterAttack", 800.0f },
            { "filterDecay", 2000.0f }, { "filterSustain", 60.0f },
            { "ampAttack", 300.0f }, { "ampSustain", 90.0f }, { "ampRelease", 1500.0f },
            { "lfoRate", 0.15f }, { "lfoToCutoff", 20.0f },
            { "output", -6.0f }
        }, "FX"),

        factory ("Riser", {
            { "osc1Level", 20.0f }, { "noiseLevel", 55.0f },
            { "cutoff", 400.0f }, { "resonance", 35.0f },
            { "filterEnvAmount", 95.0f }, { "filterAttack", 1500.0f },
            { "filterDecay", 3000.0f }, { "filterSustain", 80.0f },
            { "ampAttack", 600.0f }, { "ampSustain", 90.0f }, { "ampRelease", 1200.0f },
            { "lfoRate", 0.12f }, { "lfoToCutoff", 15.0f },
            { "output", -8.0f }
        }, "FX"),

        factory ("Deep Space", {
            { "osc1Position", 70.0f }, { "osc2Position", 35.0f }, { "osc2Level", 40.0f },
            { "cutoff", 2200.0f }, { "resonance", 25.0f },
            { "lfoRate", 0.07f }, { "lfoToCutoff", 30.0f }, { "lfoToPosition", 25.0f },
            { "ampAttack", 1200.0f }, { "ampRelease", 4000.0f },
            { "unisonCount", 3.0f }, { "unisonDetune", 12.0f }, { "stereoSpread", 80.0f },
            { "output", -7.0f }
        }, "FX")
    };

    return presets;
}
