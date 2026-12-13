param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [switch]$WithVST3,
    [switch]$RunTests,
    [switch]$RunApp,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"

$buildDir = Join-Path $PSScriptRoot "build\vs2022"
if ($Clean -and (Test-Path $buildDir)) {
    Remove-Item -Recurse -Force $buildDir
}

$vstFlag = if ($WithVST3) { "ON" } else { "OFF" }

cmake -S "$PSScriptRoot" -B "$buildDir" -G "Visual Studio 17 2022" -A x64 "-DVOCAL_TRAINER_BUILD_VST3=$vstFlag"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build "$buildDir" --config $Config --parallel
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

if ($RunTests) {
    $testExe = Join-Path $buildDir "$Config\VocalTrainerTests.exe"
    if (-not (Test-Path $testExe)) {
        $testExe = Join-Path $buildDir "VocalTrainerTests.exe"
    }
    & $testExe
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($RunApp) {
    $exe = Join-Path $buildDir "VocalTrainer_artefacts\$Config\Standalone\Vocal Trainer.exe"
    if (-not (Test-Path $exe)) {
        $exe = Join-Path $buildDir "VocalTrainer_artefacts\Standalone\Vocal Trainer.exe"
    }
    Start-Process -FilePath $exe
}
