# PhlyMotion — Tasarım ve Uygulama Planı

> **Durum:** A1-A4 tamam (motor + durum + MOTION şeridi); A5 sıradaki · **Hedef:** PhlyNest v0.12.0 · **Tarih:** 21 Ekim 2026
>
> Bu belge, PhlyNest içinde çalışacak modülasyon katmanının (PhlyMotion)
> uygulanabilir planıdır. Marka kuralları için `MARKA-KITABI.md`, kararlar için
> `KARAR-GUNLUGU.md`, sıralama için `YOL-HARITASI.md` bağlayıcıdır.

## 1. Özet

**PhlyMotion**, PhlyNest'in rack'indeki modül parametrelerini ve bant çıkış
kazançlarını sesle hareket ettiren bir modülasyon katmanıdır:

- **4 LFO** (serbest / tempo senkron, 5 dalga biçimi)
- **1 envelope follower** (bant girişinden, attack/release)
- **4 makro** (host otomasyonuna açık)
- Herhangi bir **sürekli (knob) parametreye** ve **bant çıkış kazancına**
  sürükle-bırak ile route
- Knob çevresinde **modülasyon halkası + canlı değer noktası**
- Geri al / yinele, preset ve proje kaydı ile tam uyum

**Neden ayrı plugin değil?** Modülasyonun hedefi diğer modüllerdir; tek başına
anlamsızdır. PhlyNest zaten host; "bir modül, iki yer" felsefesinin doğal
devamı. İleride MIDI/CV ile çalışan bağımsız bir sürüm ayrıca düşünülebilir,
ancak v1 kapsamı PhlyNest içidir.

**Neden değerli?** Rack'i statik bir zincirden sound-design aracına çevirir;
PhlyNest'i rakiplerden ayıran asıl özellik olur. Mevcut modüller, parametre
yumuşatma altyapısı ve undo/preset sistemi bunu taşıyabilecek durumda.

## 2. Kapsam

### v1 (MVP)

| Bileşen | Kapsam |
|---|---|
| LFO | 4 adet; sine / triangle / saw up / saw down / square / sample & hold; free veya tempo sync; rate, phase, fade-in, bipolar/unipolar |
| Envelope | 1 adet; bant girişi (pre-chain), attack 0.1–200 ms, release 1–2000 ms, sensitivity, gain |
| Makro | 4 adet; 0–100 %, APVTS parametresi olarak host otomasyonuna açık |
| Route | source → target; hedef: slot parametresi (Knob) veya bant çıkış kazancı; depth −100…+100 %, invert, linear/exp curve |
| Route sayısı | 32 (yumuşak sınır; UI'da "32/32" göstergesi) |
| Görsel | Knob halkası (modülasyon aralığı) + 30 Hz canlı nokta; route yoksa halka çizilmez |
| Etkileşim | MOTION palet sekmesi, çip sürükle-bırak, knob üstüne bırakma, CallOutBox inspector |
| Durum | `MOTION` ağacı; undo/redo; proje kaydı; presetlerde taşınma |
| Kalite | tık yok, NaN/Inf yok, ses thread'inde ayırma/kilit yok, pluginval strictness 5 |

### v1 dışı (bilinçli)

- MIDI notası / velocity / aftertouch modülasyonu (PhlyNest MIDI kabul etmiyor)
- Harici sidechain girişi (modül kontratında sidechain bus yok)
- EQ8 özel kartındaki bant parametreleri (v1.1)
- Step sequencer / pattern editor
- Audio-rate modülasyon (v1 control-rate; bkz. §9)
- Crossover frekansı, modül ekleme/silme, bypass gibi yapısal hedefler
- LFO'nun LFO'yu modüle etmesi (modülasyon matrisi derinliği)

## 3. Kullanıcı deneyimi

### 3.1 Palet: MODULES / MOTION sekmeleri

> **A4 uygulama notu (21 Ekim 2026):** Palet sekmeleri yerine editörün
> altına sabit bir **MOTION şeridi** eklendi. Kaynak çipleri, makro
> knob'ları ve route sayacı/CLEAR aynı yerde; palet yüksekliği azalmadı.
> Çipe tıklamak kaynağı silahlandırır (sonraki knob tıklaması route kurar);
> inspector A5'te CallOutBox olarak eklenecek.

Alt bölümün solundaki 124 px'lik palet iki sekmeye ayrılır:

```
[ MODULES ] [ MOTION ]
```

MOTION sekmesinde kaynak çipleri:

```
LFO 1      LFO 2      LFO 3      LFO 4
ENV        MACRO 1    MACRO 2
MACRO 3    MACRO 4
```

- Çip **tıkla** → inspector açılır (LFO/envelope/makro ayarları).
- Çip **sürükle → knob üstüne bırak** → route oluşur.
- Sürükleme sırasında geçerli hedefler (knob'lar) Ember çerçeveyle yanar;
  geçersiz hedefler (seçici, düğme, kart dışı) yanmaz.
- Palet yüksekliği 9 çipe yetmezse dikey `Viewport` kullanılır; çipler
  mevcut `ModulePaletteChip` görsel diliyle aynı olur.

### 3.2 Knob halkası

Mevcut `PhlyKnob` değer yayının dışında, yalnızca route varsa:

- **Aralık yayı:** toplam modülasyonun min–max aralığı, Ember %35 alfa,
  2 px.
- **Canlı nokta:** o anki modüle edilmiş değer, 3 px Ember nokta; 30 Hz.
- **Kaynak sayısı:** 2+ route varsa halkanın ucunda küçük "2" rozeti
  (opsiyonel; kalabalıksa yalnızca hover'da).
- **Bypass:** modül bypass'sa halka soluklaşır.
- **Sürükleme hedefi:** çip üstteyken halka parlar + "drop" ipucu.

Çizim `PhlyKnob::paintOverChildren` içinde yapılır; `PhlyLookAndFeel` ve
mevcut değer yayı değişmez. Normalize değer ↔ oran dönüşümü Slider'ın
`valueToProportionOfLength` API'siyle alınır.

### 3.3 Inspector

Modüle edilmiş bir knob'a tıklayınca (veya sağ tık → "Modulation…")
knob'a çapalı markalı bir `CallOutBox` açılır:

```
MODULATION · GAIN
┌──────────────────────────────────────────┐
│ LFO 1      Depth  ▓▓▓▓▓▓░░░░  +45 %      │
│            Invert ○   Curve  Linear ▾    │
│ ENV        Depth  ▓▓▓░░░░░░░  −20 %      │
│            Invert ●   Curve  Exp ▾       │
│ [+ ADD ROUTE]                     [×]    │
└──────────────────────────────────────────┘
```

- Depth kaydırıcısı sürüklenirken 20 ms yumuşatma; bırakınca tek undo adımı.
- "+ ADD ROUTE": kaynak listesinden seç (o an dolu kaynaklar işaretli).
- Route silme: satırdaki ×; tek undo adımı.
- Hedef artık yoksa (slot silinmiş) satır "unused" olarak soluk gösterilir;
  route saklanır (undo ile slot geri gelince yeniden bağlanır).

LFO inspector'ı: shape (6 ikon), rate (Hz veya sync division), phase (0–360°),
fade-in (0–5 s), bipolar/unipolar. ENV inspector'ı: band seçimi, attack,
release, sensitivity. Makro inspector'ı: değer + "rename" (v1.1).

### 3.4 Makrolar

- MOTION sekmesinin üstünde 2×2 veya tek satır 4 küçük knob.
- Değerler APVTS'te `macro1`…`macro4` olarak yaşar → **host otomasyonu
  çalışır**, proje/preset ile kaydedilir.
- Makro hem kaynak (route depth) hem de diğer kaynakların hedefi değildir;
  v1'de yalnızca kaynak.
- Sağ tık → "Assign to…" menüsü yerine sürükle-bırak tutarlıdır; v1'de
  yalnızca sürükle-bırak.

## 4. Mimari

### 4.1 Yeni çekirdek: `modules/phly_core/Modulation.h/.cpp`

Durum (mesaj thread'inde kurulur, ses thread'inde yalnızca okunur):

```cpp
enum class ModSourceType { lfo, envelope, macro };
enum class LfoShape { sine, triangle, sawUp, sawDown, square, sampleHold };

struct LfoSettings {
    LfoShape shape = LfoShape::sine;
    float rateHz = 0.5f;       // free mod
    bool  sync = false;
    int   syncDivision = 4;    // 1/4, 1/8, 1/8T, 1/16 ...
    float phase = 0.0f;        // 0..1
    float fadeInSeconds = 0.0f;
    bool  bipolar = true;
};

struct EnvelopeSettings {
    int   bandUid = 0;         // hangi bandın girişi
    float attackMs = 10.0f;
    float releaseMs = 200.0f;
    float sensitivityDb = 0.0f;
};

struct ModulationRoute {
    int  sourceId = 0;         // 1..4 LFO, 5 ENV, 6..9 macro
    int  targetUid = 0;        // slot uid veya band uid
    int  paramIndex = 0;       // slot parametresi; band gain için -1
    bool targetIsBandGain = false;
    float depth = 0.0f;        // -1..+1 (parametre aralığının yüzdesi)
    bool invert = false;
    bool exponential = false;
};
```

API taslağı:

```cpp
class ModulationEngine {
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    // Mesaj thread: yeni snapshot yayınlar (ses thread'i blok başında alır).
    void setState (std::shared_ptr<const ModulationState> newState);

    // Ses thread: her blok başında çağrılır; kaynak değerlerini ilerletir.
    void process (int numSamples, double bpm, double ppq, bool isPlaying);

    // Ses thread: route başına anlık offset (parametre biriminde).
    float getOffset (int routeIndex) const;
    float getSourceValue (int sourceId) const; // UI göstergesi için atomik
};
```

- Ses thread'inde **ayırma yok, kilit yok**. Snapshot değişimi blok başında
  atomik pointer takasıyla yapılır (RackEngine'in `pendingIdx` deseniyle aynı
  ruh).
- Route ekle/sil depth'i 20 ms `SmoothedValue` ile yumuşatılır; kaynak
  değerleri zaten süreklidir.
- Kaynaklar **control-rate** hesaplanır. A2 uygulamasında kuantum **64 örnek**
  (48 kHz'de 1.33 ms); plan taslağındaki 16 örnek CPU/ölçüm dengesi için
  gevşetildi. Modül parametreleri zaten 20 ms yumuşattığı için duyulabilir
  gecikme yaratmaz; hızlı LFO'lar için sınır §9'da.

### 4.2 Modül parametresi: taban + ofset

Bugün `Module` yalnızca atomik **taban değer** tutuyor ve `getParam()`
modül içinde okunuyor. Değişiklik:

- `Module` içinde `baseParams[]` (mevcut atomikler) + `modOffsets[]` (atomik).
- `getParam(i)` → `clamp(baseParams[i] + modOffsets[i])` (DSP için).
- `getBaseParam(i)` → UI/durum için taban değer.
- A2 uygulaması: `setModulationOffsetNormalized(i, offset)` normalize (-1..+1)
  offseti `NormalisableRange` ile taban normalize değere ekler, sonra geri
  çevirir. Böylece logaritmik/skew'lu knob'larda (ör. gain, frequency) ofset
  parametre biriminde doğru yere düşer; yalnızca ses thread'i yazar.

Böylece **tüm modüller tek değişiklikle** modüle edilebilir; her modülün
`process()` kodu değişmez. `Selecter`/`Toggle` parametrelerinde ofset yok
sayılır (route doğrulaması zaten reddeder).

Alternatif (reddedildi): motorun her blokta `setParam(effective)` yazması —
kullanıcı değerini ve otomasyonu ezer, geri dönüşü zor.

### 4.3 Bant çıkış kazancı

`Band::gainDb` taban; `Band::modOffsetNormalized` atomik (-1..+1). Ses
tarafında hedef:

```
normBase   = (gainDb - minDb) / (maxDb - minDb)
effective  = minDb + clamp(normBase + modOffsetNormalized, 0, 1) * (maxDb - minDb)
gainTarget = Decibels::decibelsToGain(effective)
```

Ofset tam 0 ise taban değer doğrudan kullanılır; böylece modülasyonsuz boş
rack örnek-örnek passthrough kalır. Mevcut 20 ms `SmoothedValue` korunur;
`setBandGain` davranışı değişmez.

### 4.4 RackEngine entegrasyonu

- `RackEngine` bir `ModulationEngine` sahiplenir.
- `setModulationState(...)` mesaj thread'inden; motor snapshot'ı blok başında
  devralır (yapı crossfade'inden bağımsız).
- `process()` başında host transport bilgisi (`bpm`, `ppq`, `isPlaying`)
  `PhlyNestProcessor::processBlock`'tan `RackEngine::setTransport(...)` ile
  atomik olarak geçirilir.
- Her control bloğunda (uygulamada 64 örnek = 1.33 ms):
  1. kaynakları ilerlet (LFO, envelope, makro),
  2. her route için offset hesapla (depth × source; invert/curve),
  3. hedef slot/band için normalize offset yaz.
- Envelope follower: hedef, her bandın crossover sonrası, zincir öncesi
  sinyalinden mono toplam + tepe/RMS dedektörü. **A4'e kadar geçici olarak**
  rack girişinin mono toplamı kullanılır; A5'te bant seçimi split sonrasına
  taşınır (bir kontrol kuantumu gecikmeyle). Yapı değişiminde dedektör
  durumu sıfırlanır (20 ms crossfade zaten tık koruması sağlar).
- LFO fazı: transport çalıyorsa `ppq`'den türetilir (tempo değişiminde
  süreklilik), duruyorsa serbest akar. Transport başlangıcında faz sıfırlama
  varsayılan açık (inspector'da kapatılabilir, v1.1).

### 4.5 Durum modeli

`parameters.state` (APVTS) içinde `RACK`'in kardeşi olarak:

```xml
<MOTION version="1" routeCount="3">
  <SOURCE id="1" type="lfo" shape="sine" rate="0.5" sync="0"
          division="4" phase="0.0" fade="0.0" bipolar="1"/>
  <SOURCE id="5" type="envelope" bandUid="1" attack="10" release="200"
          sensitivity="0"/>
  <ROUTE source="1" targetUid="17" param="0" bandGain="0"
         depth="0.45" invert="0" curve="linear"/>
  ...
</MOTION>
```

- Makro değerleri APVTS parametresi (`macro1`…`macro4`); `MOTION` yalnızca
  kaynak/route yapısını taşır.
- **Doğrulama:** bilinmeyen `type`/`shape`, geçersiz `targetUid`, aralık
  dışı depth yüklenirken kırpılır/atlanır; `routeCount` 32 ile sınırlanır.
- **Eski projeler:** `MOTION` yoksa boş kabul edilir; ses aynı kalır.
- **Undo:** `MOTION` düğümü de `UndoManager`'a bağlıdır. Route ekle/sil,
  depth sürükleme, kaynak ayarı değişimi tek adım; sürekli sürüklemeler
  `beginContinuousUndoStep` ile birleşir.
- **Presetler:** `PresetManager` dosya kökü `<PHLYPRESET>` sarmalayıcısını
  üretir; PhlyNest `capture`/`restore` geri çağrıları içeriği taşır. Yeni
  biçim:

  ```xml
  <PHLYPRESET plugin="PhlyNest" version="1" name="…">
    <NEST version="1">
      <RACK>…</RACK>
      <MOTION version="1" routeCount="…">…</MOTION>
      <MACROS macro1="0" macro2="0" macro3="0" macro4="0"/>
    </NEST>
  </PHLYPRESET>
  ```

  Makro değerleri APVTS aralığında (0–100) yazılır. Eski `RACK` kökli
  presetler geriye uyumlu okunur; yüklenince motion temizlenir, makrolar
  0'a döner. `PresetManager` generic olduğu için çekirdek değişmez.
  Motion'lu fabrika presetleri A4/A6'da eklenecek.

### 4.6 UI thread

- Mevcut 30 Hz `timerTick()` genişletilir; yalnızca route'u olan knob'lar
  yeniden çizilir (tüm editör değil).
- Motor, UI için kaynak değerlerini ve route offset'lerini atomik olarak
  yayınlar (`getSourceValue`, `getRouteOffset`); UI kilitlenmez.
- Sürükleme sırasında hedef vurgusu `RackChainArea::itemDragMove` içinde
  yapılır; knob isabeti `ModuleCard` API'siyle bulunur.

## 5. Dosya dosya iş listesi

| # | Dosya | İş |
|---|---|---|
| 1 | `modules/phly_core/Modulation.h/.cpp` | **Yeni:** kaynaklar, route'lar, snapshot, değerlendirici |
| 2 | `modules/phly_core/PhlyModule.h/.cpp` | `getBaseParam`, `setModulationOffset`, `getParam` = taban + ofset |
| 3 | `modules/phly_core/CMakeLists.txt` | Yeni dosyalar |
| 4 | `plugins/PhlyNest/Source/RackEngine.h/.cpp` | `ModulationEngine`, transport, control-rate döngü, band offset |
| 5 | `plugins/PhlyNest/Source/PluginProcessor.h/.cpp` | Makro APVTS parametreleri, `MOTION` ağacı, doğrulama, undo, transport |
| 5a | `plugins/PhlyNest/Source/MotionState.h` | `MOTION` ↔ `ModulationState` dönüşümü + kırpma/doğrulama |
| 6 | `plugins/PhlyNest/Source/NestPresets.cpp` | Motion'lı fabrika presetleri (A4/A6) |
| 7 | `plugins/PhlyNest/Source/PluginEditor.h/.cpp` | MODULES/MOTION sekmesi, çipler, sürükleme, inspector |
| 8 | `plugins/PhlyNest/Source/ModuleCard.h/.cpp` | Knob hedef API'si, halka güncellemesi, drop hit-test |
| 9 | `modules/phly_ui/PhlyKnob.h/.cpp` | Modülasyon halkası + canlı nokta API'si |
| 10 | `plugins/PhlyNest/CMakeLists.txt` | Sürüm `0.12.0` |
| 11 | `tests/rack_engine/main.cpp` veya yeni `tests/modulation` | Çekirdek davranış testleri |
| 12 | `tests/nest_state/main.cpp` | Durum/preset/undo testleri |
| 13 | `README.md`, `docs/YOL-HARITASI.md`, `docs/KARAR-GUNLUGU.md` | Sürüm ve karar kaydı |

## 6. Test planı

### Çekirdek / DSP

- **LFO doğruluğu:** 1 Hz sine, %100 depth → hedef parametrede 1 Hz
  modülasyon; beklenen genlik ±tam aralık.
- **Depth 0:** örnek-örnek passthrough (bit düzeyinde aynı).
- **Toplam + kırpma:** iki route aynı hedefe; toplam aralıkta kalır.
- **Invert / curve:** işaret ve eğri ölçümle doğrulanır.
- **Seçici hedef:** route reddedilir (state yüklemede de).
- **Envelope:** basamak girişte attack/release süreleri (63 % / oturma).
- **Tempo sync:** 120 BPM, 1/4 → 2 Hz; transport durunca serbest akış.
- **Tık:** route ekle/sil, depth sürükleme → `maxStep` eşiğin altında.
- **Durum:** kaydet/yükle round-trip; `MOTION`'suz eski durum; bozuk
  `targetUid` güvenli.
- **Preset:** motion'lı preset round-trip; eski `RACK` preset uyumu.
- **Undo/redo:** route ekle/sil/depth; slot silinip geri alınınca route
  yeniden bağlanır.
- **Sınır:** 32 route, 5 bant × 10 modül; NaN/Inf yok.

### Entegrasyon

- `PhlyNestSnapshot`: MOTION sekmesi, LFO çipini GAIN knob'una bırakma,
  route'un state'e yazılması, halka görünümü, undo, preset yükleme; PNG'ler.
- `pluginval --strictness-level 5` (GUI testleri dahil) yeşil.
- Ableton: makro otomasyonu, LFO → filter cutoff, proje kaydet/aç, CPU
  gözlemi, tık yok.

### Kabul ölçütleri

- Ses thread'inde ayırma/kilit yok; `ScopedNoDenormals` korunur.
- Referans makinede 5 bant × 10 modül × 32 route < %1 CPU (48 kHz, 512 blok).
- UI 30 Hz'de akıcı; route'suz knob'lar ek maliyet getirmez.
- Tüm testler + pluginval + Ableton testi geçmeden sürüm yok (marka çıtası).

## 7. Aşamalar ve tahmin

| Aşama | İş | Tahmin | Durum |
|---|---|---|---|
| A1 | `Modulation` çekirdeği + birim testleri (LFO/ENV/makro, snapshot) | 3–4 gün | **Tamam** (`1b3a651`) |
| A2 | `Module` taban/ofset + `RackEngine` entegrasyonu (control-rate, band gain) | 2–3 gün | **Tamam** (`1b3a651` + `766f5d8`) |
| A3 | `MOTION` durumu, makro APVTS, undo, preset biçimi | 2 gün | **Tamam** (`506e162`) |
| A4 | MOTION sekmesi, çipler, sürükle-bırak, halka çizimi | 4–5 gün | **Tamam** (`777d4fa`) |
| A5 | Inspector (LFO/ENV/makro), ince ayar | 2–3 gün | Sıradaki |
| A6 | Testler, pluginval, Ableton, doküman, cila | 3 gün | |
| **Toplam** | | **~16–20 iş günü** | |

> **A1–A4 uygulama notu (21 Ekim 2026):** Çekirdek `phly_core/Modulation.*`
> içinde; 71 birim kontrolü var. `Module::getParam` taban + normalize ofset
> okur; `RackEngine` 64 örnekli kuantumda route'ları uygular. Snapshot sabit
> boyutludur ve ses tarafı yalnızca **try-lock** yapar (asla beklemez); kilit
> doluysa bir blok eski snapshot'la çalışır. Hedef sıfırlama yalnızca önceki
> kuantumda yazılanlarla sınırlıdır; route'suz modüllere dokunulmaz. A3'te
> `MOTION` ağacı, 4 makro APVTS parametresi, undo ve `NEST` preset biçimi
> tamamlandı. A4'te MOTION şeridi, sürükle-bırak/armed route kurma, halkalar,
> sağ tık derinlik menüsü ve route API'si tamamlandı (`777d4fa`). Envelope
> girişi hâlâ rack girişidir; bant girişi ve inspector A5'te.

**Daraltılmış MVP (istenirse):** 2 LFO + 1 ENV + 2 makro, 16 route → ~10–12
gün. Çekirdek aynı kalır; yalnızca UI ve kaynak sayısı azalır.

## 8. Riskler ve önlemler

| Risk | Önlem |
|---|---|
| Ses thread'inde kilit/ayırma | Sabit boyutlu snapshot; ses tarafı yalnızca try-lock (asla beklemez), ayırma yok |
| UI kalabalığı | Halka yalnızca route varsa; inspector CallOutBox; palet Viewport |
| Undo spam | `beginContinuousUndoStep`; sürükleme tek adım |
| Eski preset/proje uyumu | `PHLYPRESET` sürümü; `MOTION` yoksa boş; eski `RACK` kabul |
| Hedef kaybolması (slot silme) | Route'u sakla, "unused" göster; undo ile geri bağlan |
| Otomasyon + modülasyon çatışması | Taban değer otomasyona açık; modülasyon **ofset**; UI'da taban gösterilir |
| Seçici/düğme hedefi | UI'da yasak; state doğrulamasında reddet |
| Hızlı LFO'ların 20 ms yumuşamada kaybolması | v1 control-rate sınırı; dokümanda belirt; v1.1 audio-rate seçenek |
| CPU | 64 örnekte bir control-rate; route'suz hedefler tabana döner |
| Transport bilgisi yok | `isPlaying=false` → serbest LFO; faz sürekliliği |
| Eq8Panel gibi özel kartlar | v1'de kapsam dışı; kartta "modulation coming in v1.1" ipucu |
| Preset boyutu | Route'lar kompakt; 32 sınırı; `unused` temizleme (v1.1) |

## 9. Bilinçli sınır: modülasyon hızı

Mevcut modüller parametrelerini **20 ms** yumuşatıyor (marka standardı). Bu,
PhlyMotion'un kontrol hızını doğal olarak sınırlar:

- 0.05–8 Hz arası LFO'lar temiz ve müzikal.
- 8–20 Hz arası LFO'lar modülün yumuşatmasıyla zayıflar/gecikir.
- 20 Hz üzeri (audio-rate) v1 kapsamı dışı.

v1'de bu sınır dokümante edilir; hızlı "wobble" isteyenler için v1.1'de
"modülasyon yumuşatmasını atla" seçeneği (tık korumasıyla) değerlendirilir.

## 10. Açık kararlar (kullanıcı)

1. **MVP kapsamı:** 4 LFO + 1 ENV + 4 makro mu, daraltılmış 2+1+2 mi?
2. **Envelope kaynağı:** yalnızca bant girişi mi, global rack girişi de
   olsun mu? (öneri: bant girişi + global giriş)
3. **Preset davranışı:** preset yüklemek motion'ı da değiştirsin mi?
   (öneri: evet, preset tam durumdur)
4. **EQ8 kartı:** v1'de bant modülasyonu olsun mu? (öneri: v1.1)
5. **Makro adları:** sabit "MACRO 1–4" mü, kullanıcı adlandırsın mı?
   (öneri: v1.1'de adlandırma)
6. **Görsel:** halka + nokta yeterli mi, ayrı bir "motion lane" istenir mi?
   (öneri: halka; lane v1.1)
7. **Sürüm:** PhlyNest `0.12.0` mı, doğrudan `1.0` mı? (öneri: `0.12.0`)

## 11. Başarı tanımı

- Kullanıcı, MOTION sekmesinden bir LFO'yu herhangi bir knob'a sürükleyip
  saniyeler içinde duyulabilir modülasyon elde ediyor.
- Aynı rack, proje kapanıp açıldığında **birebir** aynı çalışıyor.
- 32 route'ta bile ses kesilmiyor, tık yok, CPU makul.
- Presetler motion'ı taşıyor; eski projeler bozulmuyor.
- Ableton'da makro otomasyonu ve LFO dinlenerek onaylanıyor.
