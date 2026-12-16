# PhlyAudio — Yayın Kontrol Listesi

İlk kamuya açık sürüm (v1.0.0) için adım adım liste. Sıra önemlidir:
paketi üretmeden önce teknik kontroller biter.

---

## 1. Yayın öncesi teknik kontroller

| Konu | Durum | Not |
|---|---|---|
| Benzersiz VST3 plugin kodu | ✅ düzeltildi | 4 ürün aynı kodu taşıyordu (`Pldr`); DAW'lar ürünleri bu 4 karakterle ayırır |
| VST3 kategorileri | ✅ düzeltildi | Chorus/Flanger/Phaser "Distortion" görünüyordu; artık Modulation, Gate/Transient/DeEsser → Dynamics vb. |
| Şirket bilgisi (web/e-posta) | ✅ eklendi | Bazı host'lar plugin bilgisinde gösterir |
| Kurulum yolu | ✅ düzeltildi | Artık `C:\Program Files\Common Files\VST3` (standart); eskiden `Program Files\Vstplugins\phly_audio_v1` |
| Kullanıcı presetleri | ✅ taşındı | `Belgeler\PhlyAudio\Presets\<Plugin>` — eski `%APPDATA%` içeriği ilk açılışta kopyalanır |
| Sürüm numaraları | ⏳ karar | Ürünler 0.1–0.12 arası; ilk kamuya açık sürümde **hepsi 1.0.0** önerilir (paket sürümü = ürün sürümü) |
| Derleyici uyarısı | ✅ 0 | `verify.ps1` uyarıyı hata sayar |
| pluginval strictness 5 | ✅ 23 ürün | Her sürümde tekrar çalışır |
| Lisans | ✅ AGPLv3 | `LICENSE` + README; JUCE ücretsiz yolu bununla uyumlu |
| Ableton kullanıcı testi | ⏳ sende | Yayından önce bir kez baştan sona |

---

## 2. Paketi üret

```powershell
# Derle + doğrula + kur + dist\ yenile, sonra kurulum paketini üret
powershell -ExecutionPolicy Bypass -File scripts\make-installer.ps1
```

Gereksinim: **Inno Setup 6** (ücretsiz) — https://jrsoftware.org/isdl.php
Betik ISCC.exe'yi otomatik arar; başka yerdeyse `-Iscc "<yol>"` verin.

Çıktı: `dist\installer\PhlyAudio-1.0.0-Windows.exe`
Betik ayrıca **SHA-256** özetini yazdırır — sürüm notuna koyun.

Kurulum paketi ne yapar:
- VST3'leri `Common Files\VST3`e kurar (her host oraya bakar),
- isteğe bağlı standalone uygulamalar,
- isteğe bağlı `Belgeler\PhlyAudio\Presets` klasörü + açıklama dosyası,
- v1 öncesi `Vstplugins\phly_audio_v1` klasörünü bulursa silmeyi önerir
  (kalırsa DAW her plugin'i iki kez listeler),
- kaldırıcı ekler.

---

## 3. SmartScreen ve VirusTotal

**Neden uyarı çıkıyor?** Paket imzasız. Windows SmartScreen, itibarı
olmayan imzasız dosyalarda "Bilinmeyen yayımcı" uyarısı gösterir. Bu bir
virüs tespiti değildir; itibar eksikliğidir.

Seçenekler:

1. **İmzasız dağıt (şimdilik önerilen).** Maliyet yok. Uyarıyı azaltmak için:
   - **GitHub Releases** kullanın (sabit, denetlenebilir bağlantı; indirme
     sayısı arttıkça SmartScreen itibarı birikir),
   - sürüm notuna **VirusTotal taraması** bağlantısı koyun,
   - **SHA-256** özetini yayınlayın,
   - "Kaynak kod açık (AGPLv3), isterseniz kendiniz derleyin" deyin —
     bu, teknik kullanıcıda güveni en çok artıran cümledir.
2. **Kod imzalama sertifikası** (yıllık ücret). Standart (OV) sertifika
   uyarıyı hemen kaldırmaz, itibar yine birikir. **EV** sertifika anında
   kaldırır ama pahalıdır ve donanım anahtarı ister. İlk sürüm için gerekli
   değil.

**VirusTotal akışı:** paketi https://virustotal.com adresine yükleyin,
tarama bağlantısını sürüm notuna koyun. 1–2 motorun "heuristic" uyarısı
vermesi imzasız installer'larda olağandır; yanlış pozitifleri ilgili
motora bildirebilirsiniz.

---

## 4. GitHub Release

1. Sürüm etiketi: `git tag v1.0.0 && git push origin v1.0.0`
2. Releases → Draft a new release → etiketi seç.
3. Dosyalar: `PhlyAudio-1.0.0-Windows.exe` (+ istenirse `dist\VST3` zip'i).
4. Sürüm notu iskeleti:
   - Ne olduğu (23 ürün: liste),
   - Kurulum (installer ya da elle kopyalama),
   - **SHA-256** + **VirusTotal bağlantısı**,
   - SmartScreen uyarısı hakkında bir cümle,
   - Lisans (AGPLv3) ve kaynak kod bağlantısı,
   - Bilinen sınırlar (yalnızca Windows x64, yalnızca VST3).

---

## 5. Patreon

- Aynı dosyayı yükleyin **ya da** GitHub Release bağlantısını paylaşın
  (ikincisi SmartScreen itibarı için daha iyi: tüm indirmeler tek URL'de
  toplanır).
- AGPLv3: ücretli dağıtım yapabilirsiniz ama **kaynak kodu sunmak
  zorundasınız** — zaten GitHub'da; Patreon gönderisinde bağlantıyı verin.
- Destekçiye özel şey vermek isterseniz: erken erişim, preset paketleri,
  istek sırası. Kodun kendisini kapatamazsınız (AGPL).

---

## 6. Reddit / forum paylaşımı

Yararlı olan: `r/audioengineering`, `r/WeAreTheMusicMakers`, `r/edmproduction`
(kuralları okuyun — çoğu self-promotion'ı sınırlar), KVR Audio forumu
"Instruments & Effects", Gearspace.

Gönderi iskeleti:
- Tek cümlelik ne olduğu + ücretsiz ve açık kaynak olduğu,
- 2-3 ekran görüntüsü (anlık görüntü araçları `build\_shots*` üretiyor),
- kısa ses örneği (varsa),
- indirme bağlantısı (GitHub Release),
- "Windows x64 / VST3" sınırı açıkça,
- geri bildirim istediğiniz tek bir soru (ne eksik?).

Beklenen ilk sorular: Mac sürümü? (yok), VST2/AU? (yok), imzalı mı?
(hayır — VirusTotal + kaynak kod).

---

## 7. Yayından sonra

- Gelen hata raporları için GitHub Issues açık tutun.
- `docs/PLUGIN-FIKIRLERI.md` defterini geri bildirimle besleyin.
- Bir sonraki sürümde: sürüm numarasını yükseltin, `verify.ps1` tam
  doğrulama, paketi yeniden üretin, yeni SHA-256 + VirusTotal.
