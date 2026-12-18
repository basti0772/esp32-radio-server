# Kompiliert die ESP32-Firmware mit der gebuendel ten arduino-cli der
# Arduino IDE (Alternative zu PlatformIO, siehe firmware/README.md).
# Das Repo-Layout ist PlatformIO (src/+ include/); arduino-cli braucht ein
# Sketch-Verzeichnis. Dieses Skript spiegelt die Quellen in ein temp.
# Sketch-Verzeichnis und uebersetzt mit FQBN esp32:esp32:nodemcu-32s.
#
# Aufruf:  powershell -ExecutionPolicy Bypass -File firmware\tools\compile_arduino_cli.ps1
# Optional: -Upload -Port COMx   (flasht zusaetzlich auf den angegebenen Port)
param(
    [switch]$Upload,
    [string]$Port = ''
)
$ErrorActionPreference = 'Stop'

$cli = Get-Command arduino-cli -ErrorAction SilentlyContinue
if (-not $cli) {
    $bundled = 'C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
    if (Test-Path $bundled) { $cli = Get-Command $bundled } else {
        Write-Error 'arduino-cli nicht gefunden (weder PATH noch Arduino IDE).'
        exit 2
    }
}
Write-Output "arduino-cli: $($cli.Source)"

$firmware = Split-Path $PSScriptRoot -Parent
$srcDir = Join-Path $firmware 'src'
$sketch = Join-Path $env:TEMP 'ESP32RadioServerSketch'
$build = Join-Path $env:TEMP 'ESP32RadioServerBuild'

if (Test-Path $sketch) { Remove-Item $sketch -Recurse -Force }
New-Item -ItemType Directory -Force -Path $sketch | Out-Null
Copy-Item (Join-Path $srcDir '*') $sketch -Recurse -Force
Copy-Item (Join-Path $firmware 'include\Config.h') $sketch -Force
$secrets = Join-Path $firmware 'include\Secrets.h'
if (Test-Path $secrets) {
    Copy-Item $secrets $sketch -Force
} else {
    Copy-Item (Join-Path $firmware 'include\Secrets.example.h') $sketch -Force
    Write-Warning 'Secrets.h fehlt – Secrets.example.h als Platzhalter kopiert (Werte aendern!).'
}

# main.cpp wird als Header in die .ino eingebunden (ein Sketch-TU) und
# darf danach nicht als eigene .cpp im Sketch liegen (doppeltes setup/loop).
Copy-Item (Join-Path $srcDir 'main.cpp') (Join-Path $sketch 'main_impl.h') -Force
Remove-Item (Join-Path $sketch 'main.cpp') -Force
Set-Content -Path (Join-Path $sketch 'ESP32RadioServerSketch.ino') -Encoding ascii -Value @(
    '// Generiert von compile_arduino_cli.ps1 – nicht editieren.',
    '#include "main_impl.h"'
)

$fqbn = 'esp32:esp32:nodemcu-32s'
& $cli.Source compile --fqbn $fqbn --output-dir $build $sketch
$code = $LASTEXITCODE
Write-Output "Compile ExitCode: $code"
if ($code -ne 0) { exit $code }

if ($Upload) {
    if ([string]::IsNullOrWhiteSpace($Port)) {
        Write-Error '-Upload braucht -Port COMx.'
        exit 2
    }
    Write-Output "Flashe auf $Port ..."
    & $cli.Source upload -p $Port --fqbn $fqbn --input-dir $build $sketch
    $code = $LASTEXITCODE
    Write-Output "Upload ExitCode: $code"
    exit $code
}
exit 0
