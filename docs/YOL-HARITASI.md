# PhlyAudio Yol Haritası

> Kapsam disiplini: bir aşama bitmeden sıradakine geçilmez; her sürüm kalite
> çıtasını (bkz. `MARKA-KITABI.md` §4) karşılar.

## ✅ Aşama 0 — Altyapı

Repo, JUCE 9.0.4 (sürüme sabit), CMake + Visual Studio, derle/kur/doğrula
betikleri, AGPLv3 lisans.

## ✅ Aşama 1 — v0.1 PhlyGain (boru hattı kanıtı)

DSP (gain + yumuşatma + durum kaydı), geçici arayüz, pluginval 5 + Ableton
testi → ✅

## ✅ Aşama 2 — v0.2 Marka arayüzü

"Carbon & Ember" tasarım dili, PhlyKnob, marka şeridi, film greni → ✅

## ✅ Aşama 3 — v0.3: Polarity invert + seviye göstergesi

- ✅ Polarity invert (Ø) — "gain × (−1)"; aynı yumuşatıcıdan geçer (tık yok)
- ✅ Çıkış seviye göstergesi (PhlyMeter) + Ø düğmesi (PhlyToggle)
- ✅ Windows derlemesine `/utf-8` (Türkçe UI metinleri için)
- Not: "In/Out ayrı gain" bilinçli olarak eklenmedi — matematiksel olarak
  tek gain'e eşdeğer; odaklı modül ilkesi (bkz. `KARAR-GUNLUGU.md`)
- Sıradaki: birim test altyapısı + pluginval CI kapısı (yayın hazırlığında),
  arayüz mikro rötuşları (ör. Shift ile ince ayar) — kullanıcı geri bildirimi

## ✅ Aşama 3b — v0.4: −∞ aralığı + Mute + İngilizce arayüz

- ✅ Gain aralığı **−∞ (taban) … +24 dB**; 0 dB knob'un tam ortasında (skew);
  taban değer tam sessizlik (gain = 0)
- ✅ **Mute** düğmesi (Ø'nin yanında) — 20 ms yumuşatmalı, tık yok
- ✅ Arayüz dili **İNGİLİZCE** (evrensel marka kararı); `Ø`/`∞` sembolleri kod
  noktasından üretilir → kodlama bozulması imkânsız
- Sıradaki: Ableton testi → mikro rötuşlar (Shift/klavye) ya da yayın
  hazırlığı — kullanıcı geri bildirimi

## ✅ Aşama 3c — v0.5: Değer girişi + Shift ince ayar + ölçeklenen pencere

- ✅ Sağ tık → değer girme balonu (CallOutBox) — "-6.5", "-inf dB" destekli
- ✅ Shift = ince ayar (×0.1); geçiş anında değer atlamaz
- ✅ Ölçeklenebilir pencere: referans tasarımdan oranlı ölçek (0.8×–2.0×),
  en-boy oranı kilitli, markalı köşe tutamacı
- ✅ Kullanıcı Ableton testi: "10 numara 5 yıldız"
- Sıradaki: mikro rötuşlar ya da ikinci modül — yayın hazırlığı şimdilik
  parkta

## ✅ Aşama 3d — v0.6: Marka tipografisi (Manrope)

- ✅ Font: **Manrope** (statik 400/700, OFL) plugin'in içine gömülü —
  sistem fontundan bağımsız, her makinede aynı görünüm
  (bkz. `MARKA-KITABI.md` §Tipografi)
- ✅ Tüm arayüz + tooltip balonu marka fontuyla; tek kaynak `phly::ui::font()`
- ✅ Doğrulama: `tools/fontcheck` (mürekkep sayımı + PNG kanıtı)
- ✅ Kurulum yapıldı (v0.6.0, 19 Ekim)
- ✅ Kullanıcı Ableton testi: "Ableton'da güzeldi"
- Sıradaki: mikro rötuşlar ya da ikinci modül — yayın hazırlığı parkta

## 📦 Aşama 4 — Yayın (şimdilik beklemede — kullanıcı kararı, 2026-10-19)

- GitHub public repo + yeşil CI (yerel öncül hazır: `scripts/verify.ps1` —
  derleme + uyarı + testler + pluginval; CI'da aynı adımlar koşturulacak)
- Paketli sürümler (VST3 + standalone) ve kurulum rehberi
- Patreon sayfası + ilk tanıtım
- Sürüm 1.0 kimliği burada duyurulur

## 🧩 Aşama 5 — İkinci plugin + ortak kütüphane (tamamlandı ✅)

- ✅ Kategori kararı (19 Ekim, kullanıcı): **PhlyWidth** — stereo genişlik
  aracı (width + mono + L/R swap); L/R swap buraya yerleşir
  (bkz. `KARAR-GUNLUGU.md`)
- ✅ 5a — Ortak kütüphane: `modules/phly_ui` doğdu (tema, PhlyKnob,
  PhlyLookAndFeel, marka fontu `PhlyUiAssets`); PhlyGain linkli — davranış
  değişmedi (pluginval 5 + GUI SUCCESS)
- ✅ 5a+ — Ortak editör iskeleti: `PhlyEditorBase` (ölçekleme, film greni,
  marka satırı, tooltip) + PhlyKnob değer göstergesi genellemesi; PhlyGain
  birebir aynı görünümle taşındı
- `modules/phly_core`: bilinçle ertelendi — gerçek paylaşılan DSP ihtiyacı
  doğunca kurulacak (test altyapısı da oraya) → ✅ Aşama 7a'da kuruldu (19 Ekim)
- ✅ 5b — PhlyWidth iskeleti (v0.1.0): plugin hedefi + DSP (mid/side width,
  mono, L/R swap) + parametreler + ilk markalı arayüz; pluginval yeşil
- ✅ Kurulum + Ableton testi (19 Ekim; kullanıcı: "güzeldi")
- ✅ 5c — İlk cila: swap yumuşatma (**v0.1.1**) — L/R geçişi tıksız;
  pluginval yeşil
- 💡 Açık fikir (v0.2 adayı): seviye/korelasyon göstergesi

## ✅ Aşama 6 — Üçüncü modül: PhlyFilter (tamamlandı — 19 Ekim)

- ✅ Kapsam (kullanıcı onayı, 19 Ekim): cutoff (20 Hz–20 kHz, log) +
  resonance (%0–%100); **LP + HP** modları — BP odak ilkesi gereği v0.2 adayı
- ✅ 6a — İskelet (v0.1.0): TPT durum-değişken filtre (Zavalishin; 12 dB/oct,
  yüksek rezonansta kararlı) + parametreler (cutoff/resonance/mode) + marka
  arayüzü (ilk iki-knob düzeni + LP/HP mod düğmeleri); pluginval (strictness 5,
  GUI) SUCCESS; kuruldu
- ✅ 6b — Ableton testi: kullanıcı onayı — "şu an her şey okey" (19 Ekim)

## ✅ Aşama 7 — PhlyNest: seri zincir host (v0.1, tamamlandı — 19 Ekim)

İlk **host** ürün: modülleri içine alıp zincirleyen rack. Kararlar ve kapsam
için bkz. `KARAR-GUNLUGU.md` (19 Ekim). Mimari: modüller derlenir; VST3
barındırma yok.

- ✅ 7a — `modules/phly_core` kuruldu: modül kontratı (`PhlyModule.h`) + 3
  modülün çekirdeği (Gain/Width/Filter); plugin'ler ince kabuğa dönüştü,
  davranış/sürümler sabit — "bir modül, iki yer"in ilk taşı tamam
  (pluginval ×3 SUCCESS + görsel doğrulama; 19 Ekim)
- ✅ 7b — Ses motoru (`RackEngine`) kuruldu: seri zincir (maks 8); yapı
  değişimleri (ekle/çıkar/sırala/bypass) 20 ms crossfade ile çalarken tıksız
  ve kilitsiz; başsız test 21/21 + pluginval SUCCESS; zincir "RACK" durum
  ağacında projeyle kaydediliyor (19 Ekim)
- ✅ 7c — Rack arayüzü: modül paleti (tıkla/sürükle), 8 yuvallı yatay sinyal
  zinciri, 100x300 kartlar (parametreden üretilen knob/toggle/seçici +
  BYPASS), kart sıralama, boş yuvalar + Ember ekleme imleci; yapı sürümü +
  20 Hz tazeleme (19 Ekim)
- ✅ 7d — Ableton testi: kullanıcı onayı — "test okey" (19 Ekim); durum
  kaydı DAW projesiyle doğrulandı
- Geri bildirim: yazılar çok küçük (okunurluk) + Multipass tarzı çok bantlı
  yapı isteği → sıradaki işler

## 🎚️ Aşama 8 — PhlyNest v0.2: çok bantlı rack (Multipass tarzı)

Kullanıcı isteği (7d geri bildirimi): "Multipass gibi multiband". Karar:
PhlyNest'in kendisi çok bantlı olur; tek bant = v0.1 seri rack (bkz.
`KARAR-GUNLUGU.md`, 19 Ekim).

- ✅ 8a — Okunurluk (**v0.1.1**): orantılı knob çizimi (tek başına
  plugin'ler birebir aynı), kartlar 108×340 + knob adları, büyük başlıklar;
  0 dB artık "+0.00"
- ✅ 8b — Çok bant (**v0.2.0**): 1–5 bant, LR4 crossover + allpass eşleme
  (toplam düz), bant başına zincir + S/M, canlı crossover sürükleme, bant
  ekle/sil, kartı banda bırakma; v0.1 projeleri tek banda taşınır; motor
  testi 45/45 + durum testi 51/51 + etkileşim testi + pluginval SUCCESS;
  kuruldu
- ✅ 8c — Kullanıcı Ableton testi (v0.2.0): "hepsi güzel"; iki istek →
  8d
- ✅ 8d — **v0.2.1**: FILTER modu seçicisi yanmaz, yazısı Low-pass ↔
  High-pass değişir; bant başına modül sınırı kaldırıldı (kaydırılabilir
  zincir); kuruldu
- ✅ 8e — Kullanıcı Ableton testi (20 Ekim, toplu onay: "hepsi güzel gibi")
- 💡 Sonraki adaylar: ~~bant kaldırmada onay/undo~~ (→ v0.4.0),
  ~~spektrum göstergesi~~ (→ v0.4.0), ~~bant çıkış kazancı~~ (→ v0.5.0),
  ~~çıkış spektrumu~~ (→ v0.5.0), makrolar + modül parametrelerinin DAW
  otomasyonu (kullanıcı kararı bekliyor)

## 🗜️ Aşama 9 — Dördüncü modül: PhlyComp (kompresör)

- ✅ Karar (kullanıcı, 20 Ekim): yeni modül → **Compressor**
- ✅ 9a — **PhlyComp v0.1.0**: feed-forward kompresör (stereo linked tepe,
  6 dB yumuşak diz, attack/release, makeup) + GR göstergesi
  (`PhlyReductionMeter`, phly_ui); tek başına plugin (3×2 ızgara)
- ✅ 9b — **PhlyNest v0.3.0**: COMP kartı — çok sütunlu kart desteği
  (`cardColumns`), kartta canlı GR göstergesi; motor testi 59/59,
  pluginval 5 plugin SUCCESS; kuruldu
- ✅ 9c — Kullanıcı Ableton testi (20 Ekim, toplu onay)
- ✅ 9d — **PhlyNest v0.4.0**: geri al / yinele (UNDO/REDO düğmeleri +
  Ctrl+Z/Ctrl+Y); bant silme artık geri alınabilir
- ✅ 9e — **PhlyNest v0.4.0**: bant şeridinin arkasında canlı giriş
  spektrumu (8192 FFT, log eksen, +4.5 dB/oct eğim); durum testi 71/71,
  pluginval 5 plugin SUCCESS; kuruldu
- ✅ 9g — **PhlyNest v0.5.0**: bant çıkış kazancı (BAND OUT, −24…+12 dB)
  + çıkış spektrumu (giriş/çıkış iki eğri); motor 65/65, durum 80/80,
  pluginval 5 plugin SUCCESS; kuruldu
- ✅ 9f — Kullanıcı Ableton testi (20 Ekim, toplu onay)

## 🎛️ Aşama 10 — Beşinci modül: PhlyEQ3 (basit EQ)

- ✅ Karar (kullanıcı, 20 Ekim): basit EQ, 3 bant + frekans; ad **PhlyEQ3**;
  ikinci (gelişmiş) EQ planlı → ad olarak "PhlyEQ" ayrıldı
- ✅ 10a — **PhlyEQ3 v0.1.0**: TPT raf/çan (Simper SVF), 0 dB'de
  örnek-örnek passthrough; çift yönlü kazanç yayları (`bipolar` ipucu);
  tek başına plugin (3×2 ızgara)
- ✅ 10b — **PhlyNest v0.6.0**: EQ3 kartı; motor testi 75/75, 6 plugin
  pluginval SUCCESS; kuruldu
- ✅ 10c — Kullanıcı Ableton testi (20 Ekim, toplu onay)
- ✅ Gelişmiş EQ → Aşama 11 (**PhlyEQ8**)

## 📈 Aşama 11 — Altıncı modül: PhlyEQ8 (Pro-Q / EQ Eight tarzı)

- ✅ Karar (kullanıcı, 20 Ekim): ad **PhlyEQ8**, referans Pro-Q 4 / EQ Eight
- ✅ 11a — **PhlyEQ8 v0.1.0**: 8 bant (6 tip), tıksız açma/tip geçişi,
  sesle birebir tepki eğrisi + sürüklenebilir noktalar; ortak panel
  (`Eq8Panel`) + `PhlyParamAccess` + `PhlyValueBox`
- ✅ 11b — **PhlyNest v0.7.0**: EQ8 özel kartı (`CustomCards`), düzenleme
  jesti (bir sürükleme = bir geri alma adımı); motor 86/86, durum 84/84,
  7 plugin pluginval SUCCESS; kuruldu
- ✅ 11d — **PhlyEQ8 v0.2.0**: 24/48 dB/oct kesme eğimleri (Butterworth
  kademeleri, eğri = ölçüm) + ekranda canlı giriş/çıkış spektrumu
  (spektrum sınıfları `phly_core`'a taşındı); motor 93/93; kuruldu
- ✅ 11e — **PhlyEQ8 v0.3.0** (+ PhlyNest v0.7.1): bant başına stereo modu
  (Stereo / Mid / Side / Left / Right), nokta rozetleri; motor 104/104
- ✅ 11c — Kullanıcı Ableton testi (20 Ekim, toplu onay)
- 💡 Sonraki adaylar: PhlyNest EQ8 kartında spektrum (modül örneği başına
  tap), Mid/Side ayrı eğrileri, dinamik bantlar

## 💾 Aşama 12 — Preset sistemi (tüm plugin'ler)

- ✅ Karar (kullanıcı, 20 Ekim): preset sistemi şimdi, hepsine
- ✅ 12a — `phly_core/PresetManager` (fabrika + kullanıcı `.phlypreset`
  dosyaları, değişiklik işareti, ad durumda) + `phly_ui/PhlyPresetBar`
  (marka satırında ◀ ad ▶ + menü)
- ✅ 12b — 7 plugin'de fabrika presetleri; PhlyNest'te preset yükleme tek
  UNDO adımı; durum testi 100/100; kuruldu
- ✅ 12c — Kullanıcı Ableton testi (20 Ekim, toplu onay)
- ✅ 12d — Synth dışı 11 plugin'de **330 fabrika preseti** (Init +
  kategorili paket); mevcut presetler korundu, `NestStateTest` 147/147
- 💡 Sonraki: preset etiketleri/kategorileri, A/B karşılaştırma

## 🔥 Aşama 13 — Yedinci modül: PhlyDrive (satürasyon)

- ✅ Karar (kullanıcı, 20 Ekim): yeni modül → **Drive / satürasyon**
- ✅ 13a — **PhlyDrive v0.1.0**: 4x oversampling içinde drive → karakter
  eğrisi → DC engeli → ton (tilt) → kuru/ıslak harman → çıkış. Tube
  (asimetrik tanh, çift harmonik), Tape (atan, tek harmonik), Hard (sert
  kırpma); karakter geçişi iki eğrinin 20 ms harmanı. Tek başına plugin
  (4 knob + karakter radyo düğmeleri) + presetler + snapshot aracı
- ✅ 13b — **PhlyNest v0.9.0**: palete DRIVE (2 sütunlu kart); motor
  111/111 (şeffaflık, harmonikler, sınır, oversampling, mix 0, tıksız geçiş)
- ✅ 13c — Kullanıcı Ableton testi (20 Ekim, toplu onay)

## 🎧 Aşama 14 — Sekizinci modül: PhlyDelay (stereo gecikme)

- ✅ Karar (kullanıcı, 20 Ekim): yeni modül → **Delay**
- ✅ 14a — **PhlyDelay v0.1.0**: 1–2000 ms kesirli okuma (“bant makarası”
  gibi kayan time), feedback, geri besleme döngüsünde low/high cut,
  ping-pong, mix. Tek başına plugin (5 knob + PING PONG) + presetler +
  snapshot aracı
- ✅ 14b — **PhlyNest v0.10.0**: palete DELAY (3 sütunlu kart); ParamIndex
  sırası hatası düzeltildi ve kalıcı “modül kontratı” testi eklendi; motor
  128/128
- ✅ 14c — Kullanıcı Ableton testi (20 Ekim, toplu onay)

## 🌊 Aşama 15 — Dokuzuncu modül: PhlyVerb (algoritmik reverb)

- ✅ Karar (kullanıcı, 20 Ekim): yeni modül → **Reverb**
- ✅ 15a — **PhlyVerb v0.1.0**: 8 hatlı geri beslemeli gecikme ağı (FDN,
  Hadamard), 4 kademe difüzör, pre-delay, damping, low cut, stereo width,
  kuru/ıslak mix. Tek başına plugin (7 knob) + presetler + snapshot aracı
- ✅ 15b — **PhlyNest v0.11.0**: palete VERB (4 sütunlu kart); 9 modül
  sığsın diye palet çip yüksekliği/aralığı uyarlandı; motor 136/136,
  durum 103/103 (reverb slot kaydı dahil)
- ✅ 15c — Kullanıcı Ableton testi (20 Ekim, toplu onay)
- 💡 Sonraki adaylar: reverb modları (plate/hall/room), kuyruk modülasyonu,
  shimmer, daha uzun pre-delay; delay’de tempo senkronu

## 🌀 Aşama 15.5 — PhlyMotion A1-A3 (modülasyon motoru + durum)

- ✅ A1 — `phly_core::Modulation`: 4 LFO (6 dalga, free/sync, fade-in,
  bipolar/unipolar), 1 envelope follower, 4 makro API'si, 32 route,
  invert/exp eğri, 20 ms route yumuşatması. `ModulationTest` 71/71.
- ✅ A2 — `Module` taban + normalize ofset; `RackEngine` 64 örnekli
  kuantumda route uygular; bant çıkış kazancı modüle edilir; host transport
  (BPM/PPQ/playing) bağlandı. `RackEngineTest` 147/147.
- ✅ A3 — `MotionState.h` ile `MOTION` ağacı; 4 makro APVTS parametresi;
  proje/preset kaydı; undo/redo; `NEST` preset biçimi (eski `RACK`
  presetleri uyumlu). `NestStateTest` 126/126.
- ✅ Kod commit'leri: `1b3a651`, `766f5d8`, `506e162`; tam derleme 0 uyarı;
  PhlyNest pluginval strictness 5 SUCCESS; snapshot GEÇTİ.
- ✅ A4 — MOTION şeridi: LFO/ENV çipleri (canlı değerli), sürükle-bırak +
  "çipe tıkla sonra knob'a tıkla", 4 makro knob'u, route sayacı/CLEAR;
  kartta modülasyon halkası ve sağ tık derinlik menüsü; route API'si
  (durum testi 147/147).
- ✅ A5 — `MotionInspector` (LFO/ENV ayarları) + envelope'un bant girişine
  bağlanması (motor testi 150/150).
- ✅ A6 — yayın doğrulaması geldi: 0 uyarı, beş başsız test takımı yeşil,
  12 plugin pluginval strictness 5 SUCCESS; **PhlyNest 0.12.0** (modülasyon
  uçtan uca kullanılabilir). ⏳ Kullanıcı Ableton testi bekliyor.

## 🧱 Aşama 15.6 — Onuncu modül: PhlyLimit (tavan koruyucu)

Kullanıcının istediği dört yeni plugin'in sonuncusu (Drive, Delay, Verb
tamamlanmıştı).

- ✅ **PhlyLimit v0.1.0**: giriş kazancı, ceiling, release, Clean/Warm
  karakter, kazanç azaltımı göstergesi.
- ✅ Bilinçli karar: **lookahead yok** — rack'te modül gecikmesi telafi
  edilmediği için bantlar arası faz bozulmazdı. Tavanı kırpıcı garantiye
  alır (örnek-örnek `|çıkış| <= ceiling`).
- ✅ PhlyNest'te LIMIT kartı (2 sütun + GR göstergesi); motor testi
  159/159.
- ⏳ Kullanıcı Ableton testi.

## 🎹 Aşama 17 — İlk enstrüman: PhlySynth (subtraktif sentez)

- ✅ Karar (kullanıcı, 21 Ekim): yeni ürün → **PhlySynth**; ilk enstrüman,
  subtraktif / sanal analog. Ürün adları ne olduğunu söyler: **PhlySynth**
  (subtraktif), **PhlyWave** (wavetable), **PhlyFM** (FM), **PhlyHybrid**
  (hibrit).
- ✅ 17a — `phly_core::SynthEngine` + `SynthVoice` + polyBLEP osilatör:
  8 ses, 2 osilatör (Sine/Triangle/Saw/Pulse; oktav, detune, seviye, pulse
  width), gürültü, 24 dB LP/HP filtre (iki kademe TPT SVF; cutoff, rezonans,
  zarf miktarı, filtre ADSR), amp ADSR, ses başına LFO (4 dalga; cutoff/pitch),
  glide, pitch bend ±2 st, velocity, 20 ms yumuşatma, çıkış soft limiti.
  29 parametre tek doğruluk kaynağından (`getParamType()`) üretilir.
- ✅ 17b — **PhlySynth v0.1.0** (VST3 + Standalone): 1000×620 Carbon & Ember
  arayüz; canlı çıkış osiloskobu (`SpectrumTap`), OSC/NOISE, FILTER,
  AMP ENV, FILTER ENV, LFO, OUT bölümleri, 5 oktav ekran klavyesi,
  55 fabrika preseti (Init + Bass/Lead/Pad/Keys/Pluck/Brass/FX/Sequence).
- ✅ 17c — `SynthEngineTest` **34/34** (parametre sözleşmesi, sessizlik,
  akort, polifoni/stealing, tık ölçümü, filtre LP/HP, dört dalga, soft limit,
  osiloskop tap'i); pluginval strictness 5 (GUI dahil) **SUCCESS**; snapshot
  görsel kontrolü.
- ✅ 17d — Kullanıcı Ableton testi (21 Ekim): **"10 numara beş yıldız"**.
  Sonraki mikro cila adayları: ses karakteri, klavye odağı, osiloskop.
- ✅ 17e — Preset paketi: 55 fabrika preseti (kategorili) + `SynthPresetTest`
  **278/278** (yükleme, ad, değişiklik yok, duyulabilir çıkış, soft limit).
  v0.2a'da 4 Analog Core preseti eklendi → **59 preset / 298 kontrol**.

## 🎛️ Aşama 18 — PhlySynth v0.2 Analog Core (devam ediyor)

- ✅ 18a — Çekirdek: 3 osilatör + sub (square/sine, -1/-2 oktav), çift filtre
  (A/B; LP24/HP24/BP12/Notch), seri/paralel routing, filtre drive, 44
  parametre. Eski presetler varsayılanlarla aynı sesi korur.
- ✅ 18b — SYNTH arayüzü 1180×760: OSC1/2/3 + SUB + NOISE, FILTER A/B,
  AMP/FILTER ENV, LFO, OUT, 5 oktav klavye. 4 Analog Core preseti.
- ✅ 18c — `SynthEngineTest` **34/34** (OSC3/sub akort, Filter B
  seri/paralel, BP/Notch), `SynthPresetTest` **298/298**, 12 pluginval
  strictness 5 (GUI dahil) SUCCESS. v0.2a VST3 kuruldu; commit `5dd4736`.
- ✅ 18d — LFO2, mod ADSR, 8 slotlu mod matrisi, unison 1–4, mono/legato,
  analog drift, hard sync/ring mod; testler + arayüz (v0.2b–v0.2d).
- ✅ 18e — Kullanıcı Ableton testi + onay; commit.
- ✅ 18f — v0.3 FX Rack (seri pedalboard + ortak kartlar), v0.4 ARP,
  v0.5 analog karakter (doyumlu filtre, üstel zarflar, ses kartı toleransı).
- ✅ 18g — **v0.6 fikir üreteci**: `SynthRandomizer` + `RANDOM` / `VARY`
  düğmeleri; sınırlı rastgelelik (output/arp dokunulmaz). `SynthEngineTest`
  **83/83**, tam doğrulama 828 kontrol, 12 pluginval strictness 5.
- ✅ 18h — **v0.6 ses kalitesi**: DC engelleyici (dar pulse ortalaması
  -0.27 → -0.0011; kuyruk tam 0), polifoni çalınması testi. `SynthEngineTest`
  **85/85**, tam doğrulama 830 kontrol, 12 pluginval strictness 5.
- ✅ 18i — **v0.6 stereo yayılım**: `stereoSpread` (%0–100, varsayılan 0);
  unison katmanları ±0.9, ses başına sabit ±0.35 konum. 0'da çıkış birebir
  eskisi. `SynthEngineTest` **88/88**, tam doğrulama 833 kontrol.
- ⛔ 18j — **hard sync minBLEP**: denendi, ölçümde aliasing artırdı
  (−20.6 → −19.2 dB); mevcut polyBLEP zaten kenarı düzeltiyor → geri alındı.
- ✅ 18k — **Randomizer kalite kapısı**: üretilen 40 patch render edilip
  ölçüldü; 3'ü sessizdi. Tutarlılık geçişi eklendi → 40/40 duyulur
  (−42.1 … −9.1 dB). `SynthEngineTest` **92/92**.
- ✅ 18l — **Filtre tepki eğrisi**: iki filtrenin birlikte tepkisi analitik
  çiziliyor (seri çarpım / paralel toplam, faz dahil, 24 dB'de LP/HP kare);
  zarf açıkkenki bant soluk ikinci eğri. Yalnızca ilgili parametre değişince
  yeniden çizim.
- ✅ 18m — **VARY kalite kapısı**: aynı duyulurluk ölçümü iki tabandan 48
  varyasyon için de çalışıyor (en sessiz −20.6 dB, sessiz 0). Ölçüm tek bir
  `renderLevel` lambda'sında; `SynthEngineTest` **94/94**.
- ✅ 18n — **ARP piano roll**: son 64 nota olayı halka tamponda; eskiden
  yeniye sütunlar, en yeni vurgulu, oktav etiketleri. Ses yolu değişmedi.
- ✅ 18o — **FX DAW otomasyonu**: 6 yuva × 8 parametre = 48 sabit host
  parametresi; hedefler zincirden atanır, ses iş parçacığı atomiklerden
  okur. `SynthPresetTest` 368 → 380; tam doğrulama 851 kontrol.
- ✅ 18p — **v0.7 step sequencer**: 16 adım (2×8), kök = tutulan en alçak
  nota, adım başına ±24 yarım ton ve aç/kapat; aynı rate/gate/swing/hold.
  34 parametre listenin sonuna eklendi (84 → 118). **4 Sequence preseti**
  (Pulse Steps, Octave Runner, Seq Bass, Glass Steps). `SynthEngineTest`
  **98/98**, `SynthPresetTest` **408/408**; tam doğrulama 883 kontrol,
  12 pluginval strictness 5.
- ✅ 18q — **v0.7.1 Rastgelelikten çıkarma**: knob sağ tık menüsünden
  parametre RANDOM/VARY'den çıkarılır; liste kimlik düzeyinde, APVTS
  dışında (`RANDOM` düğümü) — preset göstergesi kirlenmez, proje kaydıyla
  taşınır, eski projede temizlenir. `SynthEngineTest` **105/105**,
  `SynthPresetTest` **420/420**; tam doğrulama 902 kontrol.

## 🎹 Aşama 18 — İkinci enstrüman: PhlyWave (wavetable)

- ✅ Karar: PhlySynth'ten sonra ikinci enstrüman **PhlyWave**; ad ilkesi aynı
  (ne olduğunu söyleyen ad). Ses motoru yine `phly_core`'da yaşar: plugin
  kabuğundan bağımsız, başsız test edilebilir.
- ✅ 18a — `phly::wave_dsp::WavetableBank` + `WavetableOscillator`: 8 kare
  (Sine → Triangle → Saw → Square → Hollow → Vocal → Metallic → Glass),
  her kare 11 mip seviyesinde band-limitli (512 → 1 harmonik), 2048 örneklik
  tablo + lineer interpolasyon; `position` 20 ms yumuşatılır (kare geçişi tık
  yapmaz); mip seviyesi frekansa göre seçilir (yüksek notada aliasing yok).
- ✅ 18b — `phly::core::WaveEngine` + `WaveVoice`: 8 ses, 2 wavetable osilatör
  (position / oktav / fine / seviye), sub, gürültü, drive'lı 24 dB LP/HP +
  12 dB BP/Notch filtre (cutoff, rezonans, zarf miktarı, key track, velocity),
  filtre + amp ADSR, LFO (cutoff / pitch / position), glide, unison 1–4
  (sesin içinde katman), stereo yayılım, çıkış soft limiti. 35 parametre tek
  doğruluk kaynağından (`WaveEngine::getParamType()`).
- ✅ 18c — **PhlyWave v0.1.0** (VST3 + Standalone): 1180×720 Carbon & Ember
  arayüz; canlı osiloskop, 5 oktav ekran klavyesi, RND / VARY fikir üreteci,
  24 fabrika preseti (Init + Pad / Keys / Bass / Lead / Pluck / FX).
- ✅ 18d — `WaveEngineTest` **24/24** (parametre sözleşmesi, sessizlik, akort,
  8 kare, filtre LP/HP, polifoni, soft limit, osiloskop tap'i); `verify.ps1`
  `-Only PhlyWave` eşlemesi eklendi.
- ✅ 18e — pluginval strictness 5 (GUI dahil): **SUCCESS**.
- ⏳ Kullanıcı DAW (Ableton) testi.

## 🌌 Aşama 16+ — Modüler Ekosistem (büyük hedef)

Amaç: Kilohearts (Phase Plant / Multipass / Snap Heap) tarzı modülerlik —
"birinin içinde diğerini kullanma" (ilk adım: PhlyNest, Aşama 7).

- **Modüller:** küçük, odaklı işlemciler (ör. PhlyGain) — hem bağımsız
  plugin hem host içinde birim (betimleyici isimler)
- **Sonraki host'lar:** çok bantlı host (Multipass tarzı) → ✅ PhlyNest
  v0.2'de gerçekleşti (Aşama 8); sentezci → ✅ ilk adım **PhlySynth v0.1**
  (Aşama 17); ileride Phase Plant tarzı hibrit/modüler enstrüman
- **Mimari:** markaya özel hafif modül protokolü (PhlyNest ile kanıtlanıyor);
  modülasyon çekirdeği → ✅ PhlyMotion A1-A3 (motor + durum); arayüz A4-A5'te
  (preset sistemi → ✅ Aşama 12)

## Açık Sorular

- [x] Markaya özel font paketlemesi → ✅ **v0.6: Manrope** (statik 400/700,
  gömülü; bkz. `MARKA-KITABI.md` §Tipografi)
- [ ] macOS/AU zamanlaması
- [x] İkinci plugin kategorisi → ✅ **PhlyWidth** (stereo genişlik, 19 Ekim)
- [x] Üçüncü modül → ✅ **PhlyFilter** (Aşama 6; cutoff + resonance, 19 Ekim)
- [x] Dördüncü modül → ✅ **PhlyComp** (Aşama 9; kompresör, 20 Ekim)
- [x] Kullanıcının istediği dört yeni plugin → ✅ PhlyDrive, PhlyDelay,
  PhlyVerb, PhlyLimit (Aşama 13-15.6; 20-21 Ekim)
- [x] Beşinci modül → ✅ **PhlyEQ3** (Aşama 10; basit 3 bant EQ, 20 Ekim)
- [x] Gelişmiş EQ → ✅ **PhlyEQ8** (Aşama 11; 8 bant parametrik, 20 Ekim)
- [x] Yedinci modül → ✅ **PhlyDrive** (Aşama 13; satürasyon, 20 Ekim)
- [x] Sekizinci modül → ✅ **PhlyDelay** (Aşama 14; stereo gecikme, 20 Ekim)
- [x] Dokuzuncu modül → ✅ **PhlyVerb** (Aşama 15; algoritmik reverb, 20 Ekim)
- [x] İlk enstrüman → ✅ **PhlySynth** (Aşama 17; subtraktif synth, 21 Ekim)
