# PhlyAudio Marka Kitabı

> **Bu dosya PhlyAudio'nun kalıcı marka imzasıdır.** Her yeni plugin, arayüz ve
> karar bu kitapla uyumlu olmalıdır. Değişiklik gerekiyorsa önce burada tarih
> atılarak güncellenir, sonra koda yansıtılır.
>
> Sürüm: v0.2 · Son güncelleme: 19 Ekim 2026

## 1. Misyon ve Konum

PhlyAudio; **analog ses karakterini modern teknolojiyle birleştiren**, ücretsiz
ve açık kaynak (AGPLv3) audio plugin markasıdır. Hedef kitle: dünyanın her
yerinden prodüktörler. Gelir modeli: Patreon ile destek — plugin'ler herkese
ücretsiz ve açık kaynak kalır.

Temel cümle: **"Sıcak, karakterli ve modern."**

## 2. Marka Kişiliği

- **Sıcak ama profesyonel** — lamba ışığı gibi davetkâr, laboratuvar gibi net.
- **Karakterli ama güvenilir** — ses imzası var; çatlamaz, çökmez, çıt yapmaz.
- **Abartısız, kendinden emin** — az gösterge, çok netlik; süs değil işlev.
- **Erişilebilir** — ücretsiz + açık kaynak; kalite "pahalı" olmak zorunda değil.

## 3. Görsel Tasarım Dili — "Carbon & Ember" (v0.1)

İki kavram her şeyi özetler:

| Kavram | Anlamı | Kod adı |
|---|---|---|
| Koyu kömür zemini | Sakin, premium, gözü yormayan alan | **Phly Carbon** |
| Sıcak amber vurgu | Analog sıcaklık; lamba/tüp parıltısı çağrışımı | **Phly Ember** |

### İmza Öğeleri (her arayüzde bulunacak)

1. Carbon zemin (asla saf siyah değil)
2. Tek Ember vurgu rengi (çok renkli değil, tek karakter)
3. Geniş boşluklu BÜYÜK harf marka metni — `P H L Y A U D I O`
4. Değerin kontrolün İÇİNDE gösterimi (bakış kaçırmadan okuma)
5. Hafif film greni dokusu + yumuşak parıltılar
6. PhlyKnob (ya da türevi) — aşağıdaki bileşen sözleşmesine uygun

### Renk Paleti

Kaynak kod (tek gerçek kaynak): `plugins/PhlyGain/Source/PhlyTheme.h`

| Rol | HEX |
|---|---|
| Zemin — üst | `#1B1D22` |
| Zemin — alt | `#101115` |
| Vurgu (Ember) | `#FF8A3C` |
| Vurgu aktif (Ember parlak) | `#FFB066` |
| Yay izi | `#2B2E35` |
| Knob gövdesi — üst | `#2D3037` |
| Knob gövdesi — alt | `#1C1E23` |
| Ana metin | `#E9EAEE` |
| İkincil metin | `#E9EAEE` @ %50 saydam |

### Tipografi (v0.6 — marka fontu geldi)

- **Marka fontu: Manrope** (SIL Open Font License) — 19 Ekim 2026 kararı.
  Neden Manrope: sıcak + modern geometrik karakter; büyük değer yazısında
  güçlü kalınlar; `∞` (U+221E), `Ø` (U+00D8), Türkçe ve Kiril karakterleri
  kapsadığı ölçümle doğrulandı.
- **Paketleme:** font, plugin ikilisinin içine gömülüdür (BinaryData) —
  arayüz her makinede birebir aynı görünür; sistem fontuna bağımlılık yok.
  Dosyalar: `modules/phly_ui/fonts/` → `ManropeRegular.ttf` (400),
  `ManropeBold.ttf` (700), `Manrope-OFL.txt` (lisans metni).
- **Üretim:** resmî değişken fonttan `fontTools` instancer ile statik
  üretildi. Ders: JUCE 9 / Windows'ta değişken font ekseni render'a
  yansımıyor (v0.6'da ölçüldü) → statik dosya yaklaşımı kalıcıdır.
- **Tek kaynak kuralı:** her arayüz `phly::ui::font(...)` kullanır; font
  değişikliği yalnızca ortak `modules/phly_ui/PhlyTheme.h`'den yapılır.
- **Doğrulama:** `tools/fontcheck.cpp` (isteğe bağlı derleme:
  `cmake -DPHLY_BUILD_FONTCHECK=ON`) — ağırlık farkını piksel sayımıyla,
  simgeleri PNG ile kanıtlar.
- Kurallar:
  - Marka metni: BÜYÜK harf + geniş boşluklu → `P H L Y A U D I O`
  - Değerler: büyük ve kalın; birim (`dB`) küçük ve soluk
  - İkincil etiketler: küçük, soluk, BÜYÜK harf → `G A I N`
  - Tooltip balonu: 13 px kalın Manrope (JUCE'nin varsayılan tooltip
    düzeniyle aynı ölçüler), marka renkleriyle
  - Arayüz dili: **İNGİLİZCE** (evrensel kitle; karar: 2026-10-18). Metinler
    ASCII tutulur; özel semboller kaynak kodda **kod noktasından** üretilir
    (ör. `Ø` = U+00D8, `∞` = U+221E) — kodlama kaynaklı bozulma yapısal
    olarak imkânsızdır

### Arayüz İlkeleri

1. **Tek odak noktası:** her plugin'in bir "ana sahnesi" vardır
   (PhlyGain: büyük knob).
2. **Değer, kontrolün içinde:** okumak için bakışı kaçırmaya gerek yok.
3. **Az gösterge, çok netlik:** her piksel bir işe yarar.
4. **Yaşayan detaylar:** hover/drag'de parlaklaşan vurgu, yumuşak parıltılar,
   çok hafif film greni.
5. **Tek kaynak:** tüm renk/ölçü sabitleri kodda tek dosyada yaşar
   (`PhlyTheme.h`); değişiklik oradan yapılır.
6. **Ölçeklenebilirlik (v0.5):** arayüz sabit bir referans tasarımdan oranlı
   ölçeklenir (0.8×–2.0×, en-boy oranı kilitli); düzen ve tek odak her
   boyutta aynı kalır.

### İmza Bileşeni: "PhlyKnob" (v1)

- Dışta 270°'lik yay: sönük iz + Ember değer yayı + parıltı katmanları
- Yay ucunda konum noktası; gövde ile yay arasında kısa ibre çizgisi
- Dairesel gradyanlı gövde; değer (`+0.00`) ve birim (`dB`) gövdenin İÇİNDE
- Etkileşim (v0.5): sürükle (yatay+dikey, JUCE "absolute" hissi), **Shift =
  ince ayar (×0.1)**, çift tık → varsayılan (0 dB), **sağ tık → değer gir**
  (markalı CallOutBox balonu; "-inf dB" dahil parametre dönüşümleri geçerli)

### Diğer İmza Bileşenleri (v0.3)

- **PhlyMeter:** ince yatay çubuk; Carbon iz üzerinde Ember gradyan dolgu +
  beyaz tepe tutucu; dB ölçeği −60…+6; anında yükselir, kontrollü düşer
- **PhlyToggle:** küçük yuvarlatılmış dikdörtgen; kapalıyken Carbon dolgu +
  soluk çerçeve; açıkken Ember %16 dolgu + Ember çerçeve + hafif dış parıltı

## 4. Ses ve Kalite Çıtası

- "Analog sıcaklık" felsefesi DSP'ye zamanla yansıyacak (ör. opsiyonel nazik
  doyum karakteri); parametreler her zaman yumuşatılır — **tık/çıt yasak**.
- Yayın çıtası: `pluginval --strictness-level 5` (GUI testleri dahil) yeşil
  olmadan sürüm çıkmaz; ayrıca gerçek DAW testi (Ableton) yapılır.

## 5. Adlandırma Deseni

- **Modüller** (küçük, odaklı işlemciler): betimleyici ad → `PhlyGain`
  (Kilohearts'ın "snapin" deseni)
- **Host plugin'ler** (modülleri barındıranlar): yaratıcı, akılda kalıcı ad
  (Kilohearts örnekleri: Snap Heap, Multipass, Phase Plant)
- **Karar (2026-10-18):** İlk modül `PhlyGain`, odaklı bir gain modülü olarak
  kalır (gain, In/Out, polarity). Mono / L-R swap gibi yönlendirme özellikleri
  modüler döneme bırakılır — bkz. `KARAR-GUNLUGU.md`

## 6. Sürüm Disiplini

- Sürümleme: `MAJOR.MINOR.PATCH` — halka açık yayına kadar `0.x`.
- Her sürüm sonunda: derleme ✓, pluginval ✓, Ableton testi ✓, README güncel ✓,
  git commit ✓.
- Önemli kararlar `KARAR-GUNLUGU.md`'ye işlenir; plan `YOL-HARITASI.md`'de.
