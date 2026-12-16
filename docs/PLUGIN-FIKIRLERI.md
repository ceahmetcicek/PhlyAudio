# PhlyAudio — Plugin Fikirleri

> **Bu dosya senin not defterin.** Aklına gelen plugin fikrini aşağıdaki
> "Senin fikirlerin" bölümüne yaz; biçim önemli değil, tek satır yeter.
> Sıraya aldığımızda fikir "Planlananlar"a taşınır, bitince "Yayında"ya.

---

## Yayında (23 ürün)

| Ürün       | Ne yapar                                                  |
| ---------- | --------------------------------------------------------- |
| PhlyGain   | Gain, polarity, mute, seviye göstergesi                   |
| PhlyWidth  | Stereo genişlik, mono, L/R swap                           |
| PhlyFilter | LP/HP filtre (TPT SVF)                                    |
| PhlyEQ3    | 3 bant EQ (raf / çan / raf)                               |
| PhlyEQ8    | 8 bant parametrik EQ + spektrum                           |
| PhlyComp   | Kompresör (yumuşak diz, GR göstergesi)                    |
| PhlyLimit  | Tavan koruyucu (gecikmesiz)                               |
| PhlyDrive  | Satürasyon (Tube/Tape/Hard, 4x oversampling)              |
| PhlyDelay  | Stereo gecikme (ping-pong, filtreli feedback)             |
| PhlyVerb   | Algoritmik reverb (8 hatlı FDN)                           |
| PhlyNest   | Çok bantlı rack (Multipass tarzı) + PhlyMotion modülasyon |
| PhlySynth  | 8 sesli analog synth + arp + step seq + FX zinciri        |
| PhlyCrush  | Bit crusher + örnekleme hızı düşürme (lo-fi)              |
| PhlyChorus | Koro / ensemble (2-4 ses, Hermite gecikme)                |
| PhlyPhaser | Faz (4/8/12 allpass kademe, rezonanslı geri besleme)      |
| PhlyFlanger| Flanger (kısa gecikme + çift yönlü geri besleme)          |
| PhlyGate   | Gürültü kapısı / expander (stereo bağlı, histerezis)      |
| PhlyTransient | Attack / sustain şekillendirici (çift zarf)            |
| PhlyDeEsser | Tiz bastırıcı (tamamlayıcı LP/HP ayrımı, GR göstergesi)  |
| PhlyTape   | Bant satürasyonu + wow/flutter                            |
| PhlyPitch  | Grenli pitch shifter (±24 yarım ton)                      |
| PhlyConvolve | Konvolüsyon reverb (gömülü IR; standalone'da yükleme)   |
| PhlyMeter  | LUFS / tepe / korelasyon ölçümü (passthrough)             |

---

## Yapım aşamasında

- (şu an boş — sıradaki fikir buraya alınır)

---

## Planlananlar (sıradaki adaylar)

Kısa gerekçeleriyle; sıralama kesin değil.

- (şu an boş — yeni fikirler "Senin fikirlerin" bölümüne yazılır)

---

## Senin fikirlerin

> Buraya yaz. Tek satır yeter; istersen "neden" de ekle, önceliklendirmede
> ona bakarız.

## -kilohearts, xfer, arturia, waves, fabfilter, analog obsession, camelcrusher, soothe2, soundtoys, vallhalla şirketlerinin pluginlerinin kolan alternatiflerini yapmak.

-
-
- ***

## Fikir yazarken işe yarayan sorular

Marka çıtası "özellik sayısı değil, iyi/kullanışlı/güzel" olduğu için
şunlara bakıyoruz:

1. **Hangi işi çözüyor?** ("reverb lazım" değil, "synth pad'lerini
   genişletmek lazım" gibi.)
2. **Tek başına mı, rack birimi mi?** İkisi birden olmalı — ilke bu
   ("bir modül = hem plugin hem PhlyNest kartı").
3. **Ölçülebilir bir kalite iddiası var mı?** (tık yok, aliasing şu kadar,
   gecikme sıfır…) Test yazılabilmeli.
4. **Mevcut çekirdekten ne kadarı kullanılır?** (filtre, EQ, FDN, zarf,
   oversampling zaten var.)

---

## Yeni modül eklerken teknik akış (hatırlatma)

1. `modules/phly_core/XxxModule.h/.cpp` — DSP + `ModuleType` (parametre
   tanımları tek doğruluk kaynağı). **`ParamIndex` sırası `params` sırasıyla
   birebir aynı olmalı.**
2. `modules/phly_core/CMakeLists.txt` — kaynakları ekle.
3. `plugins/PhlyXxx/` — tek başına plugin (CMakeLists + Processor + Editor +
   presetler + snapshot aracı).
4. PhlyNest paleti: `allModuleTypes()` üzerinden kart kendiliğinden gelir;
   özel panel gerekiyorsa `phly_ui/CustomCards.cpp`.
5. `tests/rack_engine` — modülün ses iddialarını ölçen kontroller.
6. `scripts/verify.ps1` ile tam doğrulama; belgeler (`KARAR-GUNLUGU`,
   `YOL-HARITASI`, `README`) güncellenir.
