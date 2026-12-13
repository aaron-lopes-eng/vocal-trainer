param(
    [switch]$SkipBuild,
    [string]$OutDir = "dist"
)

$ErrorActionPreference = "Stop"

if (-not $SkipBuild) {
    & (Join-Path $PSScriptRoot "build.ps1") -Config Release -RunTests
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$exePath = Join-Path $PSScriptRoot "build\vs2022\VocalTrainer_artefacts\Release\Standalone\Vocal Trainer.exe"
if (-not (Test-Path $exePath)) {
    throw "Vocal Trainer.exe not found at: $exePath"
}

function Find-ToolBinary([string]$ExeName) {
    $candidates = @()

    $appTools = Join-Path $env:APPDATA "VocalTrainer\tools\$ExeName"
    if (Test-Path $appTools) { $candidates += $appTools }

    $wingetLink = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Links\$ExeName"
    if (Test-Path $wingetLink) { $candidates += $wingetLink }

    $wingetPkg = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
    if (Test-Path $wingetPkg) {
        $found = Get-ChildItem $wingetPkg -Recurse -Filter $ExeName -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found) { $candidates += $found.FullName }
    }

    $cmd = Get-Command $ExeName -ErrorAction SilentlyContinue
    if ($cmd -and $cmd.Source -and (Test-Path $cmd.Source)) { $candidates += $cmd.Source }

    foreach ($c in $candidates) {
        if (Test-Path $c) { return (Resolve-Path $c).Path }
    }
    return $null
}

$ytDlp = Find-ToolBinary "yt-dlp.exe"
$ffmpeg = Find-ToolBinary "ffmpeg.exe"

if (-not $ytDlp)  { throw "yt-dlp.exe not found. Install via: winget install yt-dlp.yt-dlp" }
if (-not $ffmpeg) { throw "ffmpeg.exe not found. Install via: winget install Gyan.FFmpeg" }

$distRoot = Join-Path $PSScriptRoot $OutDir
$bundleDir = Join-Path $distRoot "VocalTrainer-Portable"
$toolsDir = Join-Path $bundleDir "tools"
$zipPath = Join-Path $distRoot "VocalTrainer-Portable-Win64.zip"

if (Test-Path $bundleDir) { Remove-Item -Recurse -Force $bundleDir }
if (Test-Path $zipPath)   { Remove-Item -Force $zipPath }

New-Item -ItemType Directory -Path $toolsDir -Force | Out-Null

Copy-Item $exePath (Join-Path $bundleDir "Vocal Trainer.exe")
Copy-Item $ytDlp   (Join-Path $toolsDir "yt-dlp.exe")
Copy-Item $ffmpeg  (Join-Path $toolsDir "ffmpeg.exe")

$readme = @"
Vocal Trainer - Portable Windows Bundle (64-bit)
================================================

ENGLISH:
1. Extract this entire folder somewhere on your PC (keep the "tools" folder next to Vocal Trainer.exe).
2. Double-click "Vocal Trainer.exe" to launch.
   (If Windows SmartScreen appears, click "More info" -> "Run anyway".)
3. Everything is already included: warm-ups (5/10/15/20 min), exercises, live pitch tuner,
   piano roll + waveform, take recording, local audio tracks, and YouTube URL song import.
4. Click "Audio I/O" in the top bar if you need to choose your microphone or speakers.

PORTUGUES (BR):
1. Extraia toda esta pasta no seu PC (mantenha a pasta "tools" ao lado do Vocal Trainer.exe).
2. Clique duas vezes em "Vocal Trainer.exe" para abrir.
   (Se o Windows SmartScreen aparecer, clique em "Mais informacoes" -> "Executar assim mesmo".)
3. Tudo ja esta incluido: aquecimentos (5/10/15/20 min), exercicios, afinador ao vivo,
   piano roll + waveform, gravacao de takes, faixas locais e importacao de links do YouTube.
4. Clique em "Audio I/O" na barra superior se precisar escolher seu microfone ou fone/caixas.
"@
Set-Content -Path (Join-Path $bundleDir "README.txt") -Value $readme -Encoding UTF8

Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($bundleDir, $zipPath, [System.IO.Compression.CompressionLevel]::Optimal, $true)

$exeMb = [math]::Round((Get-Item (Join-Path $bundleDir "Vocal Trainer.exe")).Length / 1MB, 2)
$zipMb = [math]::Round((Get-Item $zipPath).Length / 1MB, 2)
Write-Output "Portable folder: $bundleDir"
Write-Output "Portable ZIP:    $zipPath ($zipMb MB; exe=$exeMb MB)"
