# Host-Unit-Tests der reinen ESP32-Firmware-Module (Etappen 3a/3b).
# Sucht einen g++-Compiler: PATH, sonst die Strawberry-Perl-Installation,
# die mit Lyrion Music Server mitkommt. Ergebnis: ExitCode 0 = alle Tests ok.
param([switch]$S2)
$ErrorActionPreference = 'Stop'

$gpp = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $gpp) {
    $candidate = 'C:\Program Files\Lyrion\Perl\c\bin\g++.exe'
    if (Test-Path $candidate) {
        $env:PATH = (Split-Path $candidate) + ';' + $env:PATH
        $gpp = Get-Command g++ -ErrorAction Stop
    } else {
        Write-Error 'Kein g++ gefunden (PATH oder Strawberry-Perl-Pfad).'
        exit 2
    }
}
Write-Output "Compiler: $($gpp.Source)"

$firmware = Split-Path $PSScriptRoot -Parent
$src = Join-Path $firmware 'src'
$testCpp = Join-Path $PSScriptRoot 'host\test_main.cpp'
$exe = Join-Path $env:TEMP 'esp32_host_tests.exe'
$web = Join-Path $env:TEMP ('radio-host-web-' + [guid]::NewGuid())
& python (Join-Path (Split-Path $firmware -Parent) 'web\tools\build_web.py') --out $web
if ($LASTEXITCODE -ne 0) { throw 'Web asset build failed' }
# Desktop compiler reads the same byte arrays without the ESP32 placement attribute.
Set-Content (Join-Path $web 'Arduino.h') '#define PROGMEM' -Encoding ascii

$sources = @(
    (Join-Path $src 'SlimProtoParser.cpp'),
    (Join-Path $src 'DiscoveryProtocol.cpp'),
    (Join-Path $src 'PlayerSession.cpp'),
    (Join-Path $src 'CometdProtocol.cpp'),
    (Join-Path $src 'StreamUrl.cpp'),
    (Join-Path $src 'StreamResolver.cpp'),
    (Join-Path $src 'HttpChunkedDecoder.cpp'),
    (Join-Path $src 'IcyMetadata.cpp'),
    (Join-Path $src 'PlaybackController.cpp'),
    (Join-Path $src 'StationStore.cpp'),
    (Join-Path $src 'ScpiCommands.cpp'),
    (Join-Path $src 'RadioBrowserClient.cpp'),
    (Join-Path $src 'RadioBrowserMenu.cpp'),
    (Join-Path $src 'WebPage.cpp'),
    (Join-Path $web 'WebAssets.cpp'),
    $testCpp
)

$targetFlags = @()
if ($S2) {
    $targetFlags = @('-DCONFIG_IDF_TARGET_ESP32S2=1')
    $exe = Join-Path $env:TEMP 'esp32s2_host_tests.exe'
}
& $gpp.Source -std=c++17 -O2 -Wall -Wextra -pedantic @targetFlags "-I$src" "-I$web" -o $exe $sources
if ($LASTEXITCODE -ne 0) {
    Write-Error "Kompilierung fehlgeschlagen (Exit $LASTEXITCODE)"
    exit $LASTEXITCODE
}

& $exe
$code = $LASTEXITCODE
Write-Output "Host-Tests ExitCode: $code"
exit $code
