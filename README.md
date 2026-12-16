# PhlyAudio

Sıcak, karakterli ve modern sesler için **ücretsiz, açık kaynak** audio plugin'ler.

PhlyAudio; analog ses karakterini modern teknolojiyle birleştiren, dünyanın her
yerinden prodüktörler için tasarlanmış bir audio yazılım markasıdır. Tüm
ürünler AGPLv3 lisansıyla açık kaynak olarak yayımlanır.

> **English:** PhlyAudio is a free, open-source suite of 24 audio plugins
> (VST3 + standalone, Windows) written in C++ with JUCE — EQs, dynamics,
> modulation, reverb/delay, saturation, a multiband rack (PhlyNest) with a
> modulation system, and two synthesizers (PhlySynth, PhlyWave). All plugins
> share a common DSP core (`phly_core`) and UI library (`phly_ui`).

## Ürünler

| Plugin | Durum | Açıklama |
|---|---|---|
| **PhlyGain** | Geliştiriliyor (v0.7) | Odaklı gain modülü — −∞…+24 dB, polarity invert (Ø), mute, seviye göstergesi; ölçeklenebilir, Shift ince ayarlı, sağ tıkla değer girişli Carbon & Ember arayüzü; gömülü marka fontu (Manrope) |
| **PhlyWidth** | Geliştiriliyor (v0.2) | Stereo genişlik modülü — width (%0–%200), mono, L/R swap; ortak Carbon & Ember arayüzü |
| **PhlyFilter** | Geliştiriliyor (v0.2) | Odaklı filtre modülü — cutoff (20 Hz–20 kHz, log), resonance (%0–%100), LP/HP modları; ortak Carbon & Ember arayüzü |
| **PhlyEQ3** | Geliştiriliyor (v0.2) | Basit 3 bant EQ — LOW raf / MID çan / HIGH raf, her bantta kazanç (±12 dB) + frekans; 0 dB'de sese dokunmaz; ortak Carbon & Ember arayüzü |
| **PhlyEQ8** | Geliştiriliyor (v0.4) | 8 bant parametrik EQ (Pro-Q / EQ Eight tarzı) — Low/High Cut (12/24/48 dB/oct), Low/High Shelf, Bell, Notch; bant başına Stereo/Mid/Side/Left/Right; sürüklenebilir noktalı tepki eğrisi + canlı spektrum; tıksız bant açma ve tip geçişi; ortak Carbon & Ember arayüzü |
| **PhlyLimit** | Geliştiriliyor (v0.1) | Tavan koruyucu — giriş kazancı, ceiling, release, Clean/Warm karakter; gecikmesiz (rack dostu), çıkış tavanı örnek-örnek garanti; kazanç azaltımı göstergesi |
| **PhlyFlanger** | Geliştiriliyor (v0.1) | Flanger — 0.3-10 ms taban gecikme, rate/depth, **çift yönlü** geri besleme (±%95; eksi = içi boş karakter), stereo yayılım, mix; Hermite kesirli gecikme; mix %0'da sinyale dokunmaz |
| **PhlyPhaser** | Geliştiriliyor (v0.1) | Faz — 4/8/12 allpass kademe, rate/depth/centre, rezonanslı geri besleme (%95'te bile doyumla kararlı), stereo yayılım, mix; mix %0'da sinyale dokunmaz |
| **PhlyChorus** | Geliştiriliyor (v0.1) | Koro / ensemble — 2-4 ses, faz kaydırılmış LFO'lar, rate/depth, stereo yayılım, paralel mix; Hermite kesirli gecikme (modülasyonda tiz kaybı yok); mix %0'da sinyale dokunmaz |
| **PhlyCrush** | Geliştiriliyor (v0.1) | Lo-fi bozma — bit derinliği (1–16, kesirli), örnekleme hızı düşürme (100 Hz–48 kHz, örnek-tut), giriş drive, ton (24 dB/okt alçak geçiren), paralel mix; 16 bit + tam hızda **sinyale dokunmaz** |
| **PhlyComp** | Geliştiriliyor (v0.2) | Odaklı kompresör modülü — threshold, ratio, attack, release, makeup; yumuşak diz, stereo bağlı algılama, kazanç azaltımı göstergesi; ortak Carbon & Ember arayüzü |
| **PhlyGate** | Geliştiriliyor (v0.1) | Gürültü kapısı / expander — threshold, range (−80…0 dB; 0 dB'de tamamen şeffaf), attack, hold, release, yalnızca algılayıcıya uygulanan yan zincir yüksek geçiren, çıkış kazancı; stereo bağlı algılama, sabit 3 dB histerezis, kazanç azaltımı göstergesi; ortak Carbon & Ember arayüzü |
| **PhlyTransient** | Geliştiriliyor (v0.1) | Transient şekillendirici — attack / sustain (±%100), hassasiyet (−80…0 dB), çıkış; çift hızlı/yavaş zarf, 0'da sesi değiştirmez; ortak Carbon & Ember arayüzü |
| **PhlyDeEsser** | Geliştiriliyor (v0.1) | Tiz bastırıcı — 2–12 kHz ayrım, threshold, range (0–24 dB; 0 dB'de şeffaf), attack/release, çıkış, Listen (yalnızca HF bandı); tamamlayıcı LP/HP ayrımı, kazanç azaltımı göstergesi; ortak Carbon & Ember arayüzü |
| **PhlyTape** | Geliştiriliyor (v0.1) | Bant satürasyonu — 0–24 dB drive (0 dB'de şeffaf), tone tilt, wow/flutter, mix, çıkış; yumuşak doyum + modülasyonlu kesirli gecikme; ortak Carbon & Ember arayüzü |
| **PhlyPitch** | Geliştiriliyor (v0.1) | Grenli pitch shifter — ±24 yarım ton, ±100 sent, pencere, tone, mix, çıkış; 0'a yakın kaydırmada baypas (gecikme/comb yok); ortak Carbon & Ember arayüzü |
| **PhlyConvolve** | Geliştiriliyor (v0.1) | Konvolüsyon reverb — deterministik 0.85 s gömülü oda IR'ı, mix, pre-delay, low/high cut, width, çıkış; standalone'da LOAD IR; sıfır gecikmeli convolution; ortak Carbon & Ember arayüzü |
| **PhlyMeter** | Geliştiriliyor (v0.1) | Ölçüm — LUFS (integrated / short-term / momentary), örnek tepe, stereo korelasyon, hedef LUFS çizgisi; ses yolunu değiştirmez |
| **PhlyDrive** | Geliştiriliyor (v0.1) | Analog karakterli satürasyon — Tube / Tape / Hard eğrileri, 0–24 dB drive, tone tilt, paralel mix, çıkış kazancı; 4x oversampling; tıksız karakter geçişi; ortak Carbon & Ember arayüzü |
| **PhlyDelay** | Geliştiriliyor (v0.1) | Stereo gecikme — 1–2000 ms (bant makarası gibi kayan okuma), feedback, tekrar döngüsünde low/high cut, ping-pong, mix; ortak Carbon & Ember arayüzü |
| **PhlyVerb** | Geliştiriliyor (v0.1) | Algoritmik reverb — 8 hatlı FDN, size/decay/pre-delay/damping/low cut/width/mix; kuru sinyalde gecikme yok; ortak Carbon & Ember arayüzü |
| **PhlyNest** | Geliştiriliyor (v0.12) | Çok bantlı rack (Multipass tarzı) — 1–5 bant (Linkwitz-Riley crossover, sürüklenebilir), her bantta kendi sınırsız modül zinciri (Gain/Width/Filter/EQ3/EQ8/Comp/Gate/Drive/Delay/Verb/Limit/Crush/Chorus/Phaser/Flanger/Transient/DeEsser/Tape/Pitch/Convolve/Meter) + Solo/Mute + çıkış kazancı; paletten sürükle-bırak, sıralama, kart başına bypass, kartı başka banda taşıma, canlı giriş/çıkış spektrumu, geri al / yinele; **PhlyMotion** modülasyon sistemi (4 LFO + envelope follower + 4 makro, 32 rota, kart üstü halkalar, sağ tıkla derinlik, kaynak ayar penceresi); ortak Carbon & Ember arayüzü |
| **PhlyWave** | Geliştiriliyor (v0.1) | İkinci enstrüman — 8 sesli **wavetable** sentez: 8 kareli band-limitli tablo (Sine → Triangle → Saw → Square → Hollow → Vocal → Metallic → Glass; `position` ile kareler arası çapraz geçiş), iki osilatör + sub + gürültü, drive'lı 24 dB LP/HP ve 12 dB BP/Notch filtre, filtre + amp ADSR, LFO (cutoff/pitch/position), glide, unison 1–4, stereo yayılım, soft limit; canlı osiloskop + 5 oktav ekran klavyesi; 24 fabrika preseti; ortak Carbon & Ember arayüzü |
| **PhlySynth** | Geliştiriliyor (v0.9) | İlk enstrüman - 8 sesli subtraktif sentez (analog karakter: doyumlu filtre + üstel zarflar): 3 osilatör + sub (Sine/Triangle/Saw/Pulse, oktav/detune/mix), gürültü, çift filtre (A/B; LP24/HP24/BP12/Notch, seri/paralel, drive, klavye takibi) + filtre zarfı, amp ADSR, 2 LFO (host tempoya kilitlenebilir: 1/1–1/32 + üçlemeler; bipolar/unipolar), mod ADSR, 8 slotlu mod matrisi, unison 1–4, poly/mono/legato, analog drift, hard sync/ring mod, **stereo yayılım** (Spread, varsayılan 0); glide, pitch bend; **RANDOM / VARY fikir üreteci** (sınırlı rastgelelik: çıkış seviyesi ve arp durumu korunur; knob'a sağ tıkla parametreyi üreteçten çıkarma); **200 fabrika preseti** (8'i step sequencer deseniyle); SYNTH/MOD/**ARP**/**FX** sekmeleri (ARP: 6 desen, 1/1–1/32 + üçlemeler, 1–4 oktav, gate, swing, hold; host tempoya kilitli, transport dururken serbest çalar; **16 adımlık step sequencer** — SEQ açıkken arp deseninin yerine çalar, kök en alçak tutulan nota, adım başına ±24 yarım ton ve aç/kapat, aynı rate/gate/swing) (FX: synth sonrası seri pedalboard — paletten sürükle-bırak ile sınırsız PhlyAudio modülü, tıksız ekleme/sıralama, preset ve projeyle birlikte kaydedilir); canlı filtre tepki eğrisi (iki filtre + seri/paralel birlikte), canlı çıkış osiloskobu, filtre tepki eğrisi + 5 oktav ekran klavyesi; 1180×760 ortak Carbon & Ember arayüzü |

Tüm plugin'lerde **fikir üreteci** var: marka satırında **RND / VARY** düğmeleri ve yüzdeli sapma kutusu; knob'a sağ tıklayıp bir parametreyi *Exclude from Random/Vary* ile sabitleyebilirsiniz (tercih kalıcıdır). Üreteç çıkış kazancına ve susturma anahtarlarına dokunmaz.

Tüm plugin'lerde **preset sistemi** var: marka satırında ◀ ad ▶ çubuğu,
kategorili menü (PhlySynth: Bass / Lead / Pad / Keys / Pluck / Brass / FX …),
fabrika presetleri ve kullanıcı presetleri
(`%APPDATA%\PhlyAudio\Presets\<Plugin>\*.phlypreset`). Fabrika paketi
(Init dahil): PhlyGain 21, PhlyWidth 24, PhlyFilter 31, PhlyComp 30,
PhlyGate 22, PhlyTransient 17, PhlyDeEsser 17, PhlyTape 17, PhlyPitch 17,
PhlyConvolve 17, PhlyMeter 6, PhlyEQ3 32, PhlyEQ8 37, PhlyDrive 36,
PhlyDelay 33, PhlyVerb 35, PhlyLimit 29, PhlyCrush 30, PhlyChorus 24,
PhlyPhaser 22, PhlyFlanger 22, PhlyNest 22, PhlySynth 200, PhlyWave 24.

## Tasarım Dili

PhlyAudio arayüzleri **"Phly Carbon"** (koyu, sıcak-gri zemin) ve
**"Phly Ember"** (sıcak amber vurgu) paletiyle başlar:

- *Analog sıcaklık:* lamba parıltısını andıran vurgu rengi ve yumuşak parıltılar
- *Modern hassasiyet:* net geometri, gömülü Manrope tipografisi, az ama öz gösterge
- *Evrensel dil:* tüm arayüz metinleri İngilizce (bkz. MARKA-KITABI)

Palet ve tipografi tanımları: `modules/phly_ui/PhlyTheme.h`
Tamamı ve marka kuralları: [`docs/MARKA-KITABI.md`](docs/MARKA-KITABI.md)

## Belgeler

- [`docs/MARKA-KITABI.md`](docs/MARKA-KITABI.md) — marka kimliği, tasarım dili, kalite çıtası
- [`docs/YOL-HARITASI.md`](docs/YOL-HARITASI.md) — yol haritası (v0.6 → modüler ekosistem)
- [`docs/YAYIN-KONTROL-LISTESI.md`](docs/YAYIN-KONTROL-LISTESI.md) — yayın adımları (installer, VirusTotal, GitHub Release, Patreon)
- [`docs/PLUGIN-FIKIRLERI.md`](docs/PLUGIN-FIKIRLERI.md) — plugin fikir defteri

## Depo Yapısı

- `plugins/PhlyGain/` — odaklı gain modülü (DSP + arayüz)
- `plugins/PhlyWidth/` — stereo genişlik modülü (v0.2)
- `plugins/PhlyFilter/` — filtre modülü (v0.2)
- `plugins/PhlyComp/` — kompresör modülü (v0.2)
- `plugins/PhlyGate/` — gürültü kapısı modülü (v0.1)
- `plugins/PhlyTransient/` — transient şekillendirici (v0.1)
- `plugins/PhlyDeEsser/` — tiz bastırıcı (v0.1)
- `plugins/PhlyTape/` — bant satürasyonu (v0.1)
- `plugins/PhlyPitch/` — pitch shifter (v0.1)
- `plugins/PhlyConvolve/` — konvolüsyon reverb (v0.1)
- `plugins/PhlyMeter/` — ölçüm (LUFS / tepe / korelasyon) (v0.1)
- `plugins/PhlyCrush/` — lo-fi bit crusher (v0.1)
- `plugins/PhlyChorus/` — koro / ensemble (v0.1)
- `plugins/PhlyPhaser/` — faz modülü (v0.1)
- `plugins/PhlyFlanger/` — flanger modülü (v0.1)
- `plugins/PhlyLimit/` — tavan koruyucu (v0.1)
- `plugins/PhlyEQ3/` — basit 3 bant EQ modülü (v0.2)
- `plugins/PhlyEQ8/` — 8 bant parametrik EQ (v0.4)
- `plugins/PhlyDrive/` — satürasyon modülü (v0.1)
- `plugins/PhlyDelay/` — stereo gecikme modülü (v0.1)
- `plugins/PhlyVerb/` — algoritmik reverb modülü (v0.1)
- `plugins/PhlyNest/` — çok bantlı rack host'u (v0.12; bant şeridi + rack arayüzü + ses motoru + presetler + PhlyMotion modülasyonu)
- `plugins/PhlyWave/` — wavetable enstrümanı (v0.1; WaveEngine + arayüz + presetler)
- `plugins/PhlySynth/` - ilk enstrüman (v0.7; subtraktif synth motoru + arayüz + presetler + FX zinciri + arpeggiator/step sequencer + fikir üreteci)
- `modules/phly_core/` — ortak DSP çekirdeği (modül kontratı + Gain/Width/Filter/EQ3/EQ8/Comp/Gate/Drive/Delay/Verb/Limit/Crush/Chorus/Phaser/Flanger/Transient/DeEsser/Tape/Pitch/Convolve/Meter modülleri + SynthEngine + WaveEngine + spektrum analizörü + modülasyon)
- `modules/phly_ui/` — ortak arayüz kütüphanesi (tema, PhlyKnob, PhlyEditorBase, PhlyReductionMeter, PhlyValueBox, Eq8Panel, **FxRackHost + ModuleCard + palet/zincir bileşenleri**, marka fontu)
- `tests/` — başsız doğrulama testleri (`rack_engine`: PhlyNest ses motoru;
  `nest_state`: PhlyNest durum ağacı + proje kaydı;  `synth_engine`: PhlySynth
  ses motoru; `synth_presets`: PhlySynth fabrika presetleri; `wave_engine`:
  PhlyWave wavetable motoru)
- `docs/` — marka kitabı, yol haritası, yayın kontrol listesi, plugin fikirleri
- `scripts/` — derleme ve kurulum yardımcıları

## Derleme (Windows)

Gereksinimler: Git, CMake ≥ 3.22 ve Visual Studio (C++ masaüstü araçlarıyla).

```powershell
# 1) Yapılandır (ilk seferde JUCE framework'ü otomatik indirilir)
cmake -S . -B build -G "Visual Studio 18 2026" -A x64

# 2) Derle (tüm modüller: VST3 + standalone)
cmake --build build --config Release

# 3) VST3'ü VST klasörüne kur
powershell -ExecutionPolicy Bypass -File scripts\install-vst3.ps1

# 4) Kurulum paketi (.exe) uret - Inno Setup 6 gerekir
powershell -ExecutionPolicy Bypass -File scripts\make-installer.ps1
```

Tek komutla doğrulama (derle + uyarı sayımı + başsız testler + pluginval;
isteğe bağlı kurulum ve `dist/` yenileme):

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify.ps1             # doğrula
powershell -ExecutionPolicy Bypass -File scripts\verify.ps1 -Install    # + kur
powershell -ExecutionPolicy Bypass -File scripts\verify.ps1 -Snapshots  # + arayüz etkileşim testi
powershell -ExecutionPolicy Bypass -File scripts\verify.ps1 -Only PhlySynth  # tek urun
```

Diğer seçenekler: `-Only <urun>` (yalnızca o ürünün testleri + pluginval'i;
ortak kütüphane phly_core/phly_ui değiştiyse kullanmayın), `-Clean` (temiz derleme; uyarı sayımı tüm kaynakları
kapsar), `-SkipPluginval`, `-Pluginval <yol>`. Çıkış kodu 0 = hepsi geçti.

Çıktı dosyaları:

- VST3: `build/plugins/<Modül>/<Modül>_artefacts/Release/VST3/<Modül>.vst3`
- Standalone: `build/plugins/<Modül>/<Modül>_artefacts/Release/Standalone/<Modül>.exe`

## Lisans

GNU Affero General Public License v3 (AGPLv3) — ayrıntılar için `LICENSE`.

Bu proje [JUCE](https://juce.com) framework'ünü kullanır (AGPLv3 uyumlu,
ücretsiz kullanım).
