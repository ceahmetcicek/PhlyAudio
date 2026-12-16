#include "ModuleRandomizer.h"

#include <cmath>

namespace phly::core
{
namespace
{
    /** Üretecin HİÇ dokunmadığı parametreler.

        - `output`: seviye kullanıcınındır; fikir üretmek kulak patlatmamalı.
        - susturma/baypas türü anahtarlar: rastgele "mute" açmak sesi
          tamamen keser — ölçümde `gain` modülü bu yüzden sessiz çıkıyordu.
          Bunlar fikir değil, kontrol anahtarıdır. */
    bool isUntouched (const juce::String& id)
    {
        return id == "output"
            || id.equalsIgnoreCase ("mute")
            || id.equalsIgnoreCase ("bypass")
            || id.equalsIgnoreCase ("solo");
    }

    /** Aralığın kendi eğrisi üzerinden, uçlardan kaçınarak seçer. */
    float pickContinuous (const ParamDescriptor& descriptor, juce::Random& random)
    {
        auto low = 0.08f;
        auto high = 0.92f;

        // "mix" türü parametrelerde ne tam kuru ne tam ıslak: ikisi de
        // "efekt çalışmıyor" ya da "kullanılamaz" demek.
        if (descriptor.id.containsIgnoreCase ("mix"))
        {
            low = 0.15f;
            high = 0.85f;
        }

        // Rezonans / Q: ucta bir filtre kendi kendine otmeye baslar. Olcumde
        // EQ8'in cikis tepesi 47.8'e ciktigi patch'lerin sebebi Q = 18'di.
        if (descriptor.id.endsWithIgnoreCase ("q") || descriptor.name.equalsIgnoreCase ("Q")
            || descriptor.id.containsIgnoreCase ("resonance"))
        {
            low = 0.2f;
            high = 0.55f;
        }

        const auto isDecibels = descriptor.unitLabel == "dB";

        if (isDecibels && descriptor.bipolar)
        {
            // Kesme/yükseltme kazancı (ör. EQ bantları): orta bölgeden
            // seçilir. Sekiz bant birden uca giderse çıkış patlıyordu
            // (ölçüm: EQ8 tepe 47.8). Fikir üretmek seviye yarışı değildir.
            low = 0.39f;
            high = 0.61f;
        }
        else if (isDecibels && descriptor.range.start <= -40.0f)
        {
            // −∞ … +X dB türü kazanç: alt uç sessizliktir, oraya düşülmez.
            low = 0.55f;
            high = 0.95f;
        }

        const auto proportion = low + (high - low) * random.nextFloat();
        return descriptor.range.convertFrom0to1 (proportion);
    }
}

//==============================================================================
std::map<juce::String, float> ModuleRandomizer::generate (const ModuleType& type,
                                                          const std::map<juce::String, float>& current,
                                                          Mode mode, float amount,
                                                          juce::Random& random)
{
    std::map<juce::String, float> values;
    const auto variation = juce::jlimit (0.05f, 1.0f, amount);

    for (const auto& descriptor : type.params)
    {
        if (isUntouched (descriptor.id))
            continue;

        const auto clamp = [&descriptor] (float value)
        {
            return juce::jlimit (descriptor.range.start, descriptor.range.end, value);
        };

        if (mode == Mode::randomize)
        {
            switch (descriptor.kind)
            {
                case ParamKind::Selector:
                    values[descriptor.id] = (float) random.nextInt (juce::jmax (1, descriptor.choices.size()));
                    break;

                case ParamKind::Toggle:
                    values[descriptor.id] = random.nextFloat() < 0.5f ? 1.0f : 0.0f;
                    break;

                case ParamKind::Knob:
                default:
                    values[descriptor.id] = clamp (pickContinuous (descriptor, random));
                    break;
            }

            continue;
        }

        //--- vary: mevcut değerin etrafında sapma -----------------------------
        const auto found = current.find (descriptor.id);
        const auto base = found != current.end() ? found->second : descriptor.defaultValue;

        if (descriptor.kind != ParamKind::Knob)
        {
            // Ayrık değer küçük olasılıkla değişir; yoksa "vary" karakteri
            // baştan yazardı.
            if (random.nextFloat() < 0.12f * variation)
                values[descriptor.id] = descriptor.kind == ParamKind::Toggle
                                            ? (random.nextFloat() < 0.5f ? 1.0f : 0.0f)
                                            : (float) random.nextInt (juce::jmax (1, descriptor.choices.size()));

            continue;
        }

        // Sapma ORAN uzayında yapılır: logaritmik aralıklarda da dengeli
        // (100 Hz civarında ±%18, 10 kHz civarında da ±%18 "hissi").
        const auto baseProportion = descriptor.range.convertTo0to1 (clamp (base));
        const auto spread = 0.18f * variation;
        const auto moved = juce::jlimit (0.0f, 1.0f,
                                         baseProportion + (random.nextFloat() * 2.0f - 1.0f) * spread);

        values[descriptor.id] = clamp (descriptor.range.convertFrom0to1 (moved));
    }

    return values;
}

void ModuleRandomizer::removeExcluded (std::map<juce::String, float>& values,
                                       const std::set<juce::String>& excluded)
{
    for (const auto& id : excluded)
        values.erase (id);
}
} // namespace phly::core
