# Host-Unit-Tests der reinen ESP32-Firmware-Module (Etappen 3a/3b).
# Sucht einen g++-Compiler: PATH, sonst die Strawberry-Perl-Installation,
# die mit Lyrion Music Server mitkommt. Ergebnis: ExitCode 0 = alle Tests ok.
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
    $testCpp
)

& $gpp.Source -std=c++17 -O2 -Wall -Wextra -pedantic "-I$src" -o $exe $sources
if ($LASTEXITCODE -ne 0) {
    Write-Error "Kompilierung fehlgeschlagen (Exit $LASTEXITCODE)"
    exit $LASTEXITCODE
}

& $exe
$code = $LASTEXITCODE
Write-Output "Host-Tests ExitCode: $code"
exit $code
