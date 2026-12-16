# PhlySynth — Analog Flagship ve FX Rack Planı

> **Durum:** Onaylandı — v0.2b tamamlandı (çekirdek + MOD arayüzü); tam
> doğrulama, kurulum ve Ableton onayı sırada ·
> **Hedef:** PhlySynth v0.2 + v0.3 · **Tarih:** 21 Ekim 2026
>
> Bu belge, PhlySynth'i v0.1'deki oynanabilir synth'ten PhlyAudio'nun analog
> amiral gemisine dönüştürme planıdır. Marka kuralları için
> `MARKA-KITABI.md`, kararlar için `KARAR-GUNLUGU.md`, sıralama için
> `YOL-HARITASI.md` bağlayıcıdır.

## 1. Vizyon

**PhlySynth**, PhlyAudio'nun ilk enstrümanı ve **analog amiral gemisi** olacak:
sıcak, karakterli, derin ama elden bırakıldığında da müzik üreten bir
subtraktif synth.

İki ayak:

1. **Analog çekirdek** — üç osilatör, alt osilatör, çift filtre, iki LFO,
   modülasyon matrisi, unison ve analog karakter.
2. **FX sekmesi** — PhlyNest'in modül sistemini kullanan, synth'in arkasına
   serilen PhlyAudio FX zinciri. Kullanıcının yaptığı ve yapacağı her FX
   modülü burada otomatik olarak görünür.

**Ürün ayrımı:**

| Ürün | Rol |
|---|---|
| **PhlySynth** | Analog enstrüman + entegre seri FX zinciri |
| **PhlyNest** | Çok bantlı FX host'u (Multipass tarzı) |
| **PhlyGain / Width / Filter / Comp / EQ3 / EQ8 / Drive / Delay / Verb / Limit** | Hem bağımsız plugin hem iki host'un içinde modül |

Bu, "bir modül, iki yer" felsefesinin en güçlü adımıdır: yeni bir FX modülü
yazıldığında hem PhlyNest paletinde hem PhlySynth'in FX sekmesinde görünür.

## 2. Sürüm planı

### v0.2 — Analog Core

Amaç: PhlySynth'i "oynanabilir"den "amiral gemisi synth"e taşımak.

| Bileşen | Kapsam |
|---|---|
| Osilatörler | ✅ 3 VCO + 1 sub + noise; sine / triangle / saw / pulse; oktav, ince ayar, seviye, pulse width. ✅ OSC2/OSC3 → OSC1 hard sync; OSC1 × OSC2 ring mod (v0.2b; temel faz sıfırlama) |
| Filtre | ✅ Çift filtre (A/B); LP24 / HP24 / BP12 / Notch; cutoff, rezonans, drive; seri / paralel yönlendirme; filtre zarfı miktarı A/B. ✅ Key tracking + velocity (v0.5) |
| Zarflar | ✅ Amp ADSR + Filter ADSR + Mod ADSR. |
| LFO | ✅ LFO1 (4 dalga) + LFO2 (6 dalga, free/retrigger, phase, fade-in). ✅ Tempo sync + bipolar/unipolar (v0.8) |
| Modülasyon | ✅ 8 slotlu matris; kaynaklar: LFO1/2, ENV1/2/3, velocity, mod wheel, aftertouch, key track; hedefler: pitch, OSC seviyeleri, pulse width, filter cutoff/resonance, pan, amp level. ✅ FX parametreleri DAW otomasyonuna açık (v0.7) |
| Ses | ✅ 8 nota polifoni; glide; velocity; pitch bend. ✅ unison 1–4; poly / mono / legato. ✅ velocity → filtre (v0.5) |
| Karakter | ✅ Filtre drive, çıkış satürasyonu, şeffaf soft limit, analog drift (ses başına hafif detune). |
| Arayüz | ✅ 1180×760 SYNTH + MOD sekmeleri; canlı osiloskop; 5 oktav klavye; preset çubuğu. ✅ FX / ARP sekmeleri (v0.3–v0.7) |
| Kalite | ✅ Tık yok; NaN/Inf yok; ses thread'inde ayırma/kilit yok; `SynthEngineTest` 48/48. ✅ pluginval strictness 5; ⏳ Ableton onayı |

**v0.2a durumu (21 Ekim):** 3 osilatör + sub + çift filtre DSP'si (44
parametre), 1180×760 SYNTH arayüzü, 4 yeni Analog Core preseti (toplam 59),
`SynthEngineTest` 34/34, `SynthPresetTest` 298/298, tüm pluginval strictness 5
(GUI dahil) SUCCESS. Sıradaki: v0.2b (LFO2, mod zarfı, mod matrisi, unison,
mono/legato, drift) ve Ableton kullanıcı testi.

**v0.2b durumu (21 Ekim):** 84 parametre; LFO2, mod ADSR, 8 slotlu matris,
unison 1–4, poly/mono/legato, analog drift, hard sync/ring mod ve MOD sekmesi
tamamlandı. 8 yeni presetle toplam 67; `SynthEngineTest` 48/48 (mono retrigger
ve unison geçişi tık testleri dahil), `SynthPresetTest` 338/338. Mono
retrigger 5 ms fade ile tıksız. Tam `verify.ps1`, VST3 kurulumu ve Ableton
onayı sırada. v0.2b'de bilinçli olarak yok: LFO2 tempo sync, bipolar/unipolar,
ayrı filtre key-track miktarı ve velocity eğrisi (v0.4 polish).

**Bilinçli olarak v0.2 dışı:** arpeggiator/sequencer, MPE, gelişmiş makro
sistemi, FX zinciri (v0.3), wavetable/FM (ayrı ürünler).

### v0.3 — FX Rack

Amaç: PhlyNest tarzı FX sekmesini PhlySynth'e getirmek.

| Bileşen | Kapsam |
|---|---|
| Zincir | Synth sonrası **seri** FX zinciri; 12 slot (yumuşak sınır); ekle / sil / sırala / bypass |
| Modüller | Mevcut 10 modülün tamamı: Gain, Width, Filter, Comp, EQ3, EQ8, Drive, Delay, Verb, Limit |
| Arayüz | PhlyNest kart dili: palet, 108×340 kartlar, çok sütunlu kartlar, GR göstergesi, EQ8 özel paneli, sürükle-bırak |
| Durum | `FX` ağacı plugin durumunda ve presetlerde; yapı değişikliklerinde geri al/yinele |
| Kapsam | SYNTH sekmesi pre-FX osiloskop; FX sekmesi post-FX osiloskop (veya PRE/POST seçici) |
| Gelecek FX | Modül kayıt defterine eklenen her yeni FX otomatik olarak palette görünür |
| Kalite | FX motoru testleri; synth + FX entegrasyon testi; pluginval 5 + Ableton |

**Bilinçli olarak v0.3 dışı:** çok bantlı FX (PhlyNest'in işi), VST3 barındırma,
FX parametrelerinin DAW otomasyonu (sonraki sürüm adayı).

### v0.4 — Flagship polish

- Arpeggiator / step sequencer
- MPE / poly aftertouch
- 4 makro + öğrenme
- A/B karşılaştırma, preset kategorileri
- Modülasyon matrisi için gelişmiş görselleştirme
- Daha fazla fabrika preseti ve CPU/visual polish

## 3. Mimari

### 3.1 Synth çekirdeği

- `phly::core::SynthEngine` ve `SynthVoice` genişletilir; parametre tanımları
  yine `getParamType()` içinde tek doğruluk kaynağı kalır.
- Mevcut 29 parametre **korunur**; yenileri sona eklenir. v0.1 projeleri ve
  presetleri yüklenmeye devam eder.
- Ses başına: 3 osilatör + sub + noise, 2 filtre, 3 zarf, 2 LFO, mod matrisi
  değerlendiricisi. Yumuşatma sesin içinde, 20 ms marka standardında.
- Unison, ayrı `SynthesiserVoice` örnekleriyle değil, ses başına osilatör
  kopyalarıyla yapılır; polifoni sayısı korunur.

### 3.2 FX motoru

- PhlyNest'in `RackEngine` sınıfı `phly_core`'a taşınır
  (`phly::core::RackEngine`).
- PhlyNest aynı motoru çok bantlı kullanmaya devam eder.
- PhlySynth tek bantlı `setRecipes()` yolunu kullanır: synth çıkışı → seri
  modül zinciri → master çıkış.
- Yapı değişimleri mevcut 20 ms crossfade ve kilitsiz tampon havuzuyla
  yapılır; synth'in notasını kesmez.

### 3.3 FX arayüzü

- `ModuleCard`, `ModulePaletteChip` ve zincir alanı `phly_ui`'ye taşınır.
- Kart, somut `PhlyNestProcessor` yerine **`FxRackHost` arayüzü** ile
  konuşur. Böylece PhlyNest ve PhlySynth aynı kartları kullanır.
- Arayüz yalnızca `uid` üzerinden yazar; zincir değişse bile yanlış slota
  yazmaz (mevcut PhlyNest kuralı korunur).
- PhlySynth FX sekmesi tek sıra; PhlyNest çok bantlı düzenini korur.

### 3.4 Durum ve presetler

- PhlySynth durumu iki ağaçtan oluşur:
  - `PARAMETERS` — mevcut APVTS synth parametreleri
  - `FX` — slotlar + modül parametreleri + bypass
- `PresetManager` için özel `capture` / `restore` çağrıları yazılır; fabrika
  presetleri synth + FX birlikte üretir.
- v0.1 presetleri FX boş zincirle yüklenir.
- Geri al/yinele: FX yapı değişiklikleri tek adım; parametre sürüklemesi
  bırakınca tek adım (PhlyNest ile aynı kural).

## 4. Arayüz tasarımı

### 4.1 SYNTH sekmesi

Referans 1180×760. Üstte marka şeridi + preset çubuğu + `SYNTH | FX`
sekmeleri; ortada synth panelleri; altta osiloskop ve 5 oktav klavye.

Önerilen yerleşim:

```
[ PHYL AUDIO ] [ preset ◀ ad ▶ ]                 [ SYNTH ] [ FX ]
┌──────────────────────────────────────────────────────────────────┐
│ OSC 1/2/3 + SUB + NOISE          │  FILTER A / B                 │
│                                  │  routing + drive + key track  │
├──────────────────────────────────┼───────────────────────────────┤
│ AMP ENV / FILTER ENV / MOD ENV   │  LFO 1/2 + MOD MATRIX         │
├──────────────────────────────────┴───────────────────────────────┤
│ osiloskop                                                         │
├──────────────────────────────────────────────────────────────────┤
│ 5 oktav klavye                                  VOICES / UNISON  │
└──────────────────────────────────────────────────────────────────┘
```

### 4.2 FX sekmesi

```
[ SYNTH ] [ FX ]                                      [ PRE | POST ]
┌──────────────┬───────────────────────────────────────────────────┐
│ MODULES      │  [GAIN] → [DRIVE] → [EQ8] → [DELAY] → [VERB] → +  │
│ ▸ Gain       │                                                   │
│ ▸ Width      │  (PhlyNest kartları; sürükle-sırala; BYPASS)       │
│ ▸ Filter     │                                                   │
│ ▸ Comp       │                                                   │
│ ▸ EQ3/EQ8    │                                                   │
│ ▸ Drive      │                                                   │
│ ▸ Delay      │                                                   │
│ ▸ Verb       │                                                   │
│ ▸ Limit      │                                                   │
├──────────────┴───────────────────────────────────────────────────┤
│ osiloskop (post-FX)                                               │
├──────────────────────────────────────────────────────────────────┤
│ 5 oktav klavye                                                    │
└──────────────────────────────────────────────────────────────────┘
```

## 5. Uygulama sırası

1. ✅ **Onay** — plan + açık kararlar (seri FX, arp v0.4, unison 4).
2. ✅ **v0.2a** — SynthEngine parametre genişlemesi + 3 osilatör/sub + çift
   filtre + SYNTH arayüzü + Analog Core presetleri; testler.
3. ✅ **v0.2b** — LFO2 + mod zarfı + mod matrisi + unison + mono/legato +
   analog drift; testler.
4. ✅ **v0.2c** — arayüzü v0.2b kontrolleriyle tamamla; snapshot.
5. ✅ **v0.2d** — presetler + dokümantasyon tamam; `verify.ps1`, pluginval,
   VST3 kurulumu ve Ableton onayı sırada.
6. ✅ **v0.3a** — `RackEngine` + `BandRecipe`/`SlotRecipe` `phly_core`'a
   taşındı, ad alanı `phlynest` → `phly::core`. PhlyNest ve testler motoru
   artık kütüphaneden altır (kaynak listelerinden çıktı). `phlynest::motion`
   PhlyNest'e özel kaldı. Doğrulama: 0 uyarı, 763 kontrol, 12 plugin
   pluginval SUCCESS — davranış değişmedi (saf taşıma).
7. ✅ **v0.3b** — `phly_ui/FxRackHost.h` (soyut host) + `ModuleCard`,
   `CustomCards`, `ModulePaletteChip`, `RackChainArea` `phly_ui`'ye taşındı.
   Kartlar artık somut bir işlemci değil bu arayüzü tanır; modülasyon
   üyeleri "yok" varsayılanıyla gelir (PhlySynth'te PhlyMotion yok).
8. ✅ **v0.3c** — FX sekmesi (palet + zincir + sürükle-bırak), APVTS
   ağacının altında `FX` düğümü (proje kaydı ve presetler zinciri kendiliğinden
   taşır), ses yolu `phly::core::RackEngine` (tek bant, seri pedalboard).
9. ✅ **v0.3d** — entegrasyon testleri (`SynthPresetTest` +25 kontrol: ekleme,
   sıralama, silme, bypass, parametre yazımı, durum kaydı, sentinel), pluginval
   strictness 5 ve kurulum tamam; **Ableton kullanıcı testi bekliyor**.

Her adımda `scripts\verify.ps1` ve ilgili başsız testler çalışır; Ableton
onayı olmadan sonraki sürüme geçilmez.

## 5.1 v0.5 — Analog karakter (ses kalitesi turu)

Hedef: "analog synth" denince akla gelen ses. Özellik eklemek değil,
mevcut sinyal yolunu doğru yapmak.

- ✅ Doyumlu filtre (`SynthFilterDsp.h`) — rezonans yolu yumuşak doyar;
  ortak miksaj filtresi değişmedi.
- ✅ Üstel ADSR (`AnalogEnvelope.h`) — `juce::ADSR` yerine analog RC modeli.
- ✅ Ses kartı toleransı — ses başına sabit akort (±1.6 cent) ve filtre
  kesim (±%3) sapması; DRIFT bunu iki katına çıkarır.
- ✅ Filtre klavye takibi (KEY, varsayılan 0).
- ℹ️ Osilatör fazları zaten serbest çalışıyor (analog VCO davranışı);
  nota başında sıfırlanmıyor.
- ✅ Velocity → filtre kesimi (VEL knob'u, varsayılan 0).
- ✅ Preset seviyeleri eşitlendi (yayılım 18.7 → 7.3 dB) + kalıcı kalite
  kapısı (`SynthPresetTest`: bant ≤ 8 dB, tepe < 0.98).
- ⏳ Sıradaki aday: preset paketinin genişletilmesi. (Step sequencer ve FX
  parametrelerinin DAW otomasyonu yapıldı.)

## 5.2 v0.6 — Fikir üreteci (RANDOM / VARY)

Hedef: kullanıcıya sıfırdan patch yazmadan yeni fikir vermek; "rastgele
doldur" oyuncağı değil, çalınabilir patch üreten sınırlı rastgelelik.

- ✅ `phly::core::SynthRandomizer` — `randomize` + `vary` kipleri; parametre
  tanımları (`getParamType`) tek doğruluk kaynağı, tohumlanabilir üreteç.
- ✅ Sözleşme: `output` ve `arpOn` dokunulmaz; en az bir ses kaynağı duyulur;
  frekans/zarf değerleri logaritmik; nadir karakterler (ring, sync,
  mono/legato, yüksek unison) düşük olasılıkla.
- ✅ Arayüz: sekme satırının sağında `RANDOM` / `VARY`; yazma APVTS üzerinden
  (arayüz + host + preset aynı anda görür).
- ✅ `SynthEngineTest` +10 kontrol (83/83): tohum tekrarlanabilirliği, aralık,
  tam sayı seçiciler, dokunulmayan parametreler, duyulur kaynak, `vary` sapma
  sınırı.
- ✅ VARY miktarı ayarlanabilir (marka satırında kutu, %5–100).
- ✅ "Surprise Me" kategorisi: tohumlu 8 preset (seviye eşitlenmiş).

## 5.3 v0.6 — Ses kalitesi turu (DC engelleyici + stereo yayılım)

Amiral gemisi bir analog synth'in çıkışında duyulmayan ofset olmaz: hem
headroom yer hem de PWM sırasında thump üretir.

- ✅ `SynthVoice::DcBlocker` (5 Hz, tek kutuplu): her unison katmanının
  osilatör toplamına, drive ve filtre **öncesi** uygulanır.
- ✅ Ölçüm: %5 pulse ortalaması -0.27 → **-0.0011**; nota sonrası kuyruk
  **tam 0** (engelleyici zarftan önce olduğu için IIR kuyruğu duyulmaz).
- ✅ 50 % pulse DC'siz olduğundan mevcut presetlerin tonu değişmedi.
- ✅ `SynthEngineTest` +2 (83 → 85).

Stereo alan da sesin "pahalı" tınlamasının parçası; synth tamamen mono
merkezde kalıyordu.

- ✅ `stereoSpread` (%0–100, **varsayılan 0**): unison katmanları ±0.9,
  ses başına sabit ±0.35 konum. Modülasyon pan kanunu aynen korunur.
- ✅ 0'da çıkış birebir eskisi (L/R farkı 0); presetler ve faz değişmedi.
- ✅ Parametre listenin sonuna eklendi (indeks kayması yok); RANDOM
  ekseriyetle 0, bazen %15–55.
- ✅ `SynthEngineTest` +3 (85 → 88); tam doğrulama 833 kontrol.

**Hard sync:** minBLEP düzelticisi denendi, ölçümde aliasing'i azaltmadı
(−20.6 → −19.2 dB). Mevcut `setPhase(0)` zaten polyBLEP kenar düzeltmesi
aldığı için çift sayım oluşuyordu; kod geri alındı (bkz. `KARAR-GUNLUGU.md`).

## 5.4 v0.6 — Kullanılabilirlik turu (duyulur patch + filtre eğrisi)

Fikir üreteci yapıyı doğruluyordu ama asıl soruyu ölçmüyordu: **patch duyuluyor
mu?** 40 patch render edilince 3'ü tamamen sessizdi. Sebepler ölçümle bulundu
(seri iki filtrenin örtüşmeyen bantları, filtre zarfının bandı kapatması,
sinüs/üçgen üstünde yüksek-geçiren).

- ✅ `SynthRandomizer`'a tutarlılık geçişi: dalga → filtre modu, zarfa duyarlı
  örtüşme, HP ≤ 900 Hz, seri iki BP yok, Amp Level modülasyonu yalnızca açan
  yönde. Filtre modu dağılımı ağırlıklandırıldı (LP %58).
- ✅ Sonuç: 40/40 patch duyulur (−42.1 … −9.1 dB); test 88 → 92.
- ✅ VARY de ölçülüyor: iki tabandan 48 varyasyon, en sessiz −20.6 dB,
  sessiz 0 (test 92 → 94).

İki filtre + dört mod + seri/paralel varken sonucu kulakla tahmin etmek zordu:

- ✅ `FilterCurveDisplay`: tepki analitik (TPT SVF analog prototipi + dijital
  frekans çarpıklığı); seri çarpım, paralel toplam, faz dahil; 24 dB'de
  yalnızca LP/HP kare alınır (`processFilter24` ile aynı).
- ✅ Zarf miktarı varsa zarf açıkkenki bant soluk ikinci eğriyle gösterilir.
- ✅ 20 Hz yoklama; yalnızca ilgili parametre değişince yeniden çizim.

## 5.5 v0.7 — ARP piano roll + FX DAW otomasyonu + step sequencer

**Sıra:** (1) ARP sayfasının alt şeridi, (2) FX otomasyonu, (3) step sequencer.
Ses yolu üçünde de değişmedi; eski presetler birebir korunur.

- ✅ **ARP piano roll:** son 64 nota olayı (perde + gate) ses iş parçacığında
  halkaya yazılır; arayüz eskiden yeniye sütunlar, en yeni vurgulu, otomatik
  perde aralığı ve oktav etiketleri. Tek commit; beğenilmezse geri alınır.
- ✅ **FX DAW otomasyonu:** 6 yuva × 8 parametre = 48 sabit host parametresi
  (`fxSlot1Param1` …). Ad/birim/seçenek metni hedef modülden gelir; ses
  iş parçacığı değerleri doğrudan atomiklerden alıp canlı yapıya yazar
  (`RackEngine::setSlotParamLive`). Arayüz/kayıt 20 Hz'de FX ağacına işlenir;
  zincir değişince hedefler + host parametre bilgisi tazelenir. Knob
  sürüklemesi host jesti bildirir.
- ✅ Test: `SynthPresetTest` 368 → 380 (otomasyon sese yansıyor, ad/birim,
  boş yuva, sıralama/silme, durum kaydı).
- ✅ **Step sequencer:** ARP sayfasının sağında 16 adım (2×8). `seqOn`
  açıkken arp deseninin yerine geçer: kök = tutulan en alçak nota, adım
  başına ±24 yarım ton ve aç/kapat; rate/gate/swing/hold ve host tempo
  arp ayarlarından. 34 parametre listenin sonuna eklendi (84 → 118); eski
  presetler ve FX otomasyon kimlikleri etkilenmedi. RANDOM/VARY desene
  dokunmaz. **4 Sequence preseti** eklendi (Pulse Steps, Octave Runner,
  Seq Bass, Glass Steps; 8 adım, akor RMS −21.4…−22.8 dB).
  `SynthEngineTest` 94 → 98, `SynthPresetTest` 380 → 408; tam doğrulama
  883 kontrol.
- ✅ **v0.7.1 Rastgelelikten çıkarma:** knob sağ tık menüsünden bir
  parametre RANDOM/VARY'den çıkarılabilir; liste kimlik düzeyinde, APVTS
  ağacının dışında (durum XML'inde `RANDOM` düğümü) tutulur — preset
  “değişti” göstergesi kirlenmez, proje kaydıyla taşınır, eski projede
  yoksa temizlenir. Dışlama yazma yolunda süzüldüğü için üretecin olasılık
  dengesi bozulmaz. `SynthEngineTest` 98 → 105, `SynthPresetTest` 408 →
  420; tam doğrulama 902 kontrol.

## 6. Kalite çıtası

- Derleme: 0 uyarı.
- Testler: mevcut testler + yeni synth/FX testleri; regresyon yok.
- pluginval: tüm plugin'ler strictness 5, GUI dahil SUCCESS.
- Ableton: kullanıcı testi ve açık onay.
- Tık yok: parametre yumuşatma, yapı crossfade, nota başlangıcı.
- Ses thread'i: ayırma yok, kilit yok, NaN/Inf yok.
- Preset/proje: synth + FX birlikte kaydedilir; v0.1 uyumluluğu korunur.
- CPU: 8 nota + 4 unison + FX zinciri makul seviyede kalmalı; gerekirse
  unison sınırı düşürülür.

## 7. Açık kararlar

1. ✅ **FX zinciri:** **seri pedalboard**. PhlyNest zaten çok bantlı;
   PhlySynth'in FX'i karakter ve pedalboard hissi için seri olacak.
2. ✅ **Arpeggiator:** **v0.4 — YAPILDI.** Ayrı bir MIDI katmanı olarak
   (`phly::core::Arpeggiator`): nota akışını dönüştürür, ses yolu hiç
   değişmez — poly/mono/unison/mod matrisi arp ile olduğu gibi çalışır.
3. ✅ **Unison:** **4** (CPU ve karmaşıklık dengesi); gerekirse sonra 8.
4. ✅ **Sync / ring mod:** v0.2b'de yapıldı; köle fazı ana osilatörün
   sarmasında sıfırlanır ve polyBLEP o kenarı da düzeltir. v0.6'da minBLEP
   düzelticisi denendi, ölçümde fayda göstermedi → geri alındı.
   **Ring mod** MOD sayfasında, varsayılan 0.
5. ✅ **FX parametrelerinin DAW otomasyonu:** v0.7 — 6×8 sabit parametre,
   hedefler zincirle atanır (bkz. §5.5).
6. ✅ **Step sequencer:** v0.7 — arp'ın ikinci desen modu; ayrı çalar/saat
   yok, ses yolu değişmez (bkz. §5.5).

## 8. Başarı tanımı

- Kullanıcı PhlySynth'i Ableton'da açar, üç osilatörlü bir pad/bass yapar,
  çift filtreyi ve mod matrisini kullanır, FX sekmesinden Delay/Verb ekler,
  preset kaydeder ve projeyi yeniden açar → her şey aynı gelir.
- "Bu bir amiral gemisi" hissi: ses derinliği, görsel bütünlük, tık yok,
  CPU kontrollü, presetler tutarlı.
