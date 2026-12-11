<#
.SYNOPSIS
    Builds Evergreen Open for Android (NDK, raylib's Android platform) and packs a debug-signed APK: bin\android\EvergreenOpen.apk.

.DESCRIPTION
    .\tools\build_android.ps1 [-Abi arm64-v8a,x86_64] [-Install] [-Fresh] [-Jobs n]

    -Abi        the ABIs to build and put into the one APK (default both: arm64-v8a for phones, x86_64 for the emulator)
    -Install    adb install -r the APK on the connected device or running emulator afterwards
    -Fresh      configure from scratch (cmake --fresh)
    -Jobs       parallel compile jobs (default 4: the machine is shared)

    No Gradle: aapt2 links the manifest and the resources, the assets and the libraries are added to the zip, zipalign
    aligns it, apksigner signs it with a debug key made once by keytool into work\android\debug.keystore (git-ignored).
    The assets travel as assets/assets/... inside the APK so that assetsDir() ("assets") is the same path as on the
    desktop. The icon: android\res\ (the PNGs of tools\make_icon.py) if that folder exists, else the placeholder
    adaptive icon of android\res_placeholder\.

    Tools are looked for in C:\Android-Buildtools (ANDROID_HOME and JAVA_HOME override); Ninja comes with Visual Studio.

.EXAMPLE
    .\tools\build_android.ps1
    .\tools\build_android.ps1 -Abi x86_64 -Install
#>
param(
    [string[]]$Abi = @("arm64-v8a", "x86_64"),
    [switch]$Install,
    [switch]$Fresh,
    [int]$Jobs = 4
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

function Invoke-Tool {
    param([string]$Exe, [string[]]$Arguments)
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "failed ($LASTEXITCODE): $Exe $($Arguments -join ' ')" }
}

if (-not $env:ANDROID_HOME) { $env:ANDROID_HOME = "C:\Android-Buildtools\sdk" }
if (-not $env:JAVA_HOME) { $env:JAVA_HOME = "C:\Android-Buildtools\jdk17" }
$sdk = $env:ANDROID_HOME
$ndk = Get-ChildItem (Join-Path $sdk "ndk") -Directory | Sort-Object Name | Select-Object -Last 1
if (-not $ndk) { throw "no NDK in $sdk\ndk" }
$env:EVERGREEN_NDK = $ndk.FullName
$buildTools = Get-ChildItem (Join-Path $sdk "build-tools") -Directory | Sort-Object { [version]$_.Name } | Select-Object -Last 1
$androidJar = Join-Path $sdk "platforms\android-34\android.jar"
if (-not (Test-Path $androidJar)) { throw "missing $androidJar" }
if (-not $env:EVERGREEN_NINJA) {
    $ninja = (Get-Command ninja -ErrorAction SilentlyContinue).Source
    if (-not $ninja) {
        $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
        $ninja = Join-Path $vs "Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
    }
    $env:EVERGREEN_NINJA = $ninja
}
if (-not (Test-Path $env:EVERGREEN_NINJA)) { throw "no ninja ($env:EVERGREEN_NINJA)" }

Push-Location $root
try {
    # 1. The native library per ABI.
    $libs = @{}
    foreach ($a in $Abi) {
        $preset = switch ($a) { "arm64-v8a" { "android" } "x86_64" { "android-x64" } default { throw "unknown ABI $a" } }
        $configure = @("--preset", $preset)
        if ($Fresh) { $configure += "--fresh" }
        Invoke-Tool cmake $configure
        Invoke-Tool cmake @("--build", "--preset", $preset, "--parallel", [string][Math]::Min($Jobs, 4))
        $lib = Join-Path $root "build\$preset\libmain.so"
        if (-not (Test-Path $lib)) { throw "no library: $lib" }
        $libs[$a] = $lib
    }

    # 2. Resources and manifest -> linked.apk
    $work = Join-Path $root "build\apk"
    New-Item -ItemType Directory -Force $work | Out-Null
    $resDir = if (Test-Path (Join-Path $root "android\res")) { Join-Path $root "android\res" } else { Join-Path $root "android\res_placeholder" }
    Write-Host "icon resources: $resDir"
    $resZip = Join-Path $work "res.zip"
    $themeZip = Join-Path $work "theme.zip"
    $linked = Join-Path $work "linked.apk"
    $unaligned = Join-Path $work "unaligned.apk"
    $aligned = Join-Path $work "aligned.apk"
    Remove-Item $resZip, $themeZip, $linked, $unaligned, $aligned -ErrorAction SilentlyContinue
    $aapt2 = Join-Path $buildTools.FullName "aapt2.exe"
    Invoke-Tool $aapt2 @("compile", "--dir", $resDir, "-o", $resZip)
    Invoke-Tool $aapt2 @("compile", "--dir", (Join-Path $root "android\res_common"), "-o", $themeZip)
    Invoke-Tool $aapt2 @("link", "-o", $linked, "--manifest", (Join-Path $root "android\AndroidManifest.xml"), "-I", $androidJar,
                         "--min-sdk-version", "26", "--target-sdk-version", "34", $resZip, $themeZip)

    # 2b. The one Java class (immersive mode): javac + d8 -> classes.dex
    $javaOut = Join-Path $work "java"
    Remove-Item $javaOut -Recurse -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $javaOut | Out-Null
    $javaSrc = Get-ChildItem (Join-Path $root "android\java") -Recurse -Filter *.java | ForEach-Object { $_.FullName }
    Invoke-Tool (Join-Path $env:JAVA_HOME "bin\javac.exe") (@("--release", "8", "-cp", $androidJar, "-d", $javaOut) + $javaSrc)
    $classFiles = Get-ChildItem $javaOut -Recurse -Filter *.class | ForEach-Object { $_.FullName }
    Invoke-Tool (Join-Path $buildTools.FullName "d8.bat") (@("--lib", $androidJar, "--min-api", "26", "--output", $javaOut) + $classFiles)
    $dex = Join-Path $javaOut "classes.dex"

    # 3. The libraries and the assets into the zip. The assets are added here, not by aapt2 -A: aapt2 on Windows writes the
    #    sub-folders' entries with backslashes (assets/assets\models\...), which the AssetManager cannot find.
    Copy-Item $linked $unaligned
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [System.IO.Compression.ZipFile]::Open($unaligned, [System.IO.Compression.ZipArchiveMode]::Update)
    try {
        $assetRoot = (Resolve-Path (Join-Path $root "assets")).Path
        foreach ($f in Get-ChildItem $assetRoot -Recurse -File) {
            $rel = $f.FullName.Substring($assetRoot.Length + 1).Replace("\", "/")
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $f.FullName, "assets/assets/$rel", [System.IO.Compression.CompressionLevel]::Optimal)
        }
        [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $dex, "classes.dex", [System.IO.Compression.CompressionLevel]::Optimal)
        foreach ($a in $libs.Keys) {
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $libs[$a], "lib/$a/libmain.so", [System.IO.Compression.CompressionLevel]::Optimal)
        }
    } finally { $zip.Dispose() }

    # 4. Align, sign (a debug key, made once).
    Invoke-Tool (Join-Path $buildTools.FullName "zipalign.exe") @("-f", "-p", "4", $unaligned, $aligned)
    $keystore = Join-Path $root "work\android\debug.keystore"
    if (-not (Test-Path $keystore)) {
        New-Item -ItemType Directory -Force (Split-Path $keystore) | Out-Null
        Invoke-Tool (Join-Path $env:JAVA_HOME "bin\keytool.exe") @("-genkeypair", "-keystore", $keystore, "-storepass", "android", "-keypass", "android",
            "-alias", "debug", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=Evergreen Open Debug")
    }
    $out = Join-Path $root "bin\android\EvergreenOpen.apk"
    New-Item -ItemType Directory -Force (Split-Path $out) | Out-Null
    Invoke-Tool (Join-Path $buildTools.FullName "apksigner.bat") @("sign", "--ks", $keystore, "--ks-pass", "pass:android", "--ks-key-alias", "debug", "--out", $out, $aligned)
    Remove-Item "$out.idsig" -ErrorAction SilentlyContinue
    Write-Host ("apk: {0} ({1:N1} MB)" -f $out, ((Get-Item $out).Length / 1MB))
    if ($Install) { Invoke-Tool (Join-Path $sdk "platform-tools\adb.exe") @("install", "-r", $out) }
} finally {
    Pop-Location
}
