param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [switch]$WithVST3,
    [switch]$RunTests,
    [switch]$RunApp
)

$ErrorActionPreference = "Stop"

$vsDevCmd = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat"
if (-not (Test-Path $vsDevCmd)) {
    throw "VsDevCmd.bat not found at $vsDevCmd"
}

$buildDir = Join-Path $PSScriptRoot "build\$Config"
$vstFlag = if ($WithVST3) { "ON" } else { "OFF" }

$cmd = "`"$vsDevCmd`" -arch=amd64 -host_arch=amd64 >nul && " +
       "cmake -S `"$PSScriptRoot`" -B `"$buildDir`" -G Ninja -DCMAKE_BUILD_TYPE=$Config -DVOCAL_TRAINER_BUILD_VST3=$vstFlag && " +
       "cmake --build `"$buildDir`" --parallel"

cmd.exe /c $cmd
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if ($RunTests) {
    & (Join-Path $buildDir "VocalTrainerTests.exe")
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($RunApp) {
    $exe = Join-Path $buildDir "VocalTrainer_artefacts\$Config\Standalone\Vocal Trainer.exe"
    if (-not (Test-Path $exe)) {
        $exe = Join-Path $buildDir "VocalTrainer_artefacts\Standalone\Vocal Trainer.exe"
    }
    Start-Process -FilePath $exe
}
