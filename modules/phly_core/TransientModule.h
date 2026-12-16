#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PhlyModule.h"

namespace phly::core
{
//==============================================================================
/** PhlyTransient'in çekirdeği: attack / sustain şekillendirici.

    Sinyal zinciri:
      algılayıcı (stereo bağlı) -> hızlı + yavaş zarf
      -> attack / sustain kazancı -> hassasiyet kapısı -> çıkış

    - attack:    -100 .. +100 %. Pozitif transientleri (vuruş başlarını)
                 güçlendirir, negatif yumuşatır. Tam ölçek ±12 dB.
    - sustain:   -100 .. +100 %. Kuyrukları / gövdeyi güçlendirir veya
                 kısar. Tam ölçek ±12 dB.
    - sensitivity: -80 .. 0 dB. Bunun altındaki sinyallerde modül nötr
                 kalır (gürültüyü şekillendirmez).
    - output:    -12 .. +12 dB.

    Varsayılan attack/sustain 0: modül sinyale dokunmaz (marka ilkesi).
    Kazanç değişimi örnek başına uygulanır; ayrı bir rampa gerekmez çünkü
    zarf zaten süreklidir. */
class TransientModule final : public Module
{
public:
    enum ParamIndex { attack = 0, sustain, sensitivity, output };

    static const ModuleType& getStaticType();

    TransientModule();
    ~TransientModule() override = default;

    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer) override;

private:
    double currentSampleRate = 44100.0;

    float fastEnvelope = 0.0f;
    float slowEnvelope = 0.0f;
    float activeAmount = 1.0f;

    juce::SmoothedValue<float> outputSmoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransientModule)
};
} // namespace phly::core
