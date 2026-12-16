#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include "Modulation.h"

//==============================================================================
/**
    PhlyMotion durum ağacı ↔ çekirdek durumu dönüşümü.

    `parameters.state` içinde `RACK`'in kardeşi olan `MOTION` düğümü tek
    doğruluk kaynağıdır. Bu dosya yalnızca ağacı okur/yazar; motor, undo ve
    APVTS köprüsü `PhlyNestProcessor` içindedir.

    Biçim (plan §4.5):
        MOTION (version, routeCount)
          SOURCE id=1..4 type=lfo shape=... rate=... sync=... ...
          SOURCE id=5 type=envelope bandUid=... attack=... ...
          ROUTE source=... targetUid=... param=... bandGain=... depth=...
                invert=... curve=linear|exp

    Eski projelerde MOTION yoksa boş durum kabul edilir; ses değişmez.
*/
namespace phlynest::motion
{
//==============================================================================
inline juce::String shapeToString (phly::core::LfoShape shape)
{
    switch (shape)
    {
        case phly::core::LfoShape::triangle:   return "triangle";
        case phly::core::LfoShape::sawUp:      return "sawUp";
        case phly::core::LfoShape::sawDown:    return "sawDown";
        case phly::core::LfoShape::square:     return "square";
        case phly::core::LfoShape::sampleHold: return "sampleHold";
        case phly::core::LfoShape::sine:
        default:                               return "sine";
    }
}

inline phly::core::LfoShape shapeFromString (const juce::String& text)
{
    const auto value = text.trim().toLowerCase().replaceCharacter (' ', '_');

    if (value == "triangle")   return phly::core::LfoShape::triangle;
    if (value == "sawup" || value == "saw_up" || value == "saw") return phly::core::LfoShape::sawUp;
    if (value == "sawdown" || value == "saw_down")             return phly::core::LfoShape::sawDown;
    if (value == "square")     return phly::core::LfoShape::square;
    if (value == "samplehold" || value == "sample_hold"
        || value == "sample_&_hold" || value == "sample&hold" || value == "s&h")
        return phly::core::LfoShape::sampleHold;

    return phly::core::LfoShape::sine;
}

inline juce::String divisionToString (phly::core::SyncDivision division)
{
    switch (division)
    {
        case phly::core::SyncDivision::eighth:            return "1/8";
        case phly::core::SyncDivision::eighthTriplet:     return "1/8T";
        case phly::core::SyncDivision::sixteenth:         return "1/16";
        case phly::core::SyncDivision::half:              return "1/2";
        case phly::core::SyncDivision::bar:               return "1 bar";
        case phly::core::SyncDivision::quarterTriplet:    return "1/4T";
        case phly::core::SyncDivision::sixteenthTriplet:  return "1/16T";
        case phly::core::SyncDivision::quarter:
        default:                                          return "1/4";
    }
}

inline phly::core::SyncDivision divisionFromString (const juce::String& text)
{
    const auto value = text.trim().toLowerCase().replaceCharacter (' ', '_');

    if (value == "1/8" || value == "eighth")          return phly::core::SyncDivision::eighth;
    if (value == "1/8t" || value == "eighthtriplet")  return phly::core::SyncDivision::eighthTriplet;
    if (value == "1/16" || value == "sixteenth")      return phly::core::SyncDivision::sixteenth;
    if (value == "1/2" || value == "half")            return phly::core::SyncDivision::half;
    if (value == "1_bar" || value == "bar")           return phly::core::SyncDivision::bar;
    if (value == "1/4t" || value == "quartertriplet") return phly::core::SyncDivision::quarterTriplet;
    if (value == "1/16t" || value == "sixteenthtriplet")
        return phly::core::SyncDivision::sixteenthTriplet;

    return phly::core::SyncDivision::quarter;
}

//==============================================================================
inline juce::ValueTree makeSourceTree (int id)
{
    juce::ValueTree source ("SOURCE");
    source.setProperty ("id", id, nullptr);

    if (id >= 1 && id <= phly::core::numLfos)
    {
        source.setProperty ("type", "lfo", nullptr);
        source.setProperty ("shape", "sine", nullptr);
        source.setProperty ("rate", 0.5, nullptr);
        source.setProperty ("sync", false, nullptr);
        source.setProperty ("division", "1/4", nullptr);
        source.setProperty ("phase", 0.0, nullptr);
        source.setProperty ("fade", 0.0, nullptr);
        source.setProperty ("bipolar", true, nullptr);
    }
    else
    {
        source.setProperty ("type", "envelope", nullptr);
        source.setProperty ("bandUid", 0, nullptr);
        source.setProperty ("attack", 10.0, nullptr);
        source.setProperty ("release", 200.0, nullptr);
        source.setProperty ("sensitivity", 0.0, nullptr);
        source.setProperty ("gain", 1.0, nullptr);
    }

    return source;
}

/** Boş MOTION ağacı: 4 LFO + 1 envelope, route yok. */
inline juce::ValueTree makeDefaultTree()
{
    juce::ValueTree tree ("MOTION");
    tree.setProperty ("version", 1, nullptr);
    tree.setProperty ("routeCount", 0, nullptr);

    for (int i = 0; i < phly::core::numLfos; ++i)
        tree.appendChild (makeSourceTree (phly::core::lfoSourceId (i)), nullptr);

    tree.appendChild (makeSourceTree (phly::core::envelopeSourceId), nullptr);
    return tree;
}

/** Çekirdek durumunu MOTION ağacına yazar (makrolar APVTS'te kalır). */
inline juce::ValueTree toTree (const phly::core::ModulationState& state)
{
    const auto clean = state.sanitised();

    juce::ValueTree tree ("MOTION");
    tree.setProperty ("version", 1, nullptr);
    tree.setProperty ("routeCount", clean.numRoutes, nullptr);

    for (int i = 0; i < phly::core::numLfos; ++i)
    {
        const auto& lfo = clean.lfos[(size_t) i];

        juce::ValueTree source ("SOURCE");
        source.setProperty ("id", phly::core::lfoSourceId (i), nullptr);
        source.setProperty ("type", "lfo", nullptr);
        source.setProperty ("shape", shapeToString (lfo.shape), nullptr);
        source.setProperty ("rate", (double) lfo.rateHz, nullptr);
        source.setProperty ("sync", lfo.sync, nullptr);
        source.setProperty ("division", divisionToString (lfo.division), nullptr);
        source.setProperty ("phase", (double) lfo.phase, nullptr);
        source.setProperty ("fade", (double) lfo.fadeInSeconds, nullptr);
        source.setProperty ("bipolar", lfo.bipolar, nullptr);
        tree.appendChild (source, nullptr);
    }

    {
        const auto& envelope = clean.envelope;

        juce::ValueTree source ("SOURCE");
        source.setProperty ("id", phly::core::envelopeSourceId, nullptr);
        source.setProperty ("type", "envelope", nullptr);
        source.setProperty ("bandUid", envelope.bandUid, nullptr);
        source.setProperty ("attack", (double) envelope.attackMs, nullptr);
        source.setProperty ("release", (double) envelope.releaseMs, nullptr);
        source.setProperty ("sensitivity", (double) envelope.sensitivityDb, nullptr);
        source.setProperty ("gain", (double) envelope.gain, nullptr);
        tree.appendChild (source, nullptr);
    }

    for (int i = 0; i < clean.numRoutes; ++i)
    {
        const auto& route = clean.routes[(size_t) i];

        juce::ValueTree node ("ROUTE");
        node.setProperty ("source", route.sourceId, nullptr);
        node.setProperty ("targetUid", route.targetUid, nullptr);
        node.setProperty ("param", route.paramIndex, nullptr);
        node.setProperty ("bandGain", route.targetIsBandGain, nullptr);
        node.setProperty ("depth", (double) route.depth, nullptr);
        node.setProperty ("invert", route.invert, nullptr);
        node.setProperty ("curve", route.exponential ? "exp" : "linear", nullptr);
        tree.appendChild (node, nullptr);
    }

    return tree;
}

/** MOTION ağacını okur; eksik/bozuk alanlar varsayılan ve kırpılmış olur. */
inline phly::core::ModulationState fromTree (const juce::ValueTree& tree)
{
    phly::core::ModulationState state;

    if (! tree.isValid() || ! tree.hasType ("MOTION"))
        return state.sanitised();

    for (const auto& source : tree)
    {
        if (! source.hasType ("SOURCE"))
            continue;

        const int id = (int) source["id"];
        const auto type = source["type"].toString().trim().toLowerCase();

        if (id >= 1 && id <= phly::core::numLfos
            && (type.isEmpty() || type == "lfo"))
        {
            auto& lfo = state.lfos[(size_t) (id - 1)];
            lfo.shape = shapeFromString (source["shape"].toString());
            lfo.rateHz = (float) (double) source.getProperty ("rate", 0.5);
            lfo.sync = (bool) source.getProperty ("sync", false);
            lfo.division = divisionFromString (source["division"].toString());
            lfo.phase = (float) (double) source.getProperty ("phase", 0.0);
            lfo.fadeInSeconds = (float) (double) source.getProperty ("fade", 0.0);
            lfo.bipolar = (bool) source.getProperty ("bipolar", true);
        }
        else if (id == phly::core::envelopeSourceId)
        {
            auto& envelope = state.envelope;
            envelope.bandUid = (int) source.getProperty ("bandUid", 0);
            envelope.attackMs = (float) (double) source.getProperty ("attack", 10.0);
            envelope.releaseMs = (float) (double) source.getProperty ("release", 200.0);
            envelope.sensitivityDb = (float) (double) source.getProperty ("sensitivity", 0.0);
            envelope.gain = (float) (double) source.getProperty ("gain", 1.0);
        }
    }

    for (const auto& node : tree)
    {
        if (! node.hasType ("ROUTE") || state.numRoutes >= phly::core::maxModulationRoutes)
            continue;

        auto& route = state.routes[(size_t) state.numRoutes];
        route.sourceId = (int) node.getProperty ("source", 1);
        route.targetUid = (int) node.getProperty ("targetUid", 0);
        route.targetIsBandGain = (bool) node.getProperty ("bandGain", false);
        route.paramIndex = (int) node.getProperty ("param", 0);
        route.depth = (float) (double) node.getProperty ("depth", 0.0);
        route.invert = (bool) node.getProperty ("invert", false);

        const auto curve = node["curve"].toString().trim().toLowerCase();
        route.exponential = (curve == "exp" || curve == "exponential");

        ++state.numRoutes;
    }

    return state.sanitised();
}
} // namespace phlynest::motion
