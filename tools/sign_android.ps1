<#
.SYNOPSIS
    Signs the Android version for phones. To be run by the author in a terminal of their own: it asks for the key's password.

.DESCRIPTION
    .\tools\sign_android.ps1 [-Apk file] [-Out file] [-Keystore file] [-Install]

    The first run makes the key, for good: a phone only takes an update that is signed with the same key as the version it has.
    keytool and apksigner ask for the password themselves; it is neither shown nor written anywhere. Who loses the key or its
    password can publish no more updates, so keep a copy of the key's folder and note the password down.

    -Apk        what tools\build_android.ps1 -Release made (default bin\android\EvergreenOpen-unsigned.apk)
    -Out        the signed APK (default bin\android\EvergreenOpen-release.apk)
    -Keystore   the key (default %USERPROFILE%\EvergreenOpen-Key\evergreen-release.keystore, outside the repository)
    -Install    put it on the connected phone afterwards
#>
param(
    [string]$Apk,
    [string]$Out,
    [string]$Keystore = (Join-Path $env:USERPROFILE "EvergreenOpen-Key\evergreen-release.keystore"),
    [switch]$Install
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $Apk) { $Apk = Join-Path $root "bin\android\EvergreenOpen-unsigned.apk" }
if (-not $Out) { $Out = Join-Path $root "bin\android\EvergreenOpen-release.apk" }
if (-not $env:ANDROID_HOME) { $env:ANDROID_HOME = "C:\Android-Buildtools\sdk" }
if (-not $env:JAVA_HOME) { $env:JAVA_HOME = "C:\Android-Buildtools\jdk17" }
$buildTools = Get-ChildItem (Join-Path $env:ANDROID_HOME "build-tools") -Directory | Sort-Object { [version]$_.Name } | Select-Object -Last 1
$java = Join-Path $env:JAVA_HOME "bin\java.exe"
$apksigner = Join-Path $buildTools.FullName "lib\apksigner.jar"
if (-not (Test-Path $Apk)) { throw "Es fehlt $Apk. Zuerst: .\tools\build_android.ps1 -Release" }

if (-not (Test-Path $Keystore)) {
    Write-Host ""
    Write-Host "Es gibt noch keinen Schluessel. Er wird jetzt angelegt:" -ForegroundColor Yellow
    Write-Host "  $Keystore"
    Write-Host "Denk dir ein Passwort aus (mindestens 6 Zeichen) und schreib es auf. Beim Tippen ist nichts zu sehen."
    Write-Host ""
    New-Item -ItemType Directory -Force (Split-Path $Keystore) | Out-Null
    & (Join-Path $env:JAVA_HOME "bin\keytool.exe") -genkeypair -keystore $Keystore -storetype PKCS12 -alias evergreen -keyalg RSA -keysize 4096 -validity 20000 -dname "CN=Evergreen Open"
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $Keystore)) { throw "Der Schluessel wurde nicht angelegt." }
    Write-Host ""
    Write-Host "Der Schluessel ist da. Bitte den Ordner $(Split-Path $Keystore) sichern: ohne ihn gibt es keine Updates mehr." -ForegroundColor Yellow
}

Write-Host ""
Write-Host "Zum Unterschreiben das Passwort des Schluessels eingeben:"
& $java -jar $apksigner sign --ks $Keystore --ks-key-alias evergreen --out $Out $Apk
if ($LASTEXITCODE -ne 0) { throw "Nicht unterschrieben (falsches Passwort?)." }
Remove-Item "$Out.idsig" -ErrorAction SilentlyContinue
& $java -jar $apksigner verify --print-certs $Out | Select-String "SHA-256"
if ($LASTEXITCODE -ne 0) { throw "Die Unterschrift ist nicht gueltig." }
Write-Host ("Fertig: {0} ({1:N1} MB)" -f $Out, ((Get-Item $Out).Length / 1MB)) -ForegroundColor Green
if ($Install) {
    & (Join-Path $env:ANDROID_HOME "platform-tools\adb.exe") install -r $Out
    if ($LASTEXITCODE -ne 0) { throw "Nicht installiert. Liegt noch eine Testversion auf dem Telefon, muss sie erst herunter." }
}
