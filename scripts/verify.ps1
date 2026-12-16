<#
    PhlyAudio — tek komutla doğrulama: derle + testler + pluginval (+ kurulum).

    Kullanım:
        powershell -ExecutionPolicy Bypass -File scripts\verify.ps1

    Seçenekler:
        -Clean            Temiz derleme (--clean-first). Uyarı sayımı ancak
                          temiz derlemede tüm kaynakları kapsar; artımlı
                          derlemede yalnızca yeniden derlenen dosyalar sayılır.
        -Snapshots        Görüntü araçlarını da derle ve PhlyNest etkileşim
                          testini çalıştır (PNG'ler build\_verify\ altına).
        -Only <urun>      Yalnızca o ürünü doğrula (ör. -Only PhlySynth):
                          derleme tüm projeyi kapsar (ortak kütüphaneler),
                          ama pluginval ve başsız testler yalnızca o ürünle
                          ilgili olanlar çalışır. Ortak kütüphane (phly_core /
                          phly_ui) değiştiyse KULLANMAYIN: değişiklik bütün
                          ürünleri etkiler.
        -SkipPluginval    pluginval adımını atla.
        -Pluginval <yol>  pluginval.exe yolu (verilmezse aranır: $env:PLUGINVAL,
                          PATH, %TEMP%\opencode\pluginval\pluginval.exe).
        -Install          Hepsi geçerse VST3'leri kur (scripts\install-vst3.ps1)
                          ve dist\ klasörünü yenile.
                          Ableton açıksa kurulum yapılmaz (dosyalar kilitli olur).

    Adımlar:
        1) CMake yapılandırma (build\, ilk seferde JUCE indirilir)
        2) Release derleme — proje kaynaklarındaki derleyici uyarıları sayılır
        3) RackEngineTest (ses motoru) + NestStateTest (durum ağacı) + ModulationTest
           + SynthEngineTest + SynthPresetTest
        4) (-Snapshots) PhlyNestSnapshot etkileşim testi
        5) pluginval, strictness 5, tüm VST3'ler
        6) (-Install) kurulum

    Çıkış kodu: 0 = hepsi geçti; 1 = en az bir adım başarısız.
#>
param(
    [string]$Only = '',
    [switch]$Clean,
    [switch]$Snapshots,
    [switch]$SkipPluginval,
    [string]$Pluginval = '',
    [switch]$Install,
    [string]$BuildConfig = 'Release'
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $repoRoot 'build'
$results  = New-Object System.Collections.Generic.List[object]

function Add-Result([string]$step, [string]$status, [string]$detail) {
    $results.Add([pscustomobject]@{ Adim = $step; Durum = $status; Ayrinti = $detail })
    $colour = switch ($status) { 'GECTI' { 'Green' } 'ATLANDI' { 'Yellow' } default { 'Red' } }
    Write-Host ("[{0,-8}] {1}  {2}" -f $status, $step, $detail) -ForegroundColor $colour
}

function Invoke-Native([string]$exe, [string[]]$arguments) {
    # Yerel komutu çalıştırır; çıktı satırlarını ve çıkış kodunu döndürür.
    # Windows PowerShell 5.1: stderr satırları ErrorRecord'a sarılır ve 'Stop'
    # tercihinde betiği keser (ör. CMake uyarıları) — bu çağrı boyunca gevşet.
    $previousPreference = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'

    try {
        $output = & $exe @arguments 2>&1 | ForEach-Object { "$_" }
        $code = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $previousPreference
    }

    return [pscustomobject]@{ Output = $output; ExitCode = $code }
}

Push-Location $repoRoot

try {
    # --- 1) Yapılandırma ------------------------------------------------------
    $configureArgs = @('-S', '.', '-B', 'build')

    if ($Snapshots) { $configureArgs += '-DPHLY_BUILD_SNAPSHOTS=ON' }

    $configure = Invoke-Native 'cmake' $configureArgs

    if ($configure.ExitCode -ne 0) {
        $configure.Output | Select-Object -Last 20 | ForEach-Object { Write-Host $_ }
        Add-Result 'Yapilandirma' 'BASARISIZ' "cmake cikis kodu $($configure.ExitCode)"
        throw 'yapilandirma'
    }

    Add-Result 'Yapilandirma' 'GECTI' 'cmake -S . -B build'

    # --- 2) Derleme + uyarı sayımı ------------------------------------------------
    $buildArgs = @('--build', 'build', '--config', $BuildConfig)

    if ($Clean) { $buildArgs += '--clean-first' }

    Write-Host "Derleniyor ($BuildConfig$(if ($Clean) { ', temiz' }))..." -ForegroundColor Cyan
    $build = Invoke-Native 'cmake' $buildArgs

    # Proje kaynaklarındaki uyarılar (JUCE'nin kendi dosyaları hariç); MSBuild
    # aynı uyarıyı birden çok satırda tekrarlar: dosya+satır+kod tekilleştirilir.
    $warnings = $build.Output |
        Where-Object { $_ -match 'warning C\d+' -and $_ -notmatch '\\_deps\\juce-src\\' } |
        ForEach-Object { if ($_ -match '^(.*?\(\d+,\d+\)): warning (C\d+)') { "$($Matches[1]) $($Matches[2])" } else { $_ } } |
        Sort-Object -Unique

    if ($build.ExitCode -ne 0) {
        $build.Output | Where-Object { $_ -match ' error ' } | Select-Object -First 20 | ForEach-Object { Write-Host $_ -ForegroundColor Red }
        Add-Result 'Derleme' 'BASARISIZ' "cikis kodu $($build.ExitCode)"
        throw 'derleme'
    }

    Add-Result 'Derleme' 'GECTI' "$BuildConfig"

    if ($warnings.Count -gt 0) {
        $warnings | ForEach-Object { Write-Host "  $_" -ForegroundColor Yellow }
        Add-Result 'Derleyici uyarilari' 'BASARISIZ' "$($warnings.Count) uyari (proje kaynaklari)"
    } else {
        $scope = if ($Clean) { 'temiz derleme' } else { 'yeniden derlenen dosyalar' }
        Add-Result 'Derleyici uyarilari' 'GECTI' "0 uyari ($scope)"
    }

    # --- 3) Başsız testler -----------------------------------------------------------
    $tests = @(
        @{ Name = 'RackEngineTest'; Path = "build\tests\rack_engine\RackEngineTest_artefacts\$BuildConfig\RackEngineTest.exe" },
        @{ Name = 'NestStateTest';  Path = "build\tests\nest_state\NestStateTest_artefacts\$BuildConfig\NestStateTest.exe" },
        @{ Name = 'ModulationTest'; Path = "build\tests\modulation\ModulationTest_artefacts\$BuildConfig\ModulationTest.exe" },
        @{ Name = 'SynthEngineTest'; Path = "build\tests\synth_engine\SynthEngineTest_artefacts\$BuildConfig\SynthEngineTest.exe" },
        @{ Name = 'SynthPresetTest'; Path = "build\tests\synth_presets\SynthPresetTest_artefacts\$BuildConfig\SynthPresetTest.exe" },
        @{ Name = 'WaveEngineTest'; Path = "build\tests\wave_engine\WaveEngineTest_artefacts\$BuildConfig\WaveEngineTest.exe" }
        @{ Name = 'WavePresetTest'; Path = "build\tests\wave_presets\WavePresetTest_artefacts\$BuildConfig\WavePresetTest.exe" }
    )

    # -Only: yalnızca ilgili testler. Eşleme ürün -> test takımları.
    if ($Only) {
        $testsForProduct = @{
            'PhlySynth' = @('SynthEngineTest', 'SynthPresetTest')
            'PhlyWave'  = @('WaveEngineTest', 'WavePresetTest')
            'PhlyNest'  = @('RackEngineTest', 'NestStateTest', 'ModulationTest')
        }

        $wanted = $testsForProduct[$Only]

        if ($wanted) {
            $tests = $tests | Where-Object { $wanted -contains $_.Name }
        } else {
            # Tek başına modüller (PhlyGain, PhlyEQ8 ...): motor testleri
            # rack/synth'e ait; ürünün kendi doğrulaması pluginval'dir.
            $tests = @()
        }
    }

    foreach ($test in $tests) {
        if (-not (Test-Path $test.Path)) {
            Add-Result $test.Name 'BASARISIZ' 'calistirilabilir bulunamadi'
            continue
        }

        $run = Invoke-Native (Resolve-Path $test.Path) @()
        $summary = $run.Output | Where-Object { $_ -match 'kontrol, \d+ basarisiz' } | Select-Object -Last 1

        if ($run.ExitCode -eq 0) {
            Add-Result $test.Name 'GECTI' "$summary"
        } else {
            $run.Output | Where-Object { $_ -match '\[FAIL\]' } | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
            Add-Result $test.Name 'BASARISIZ' "$summary"
        }
    }

    # --- 4) Etkileşim testi (isteğe bağlı) ---------------------------------------------
    if ($Snapshots) {
        $snapshot = "build\plugins\PhlyNest\PhlyNestSnapshot_artefacts\$BuildConfig\PhlyNestSnapshot.exe"

        if (Test-Path $snapshot) {
            $run = Invoke-Native (Resolve-Path $snapshot) @('build\_verify')

            if ($run.ExitCode -eq 0) {
                Add-Result 'PhlyNest etkilesim testi' 'GECTI' 'PNG: build\_verify\'
            } else {
                $run.Output | Where-Object { $_ -match '\[HATA\]' } | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
                Add-Result 'PhlyNest etkilesim testi' 'BASARISIZ' "cikis kodu $($run.ExitCode)"
            }
        } else {
            Add-Result 'PhlyNest etkilesim testi' 'BASARISIZ' 'PhlyNestSnapshot bulunamadi'
        }
    }

    # --- 5) pluginval ---------------------------------------------------------------------
    if ($SkipPluginval) {
        Add-Result 'pluginval' 'ATLANDI' '-SkipPluginval'
    } else {
        $candidates = @($Pluginval, $env:PLUGINVAL,
                        (Get-Command pluginval -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source -First 1),
                        (Join-Path $env:TEMP 'opencode\pluginval\pluginval.exe')) |
            Where-Object { $_ -and (Test-Path $_) }

        $pluginvalExe = $candidates | Select-Object -First 1

        if (-not $pluginvalExe) {
            Add-Result 'pluginval' 'ATLANDI' 'pluginval.exe bulunamadi (-Pluginval <yol> verin)'
        } else {
            $vst3s = Get-ChildItem -Path $buildDir -Directory -Recurse -Filter '*.vst3' -ErrorAction SilentlyContinue |
                Where-Object { $_.FullName -match [regex]::Escape("\$BuildConfig\VST3\") + '[^\\]+\.vst3$' }

            if ($Only) {
                $vst3s = $vst3s | Where-Object {
                    [System.IO.Path]::GetFileNameWithoutExtension($_.Name) -eq $Only
                }
            }

            foreach ($vst3 in $vst3s) {
                $name = [System.IO.Path]::GetFileNameWithoutExtension($vst3.Name) # klasör: BaseName uzantıyı atmaz
                Write-Host "pluginval: $name ..." -ForegroundColor Cyan
                $run = Invoke-Native $pluginvalExe @('--strictness-level', '5', '--validate-in-process', '--validate', $vst3.FullName)

                if ($run.ExitCode -eq 0) {
                    Add-Result "pluginval $name" 'GECTI' 'strictness 5'
                } else {
                    $run.Output | Select-Object -Last 15 | ForEach-Object { Write-Host "  $_" -ForegroundColor Red }
                    Add-Result "pluginval $name" 'BASARISIZ' "cikis kodu $($run.ExitCode)"
                }
            }
        }
    }

    # --- 6) Kurulum (isteğe bağlı) -----------------------------------------------------------
    $failed = @($results | Where-Object { $_.Durum -eq 'BASARISIZ' }).Count

    if ($Install) {
        if ($failed -gt 0) {
            Add-Result 'Kurulum' 'ATLANDI' 'basarisiz adim var'
        } elseif (Get-Process -Name 'Ableton*' -ErrorAction SilentlyContinue) {
            Add-Result 'Kurulum' 'ATLANDI' 'Ableton acik (dosyalar kilitli olur); kapatip tekrar deneyin'
        } else {
            & (Join-Path $PSScriptRoot 'install-vst3.ps1') -BuildConfig $BuildConfig
            Add-Result 'Kurulum' $(if ($LASTEXITCODE -eq 0 -or $null -eq $LASTEXITCODE) { 'GECTI' } else { 'BASARISIZ' }) 'install-vst3.ps1'

            # dist\: paylaşılabilir kopyalar (VST3 paketleri + standalone exe'ler).
            $distDir = Join-Path $repoRoot 'dist'
            New-Item -ItemType Directory -Force -Path $distDir | Out-Null
            $copied = 0

            Get-ChildItem -Path (Join-Path $buildDir 'plugins') -Directory |
                ForEach-Object {
                    $artefacts = Join-Path $_.FullName "$($_.Name)_artefacts\$BuildConfig"
                    $bundle = Join-Path $artefacts "VST3\$($_.Name).vst3"
                    $standalone = Join-Path $artefacts "Standalone\$($_.Name).exe"

                    if (Test-Path $bundle) {
                        $target = Join-Path $distDir "$($_.Name).vst3"
                        if (Test-Path $target) { Remove-Item $target -Recurse -Force }
                        Copy-Item $bundle $target -Recurse -Force
                        $copied++
                    }

                    if (Test-Path $standalone) { Copy-Item $standalone $distDir -Force }
                }

            Add-Result 'dist yenileme' 'GECTI' "$copied plugin (VST3 + standalone)"
        }
    }
}
catch {
    if ($results.Count -eq 0 -or ($results | Select-Object -Last 1).Durum -ne 'BASARISIZ') {
        Add-Result 'Betik' 'BASARISIZ' "$_"
    }
}
finally {
    Pop-Location
}

# --- Özet ---------------------------------------------------------------------------------
Write-Host ''
$results | Format-Table -AutoSize | Out-String | Write-Host

$failedCount = @($results | Where-Object { $_.Durum -eq 'BASARISIZ' }).Count

if ($failedCount -eq 0) {
    Write-Host 'SONUC: GECTI' -ForegroundColor Green
    exit 0
}

Write-Host "SONUC: BASARISIZ ($failedCount adim)" -ForegroundColor Red
exit 1
