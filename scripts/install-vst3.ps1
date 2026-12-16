<#
    PhlyAudio — derlenmiş VST3 dosyalarını VST klasörüne kurar.

    Kullanım:
        powershell -ExecutionPolicy Bypass -File scripts\install-vst3.ps1

    Farklı bir hedef klasör için:
        ... -Destination "D:\VST3"

    Varsayılan hedef bu makinenin Ableton'da taradığı klasördür
    (C:\Program Files\Vstplugins\phly_audio_v1). Başka bir makinede
    -Destination ile kendi VST3 klasörünüzü verin.

    Not: Varsayılan hedef bu geliştirici makinesine özeldir; başka bir
    makinede -Destination parametresiyle kendi VST3 klasörünüzü verin.

    JUCE 9, Windows'ta VST3'ü "bundle" (klasör) yapısında üretir:
        PhlyGain.vst3\Contents\x86_64-win\PhlyGain.vst3
    Bu script hem klasör (bundle) hem de tek dosya çıktısını destekler.
#>
param(
    [string]$BuildConfig = 'Release',
    [string]$Destination = 'C:\Program Files\Vstplugins\phly_audio_v1'
)

$ErrorActionPreference = 'Stop'

$repoRoot   = Split-Path -Parent $PSScriptRoot
$searchRoot = Join-Path $repoRoot 'build'

if (-not (Test-Path $searchRoot)) {
    Write-Host "Derleme klasörü yok: $searchRoot" -ForegroundColor Yellow
    Write-Host "Önce derleyin:  cmake -S . -B build; cmake --build build --config $BuildConfig" -ForegroundColor Yellow
    exit 1
}

# VST3 çıktı klasörlerini (*_artefacts\<Config>\VST3) bulup içindeki *.vst3
# girdilerini (klasör = bundle veya tek dosya) toplar.
$vst3Roots = Get-ChildItem -Path $searchRoot -Directory -Recurse -Filter 'VST3' -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match [regex]::Escape("\$BuildConfig\VST3") + '$' }

$plugins = foreach ($root in $vst3Roots) {
    Get-ChildItem -Path $root.FullName -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -like '*.vst3' }
}

if (-not $plugins) {
    Write-Host "Derlenmiş .vst3 bulunamadı ($BuildConfig). Önce derleyin:" -ForegroundColor Yellow
    Write-Host "  cmake --build build --config $BuildConfig" -ForegroundColor Yellow
    exit 1
}

New-Item -ItemType Directory -Force -Path $Destination | Out-Null

foreach ($plugin in $plugins) {
    $target = Join-Path $Destination $plugin.Name

    if (Test-Path $target) { Remove-Item $target -Recurse -Force }

    if ($plugin.PSIsContainer) {
        Copy-Item $plugin.FullName $target -Recurse -Force   # bundle (klasör)
    } else {
        Copy-Item $plugin.FullName $target -Force            # tek dosya
    }

    Write-Host "Kuruldu: $($plugin.Name)  ->  $Destination" -ForegroundColor Green
}

Write-Host "Tamam. DAW'da yeniden tarama (rescan) yapmayı unutmayın." -ForegroundColor Cyan
