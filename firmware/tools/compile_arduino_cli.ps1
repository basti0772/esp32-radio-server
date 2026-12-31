# Kompiliert die ESP32-Firmware mit der gebuendel ten arduino-cli der
# Arduino IDE (Alternative zu PlatformIO, siehe firmware/README.md).
# Das Repo-Layout ist PlatformIO (src/+ include/); arduino-cli braucht ein
# Sketch-Verzeichnis. Dieses Skript spiegelt die Quellen in ein temp.
# Sketch-Verzeichnis. Standard NodeMCU-32S, alternativ -Target esp32s2.
#
# Aufruf:  powershell -ExecutionPolicy Bypass -File firmware\tools\compile_arduino_cli.ps1
# Optional: -Upload -Port COMx   (flasht zusaetzlich auf den angegebenen Port)
param(
    [switch]$Upload,
    [string]$Port = '',
    [ValidateSet('nodemcu-32s','esp32s2')]
    [string]$Target = 'nodemcu-32s',
    [switch]$WebFrontend,
    [ValidateSet(4,8,16,32,48,64)][int]$BufferKiB = 16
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

if (Test-Path $sketch) {
    $workspace = Join-Path $env:TEMP ('radio-' + [guid]::NewGuid())
    $sketch = Join-Path $workspace 'ESP32RadioServerSketch'
    $build = Join-Path $workspace 'ESP32RadioServerBuild'
}
New-Item -ItemType Directory -Force -Path $sketch | Out-Null
Copy-Item (Join-Path $srcDir '*') $sketch -Recurse -Force
if ($WebFrontend) {
    $generator = Join-Path (Split-Path $firmware -Parent) 'web\tools\build_web.py'
    & python $generator --out $sketch
    if ($LASTEXITCODE -ne 0) { throw 'Web asset build failed' }
}
$config = [IO.File]::ReadAllText((Join-Path $firmware 'include\Config.h'))
$flags = "#define PROXY_BUFFER_KIB $BufferKiB`n"
if ($WebFrontend) { $flags += "#define ENABLE_WEB_FRONTEND 1`n" }
[IO.File]::WriteAllText((Join-Path $sketch 'Config.h'), $flags + $config)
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
if ($Target -eq 'esp32s2') {
    $fqbn = 'esp32:esp32:esp32s2:CDCOnBoot=cdc,UploadMode=cdc,FlashSize=4M,PartitionScheme=min_spiffs,PSRAM=disabled'
}
Write-Output "Board: $fqbn"
# NodeMCU-32S has no PartitionScheme menu. Select the core's 4 MiB
# min_spiffs profile and match the CLI size check to each 0x1e0000 slot.
& $cli.Source compile --fqbn $fqbn --build-property 'build.partitions=min_spiffs' --build-property 'upload.maximum_size=1966080' --output-dir $build $sketch
$code = $LASTEXITCODE
Write-Output "Compile ExitCode: $code"
if ($code -ne 0) { exit $code }

# Fail closed if a core update or a board override changes the generated layout.
$table = [IO.File]::ReadAllBytes((Join-Path $build 'ESP32RadioServerSketch.ino.partitions.bin'))
$layout = @(
    'nvs:1:2:9000:5000', 'otadata:1:0:E000:2000',
    'app0:0:16:10000:1E0000', 'app1:0:17:1F0000:1E0000',
    'spiffs:1:130:3D0000:20000', 'coredump:1:3:3F0000:10000'
)
for ($i=0; $i -lt $layout.Count; $i++) {
    $p = 32 * $i
    $name = [Text.Encoding]::ASCII.GetString($table,$p+12,16).TrimEnd([char]0)
    $entry = '{0}:{1}:{2}:{3:X}:{4:X}' -f $name,$table[$p+2],$table[$p+3],
        [BitConverter]::ToUInt32($table,$p+4),[BitConverter]::ToUInt32($table,$p+8)
    if ([BitConverter]::ToUInt16($table,$p) -ne 0x50AA -or $entry -cne $layout[$i]) {
        throw "Unexpected partition $entry"
    }
}
Write-Output 'Verified min_spiffs layout (4 MiB)'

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
