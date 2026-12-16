<#
    PhlyAudio — Windows kurulum paketini (.exe) üretir.

    Kullanım:
        powershell -ExecutionPolicy Bypass -File scripts\make-installer.ps1

    Ne yapar?
        1) Önce `verify.ps1 -Install` ile derleyip doğrular (isteğe bağlı,
           -SkipVerify ile atlanır): kurulum paketine yalnızca testten
           geçmiş ikililer girer.
        2) dist\VST3 ve dist\Standalone içeriğini Inno Setup ile paketler.
        3) Çıktı: dist\installer\PhlyAudio-<sürüm>-Windows.exe

    Gereksinim: Inno Setup 6 (ücretsiz) — https://jrsoftware.org/isdl.php
    ISCC.exe PATH'te değilse -Iscc ile yolunu verin.

    İMZA / SMARTSCREEN NOTU
        Paket imzasızdır: Windows "Bilinmeyen yayımcı" uyarısı gösterir.
        Kod imzalama sertifikası (EV olmayan) bile ücretlidir ve itibar
        birikmesi zaman alır. Şimdilik önerilen yol:
          - Sürümü GitHub Releases üzerinden dağıtın (sabit, denetlenebilir
            bağlantı),
          - Sürüm notuna VirusTotal taraması bağlantısını koyun,
          - Kaynak kodun AGPLv3 ile açık olduğunu belirtin (isteyen kendi
            derler),
          - SHA-256 özetini yayınlayın (aşağıda otomatik hesaplanır).
#>
param(
    [string]$Iscc = '',
    [switch]$SkipVerify,
    [string]$BuildConfig = 'Release'
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$issFile  = Join-Path $repoRoot 'installer\PhlyAudio.iss'
$outDir   = Join-Path $repoRoot 'dist\installer'

if (-not $SkipVerify) {
    Write-Host 'Dogrulama + derleme (verify.ps1 -Install)...' -ForegroundColor Cyan
    & powershell -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'verify.ps1') -Install -BuildConfig $BuildConfig

    if ($LASTEXITCODE -ne 0) {
        Write-Host 'Dogrulama basarisiz: paket uretilmedi.' -ForegroundColor Red
        exit 1
    }
}

# --- Inno Setup derleyicisini bul -------------------------------------------
$candidates = @(
    $Iscc,
    'C:\Program Files (x86)\Inno Setup 6\ISCC.exe',
    'C:\Program Files\Inno Setup 6\ISCC.exe',
    (Get-Command ISCC.exe -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -First 1)
) | Where-Object { $_ -and (Test-Path $_) }

$compiler = $candidates | Select-Object -First 1

if (-not $compiler) {
    Write-Host 'ISCC.exe bulunamadi. Inno Setup 6 kurun ya da -Iscc <yol> verin.' -ForegroundColor Red
    Write-Host 'Indirme: https://jrsoftware.org/isdl.php' -ForegroundColor Yellow
    exit 1
}

# --- Paketlenecek icerik var mi? --------------------------------------------
$vst3Dir = Join-Path $repoRoot 'dist\VST3'

if (-not (Test-Path $vst3Dir) -or -not (Get-ChildItem $vst3Dir -Directory -ErrorAction SilentlyContinue)) {
    Write-Host "dist\VST3 bos: once verify.ps1 -Install calistirin." -ForegroundColor Red
    exit 1
}

New-Item -ItemType Directory -Force -Path $outDir | Out-Null

Write-Host "Inno Setup: $compiler" -ForegroundColor Cyan
& $compiler $issFile

if ($LASTEXITCODE -ne 0) {
    Write-Host 'Paketleme basarisiz.' -ForegroundColor Red
    exit 1
}

# --- Ozet + SHA-256 (surum notuna konur) ------------------------------------
Get-ChildItem $outDir -Filter '*.exe' | ForEach-Object {
    $hash = (Get-FileHash $_.FullName -Algorithm SHA256).Hash
    $sizeMb = [math]::Round($_.Length / 1MB, 1)

    Write-Host ''
    Write-Host "Paket : $($_.FullName)" -ForegroundColor Green
    Write-Host "Boyut : $sizeMb MB"
    Write-Host "SHA256: $hash"
    Write-Host ''
    Write-Host 'Surum notuna ekleyin: VirusTotal taramasi + bu SHA-256 ozeti.' -ForegroundColor Yellow
}
