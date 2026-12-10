<#
.SYNOPSIS
    Builds, tests and starts Evergreen Open.

.DESCRIPTION
    .\build.ps1 [-Config Debug] [-Test] [-Run] [-Fresh] [-Jobs n]

    -Config Debug   the Debug configuration (the exe stays in build\msvc\Debug)
    -Test           run the tests afterwards (ctest: the sim suites physics, holes, settings)
    -Run            start the game from bin\msvc afterwards
    -Fresh          configure from scratch (cmake --fresh); nothing is deleted

    Linux (WSL, Steam Deck): cmake --preset linux; cmake --build --preset linux

.EXAMPLE
    .\build.ps1                 # Release
    .\build.ps1 -Test -Run
#>
param(
    [ValidateSet("Release", "Debug")][string]$Config = "Release",
    [switch]$Test,
    [switch]$Run,
    [switch]$Fresh,
    # The machine is shared with other builds and with the user: at most 8 jobs.
    [int]$Jobs = 8
)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

Push-Location $root
try {
    $configure = @("--preset", "msvc")
    if ($Fresh) { $configure += "--fresh" }
    & cmake @configure
    if ($LASTEXITCODE -ne 0) { throw "configure failed" }
    $buildPreset = if ($Config -eq "Debug") { "msvc-debug" } else { "msvc" }
    & cmake --build --preset $buildPreset --parallel ([Math]::Min($Jobs, 8))
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
    if ($Test) {
        & ctest --preset msvc
        if ($LASTEXITCODE -ne 0) { throw "tests failed" }
    }
} finally {
    Pop-Location
}

$exe = if ($Config -eq "Debug") { Join-Path $root "build\msvc\Debug\Evergreen.exe" } else { Join-Path $root "bin\msvc\Evergreen.exe" }
Write-Host "game: $exe"
if ($Run) {
    if (-not (Test-Path $exe)) { throw "not found: $exe" }
    Start-Process $exe
}
