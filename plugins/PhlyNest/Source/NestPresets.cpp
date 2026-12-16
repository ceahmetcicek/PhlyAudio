#include "NestPresets.h"

#include <map>

#include "PhlyModule.h"

namespace
{
    using Values = std::map<juce::String, float>;

    /** Slot düğümü: tüm parametreler varsayılan, `values` ile değiştirilmiş. */
    juce::ValueTree makeSlot (int uid, const juce::String& typeId, const Values& values = {})
    {
        juce::ValueTree slot ("SLOT");
        slot.setProperty ("uid", uid, nullptr);
        slot.setProperty ("type", typeId, nullptr);
        slot.setProperty ("bypass", false, nullptr);

        if (const auto* type = phly::core::findModuleType (typeId))
        {
            for (const auto& param : type->params)
            {
                const auto it = values.find (param.id);
                slot.setProperty (param.id, (double) (it != values.end() ? it->second : param.defaultValue), nullptr);
            }
        }

        return slot;
    }

    /** Bant düğümü (işlemcinin BAND biçimi). */
    juce::ValueTree makeBand (int uid, float splitHz, std::vector<juce::ValueTree> slots = {})
    {
        juce::ValueTree band ("BAND");
        band.setProperty ("uid", uid, nullptr);
        band.setProperty ("split", (double) splitHz, nullptr);
        band.setProperty ("solo", false, nullptr);
        band.setProperty ("mute", false, nullptr);
        band.setProperty ("gain", 0.0, nullptr);

        for (auto& slot : slots)
            band.appendChild (slot, nullptr);

        return band;
    }

    juce::ValueTree makeRack (std::vector<juce::ValueTree> bands)
    {
        juce::ValueTree rack ("RACK");

        for (auto& band : bands)
            rack.appendChild (band, nullptr);

        return rack;
    }
}

//==============================================================================
std::vector<phly::core::PresetManager::Factory> createNestFactoryPresets()
{
    return {
        { "Init (3 Bands)", []
          {
              return makeRack ({ makeBand (1, 200.0f), makeBand (2, 2000.0f), makeBand (3, 20000.0f) });
          } },

        { "Multiband Glue", []
          {
              return makeRack ({
                  makeBand (1, 150.0f,   { makeSlot (1, "comp", { { "threshold", -22.0f }, { "ratio", 2.5f }, { "attack", 30.0f },
                                                                  { "release", 180.0f }, { "makeup", 1.5f } }) }),
                  makeBand (2, 3000.0f,  { makeSlot (2, "comp", { { "threshold", -20.0f }, { "ratio", 2.0f }, { "attack", 15.0f },
                                                                  { "release", 150.0f }, { "makeup", 1.0f } }) }),
                  makeBand (3, 20000.0f, { makeSlot (3, "comp", { { "threshold", -24.0f }, { "ratio", 2.0f }, { "attack", 5.0f },
                                                                  { "release", 100.0f }, { "makeup", 1.0f } }) }) });
          } },

        { "Wide Highs, Mono Lows", []
          {
              return makeRack ({
                  makeBand (1, 150.0f,   { makeSlot (1, "width", { { "mono", 1.0f } }) }),
                  makeBand (2, 4000.0f),
                  makeBand (3, 20000.0f, { makeSlot (2, "width", { { "width", 140.0f } }) }) });
          } },

        { "Tone Shaper", []
          {
              return makeRack ({
                  makeBand (1, 1000.0f, { makeSlot (1, "eq3", { { "low", 2.0f }, { "mid", -1.5f }, { "high", 2.0f } }),
                                          makeSlot (2, "comp", { { "threshold", -18.0f }, { "ratio", 2.0f }, { "attack", 20.0f },
                                                                 { "release", 150.0f }, { "makeup", 1.0f } }) }) });
          } },

        //--- Kanal / enstrüman zincirleri -------------------------------------
        { "Channel Strip", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "filter", { { "cutoff", 80.0f }, { "mode", 1.0f } }),
                              makeSlot (2, "comp", { { "threshold", -24.0f }, { "ratio", 3.0f }, { "attack", 5.0f },
                                                     { "release", 120.0f }, { "makeup", 4.0f } }),
                              makeSlot (3, "eq3", { { "low", 1.0f }, { "lowfreq", 120.0f },
                                                    { "mid", 2.0f }, { "midfreq", 3000.0f },
                                                    { "high", 2.0f }, { "highfreq", 10000.0f } }) }) });
          } },

        { "Vocal Chain", []
          {
              return makeRack ({
                  makeBand (1, 120.0f,   { makeSlot (1, "filter", { { "cutoff", 100.0f }, { "mode", 1.0f } }) }),
                  makeBand (2, 8000.0f,  { makeSlot (2, "comp", { { "threshold", -24.0f }, { "ratio", 3.0f }, { "attack", 5.0f },
                                                                  { "release", 120.0f }, { "makeup", 4.0f } }),
                                           makeSlot (3, "eq3", { { "low", 1.0f }, { "lowfreq", 120.0f },
                                                                 { "mid", 2.0f }, { "midfreq", 3000.0f } }) }),
                  makeBand (3, 20000.0f, { makeSlot (4, "eq3", { { "high", 2.0f }, { "highfreq", 10000.0f } }) }) });
          } },

        { "Drum Bus", []
          {
              return makeRack ({
                  makeBand (1, 150.0f,   { makeSlot (1, "comp", { { "threshold", -22.0f }, { "ratio", 3.0f }, { "attack", 20.0f },
                                                                  { "release", 150.0f }, { "makeup", 2.0f } }),
                                           makeSlot (2, "eq3", { { "low", 2.0f }, { "lowfreq", 70.0f } }) }),
                  makeBand (2, 6000.0f,  { makeSlot (3, "comp", { { "threshold", -18.0f }, { "ratio", 4.0f }, { "attack", 10.0f },
                                                                  { "release", 80.0f }, { "makeup", 2.0f } }),
                                           makeSlot (4, "eq3", { { "mid", -1.0f }, { "midfreq", 400.0f } }) }),
                  makeBand (3, 20000.0f, { makeSlot (5, "eq3", { { "high", 2.0f }, { "highfreq", 10000.0f } }),
                                           makeSlot (6, "width", { { "width", 120.0f } }) }) });
          } },

        { "Master Polish", []
          {
              return makeRack ({
                  makeBand (1, 120.0f,   { makeSlot (1, "eq3", { { "low", 1.0f }, { "lowfreq", 80.0f } }) }),
                  makeBand (2, 10000.0f, { makeSlot (2, "comp", { { "threshold", -14.0f }, { "ratio", 2.0f }, { "attack", 30.0f },
                                                                  { "release", 250.0f }, { "makeup", 1.0f } }),
                                           makeSlot (3, "eq3", { { "mid", -1.0f }, { "midfreq", 400.0f } }) }),
                  makeBand (3, 20000.0f, { makeSlot (4, "eq3", { { "high", 1.5f }, { "highfreq", 12000.0f } }),
                                           makeSlot (5, "limiter", { { "ceiling", -0.7f }, { "release", 120.0f } }) }) });
          } },

        { "Bass Management", []
          {
              return makeRack ({
                  makeBand (1, 200.0f,  { makeSlot (1, "width", { { "mono", 1.0f } }),
                                          makeSlot (2, "comp", { { "threshold", -24.0f }, { "ratio", 4.0f }, { "attack", 20.0f },
                                                                 { "release", 150.0f }, { "makeup", 2.0f } }) }),
                  makeBand (2, 5000.0f, { makeSlot (3, "comp", { { "threshold", -20.0f }, { "ratio", 2.0f }, { "attack", 15.0f },
                                                                 { "release", 120.0f }, { "makeup", 1.0f } }) }),
                  makeBand (3, 20000.0f, { makeSlot (4, "eq3", { { "high", 1.0f }, { "highfreq", 8000.0f } }) }) });
          } },

        { "Wide & Air", []
          {
              return makeRack ({
                  makeBand (1, 150.0f,   { makeSlot (1, "width", { { "mono", 1.0f } }) }),
                  makeBand (2, 5000.0f,  { makeSlot (2, "width", { { "width", 120.0f } }) }),
                  makeBand (3, 20000.0f, { makeSlot (3, "eq3", { { "high", 3.0f }, { "highfreq", 10000.0f } }) }) });
          } },

        //--- Uzamsal / efekt zincirleri ---------------------------------------
        { "Dub Chamber", []
          {
              return makeRack ({
                  makeBand (1, 200.0f,   { makeSlot (1, "filter", { { "cutoff", 150.0f }, { "mode", 1.0f } }) }),
                  makeBand (2, 5000.0f,  { makeSlot (2, "delay", { { "time", 500.0f }, { "feedback", 60.0f }, { "mix", 30.0f },
                                                                  { "lowcut", 250.0f }, { "highcut", 4000.0f } }) }),
                  makeBand (3, 20000.0f, { makeSlot (3, "reverb", { { "size", 80.0f }, { "decay", 5.0f },
                                                                    { "predelay", 40.0f }, { "damping", 60.0f },
                                                                    { "lowcut", 300.0f }, { "mix", 35.0f } }) }) });
          } },

        { "Tape Echo Rack", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "drive", { { "drive", 6.0f }, { "character", 1.0f }, { "tone", -10.0f } }),
                              makeSlot (2, "delay", { { "time", 380.0f }, { "feedback", 45.0f }, { "mix", 30.0f },
                                                     { "lowcut", 150.0f }, { "highcut", 3500.0f } }),
                              makeSlot (3, "eq3", { { "low", -1.0f }, { "lowfreq", 100.0f },
                                                    { "high", -2.0f }, { "highfreq", 8000.0f } }) }) });
          } },

        { "Lo-Fi Chain", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "filter", { { "cutoff", 6000.0f }, { "resonance", 15.0f } }),
                              makeSlot (2, "drive", { { "drive", 12.0f }, { "character", 2.0f }, { "tone", -20.0f },
                                                     { "mix", 70.0f }, { "output", -4.0f } }),
                              makeSlot (3, "eq3", { { "low", 2.0f }, { "lowfreq", 100.0f },
                                                    { "mid", -3.0f }, { "midfreq", 800.0f },
                                                    { "high", -6.0f }, { "highfreq", 10000.0f } }) }) });
          } },

        { "Radio Voice", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "filter", { { "cutoff", 300.0f }, { "mode", 1.0f } }),
                              makeSlot (2, "comp", { { "threshold", -28.0f }, { "ratio", 4.0f }, { "attack", 5.0f },
                                                     { "release", 100.0f }, { "makeup", 5.0f } }),
                              makeSlot (3, "eq3", { { "low", -9.0f }, { "lowfreq", 120.0f },
                                                    { "mid", 3.0f }, { "midfreq", 2000.0f },
                                                    { "high", -5.0f }, { "highfreq", 8000.0f } }) }) });
          } },

        { "Night Drive", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "filter", { { "cutoff", 5000.0f }, { "resonance", 20.0f } }),
                              makeSlot (2, "drive", { { "drive", 8.0f }, { "character", 0.0f }, { "tone", -10.0f },
                                                     { "mix", 50.0f }, { "output", -1.0f } }),
                              makeSlot (3, "delay", { { "time", 500.0f }, { "feedback", 50.0f }, { "mix", 30.0f },
                                                     { "lowcut", 200.0f }, { "highcut", 4000.0f }, { "pingpong", 1.0f } }) }) });
          } },

        //--- Bus / master zincirleri ------------------------------------------
        { "EDM Master", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "comp", { { "threshold", -14.0f }, { "ratio", 2.0f }, { "attack", 20.0f },
                                                     { "release", 180.0f }, { "makeup", 1.0f } }),
                              makeSlot (2, "eq3", { { "low", 1.0f }, { "lowfreq", 80.0f },
                                                    { "mid", -1.0f }, { "midfreq", 500.0f },
                                                    { "high", 2.0f }, { "highfreq", 10000.0f } }),
                              makeSlot (3, "limiter", { { "input", 3.0f }, { "ceiling", -0.5f }, { "release", 80.0f } }) }) });
          } },

        { "Acoustic Glue", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "comp", { { "threshold", -22.0f }, { "ratio", 2.0f }, { "attack", 25.0f },
                                                     { "release", 200.0f }, { "makeup", 2.0f } }),
                              makeSlot (2, "eq3", { { "low", -1.0f }, { "lowfreq", 80.0f },
                                                    { "mid", -1.0f }, { "midfreq", 300.0f },
                                                    { "high", 2.0f }, { "highfreq", 10000.0f } }),
                              makeSlot (3, "reverb", { { "size", 35.0f }, { "decay", 1.0f }, { "predelay", 15.0f },
                                                       { "damping", 50.0f }, { "lowcut", 100.0f }, { "mix", 15.0f } }) }) });
          } },

        { "Synth Wide", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "width", { { "width", 140.0f } }),
                              makeSlot (2, "delay", { { "time", 375.0f }, { "feedback", 35.0f }, { "mix", 25.0f },
                                                     { "lowcut", 150.0f }, { "highcut", 6000.0f }, { "pingpong", 1.0f } }),
                              makeSlot (3, "reverb", { { "size", 70.0f }, { "decay", 4.0f }, { "predelay", 30.0f },
                                                       { "damping", 40.0f }, { "lowcut", 200.0f }, { "mix", 25.0f } }) }) });
          } },

        { "Piano Room", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "comp", { { "threshold", -20.0f }, { "ratio", 2.5f }, { "attack", 20.0f },
                                                     { "release", 220.0f }, { "makeup", 2.0f } }),
                              makeSlot (2, "eq3", { { "low", 1.0f }, { "lowfreq", 100.0f },
                                                    { "mid", -1.5f }, { "midfreq", 500.0f },
                                                    { "high", 2.0f }, { "highfreq", 8000.0f } }),
                              makeSlot (3, "reverb", { { "size", 40.0f }, { "decay", 1.5f }, { "predelay", 15.0f },
                                                       { "damping", 45.0f }, { "lowcut", 100.0f }, { "mix", 18.0f } }) }) });
          } },

        { "Guitar Bus", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "comp", { { "threshold", -18.0f }, { "ratio", 3.5f }, { "attack", 8.0f },
                                                     { "release", 100.0f }, { "makeup", 2.0f } }),
                              makeSlot (2, "eq3", { { "low", -1.0f }, { "lowfreq", 100.0f },
                                                    { "mid", 2.0f }, { "midfreq", 2000.0f },
                                                    { "high", 1.0f }, { "highfreq", 8000.0f } }),
                              makeSlot (3, "delay", { { "time", 420.0f }, { "feedback", 35.0f }, { "mix", 20.0f },
                                                     { "lowcut", 150.0f }, { "highcut", 5000.0f } }) }) });
          } },

        { "Choir Space", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "eq3", { { "low", 1.0f }, { "lowfreq", 150.0f },
                                                    { "mid", -1.0f }, { "midfreq", 800.0f },
                                                    { "high", 2.0f }, { "highfreq", 10000.0f } }),
                              makeSlot (2, "reverb", { { "size", 90.0f }, { "decay", 8.0f }, { "predelay", 50.0f },
                                                       { "damping", 50.0f }, { "lowcut", 150.0f }, { "mix", 35.0f } }) }) });
          } },

        { "Mid/Side Master", []
          {
              return makeRack ({
                  makeBand (1, 20000.0f,
                            { makeSlot (1, "eq8", { { "b1on", 1.0f }, { "b1type", 0.0f }, { "b1freq", 120.0f },
                                                    { "b1slope", 1.0f }, { "b1stereo", 2.0f },
                                                    { "b4on", 1.0f }, { "b4type", 2.0f }, { "b4freq", 1000.0f },
                                                    { "b4gain", 1.0f }, { "b4q", 1.0f }, { "b4stereo", 1.0f },
                                                    { "b7on", 1.0f }, { "b7type", 4.0f }, { "b7freq", 10000.0f },
                                                    { "b7gain", 2.0f }, { "b7stereo", 2.0f },
                                                    { "output", -0.5f } }) }) });
          } },
    };
}
