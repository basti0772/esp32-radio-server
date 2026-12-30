"""Build Pages firmware only in a clean public checkout. No upload or device access."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TARGETS = {
    'ESP32': ('nodemcu-32s', 0),
    'ESP32-S2': ('esp32s2:CDCOnBoot=cdc,UploadMode=cdc,FlashSize=4M,PartitionScheme=min_spiffs,PSRAM=disabled', 2)
}
SKETCH = 'ESP32RadioServerSketch'
APP = SKETCH + '.ino'
NAMES = [APP+'.bootloader.bin', APP+'.partitions.bin', 'boot_app0.bin', APP+'.bin']


def check(ok, error):
    if not ok:
        raise ValueError(error)


def package(chip, props, folder, dest, version):
    recipe = props['tools.esptool_py.upload.pattern_args']
    pairs = re.findall(r'(0x[\da-fA-F]+)\s+"([^"]+\.bin)"', recipe)
    mcu = chip.lower().replace('-', '')
    check(props['build.mcu'] == mcu and '--chip '+mcu+' ' in recipe, 'wrong chip')
    check(props['build.partitions'] == 'min_spiffs' and props['build.flash_size'] == '4MB', 'layout')
    check([Path(p).name for _, p in pairs] == NAMES and recipe.count('.bin') == 4, 'recipe')
    check([int(a, 16) for a, _ in pairs] == [4096, 32768, 57344, 65536], 'offsets')
    check(Path(props['runtime.platform.path']).name == '4.0.0', 'core')
    merged = (folder/(APP+'.merged.bin')).read_bytes()
    check(len(merged) == 4194304, 'merged size')
    dest.mkdir(parents=True, exist_ok=True)
    parts = []
    for i, (offset, source) in enumerate(pairs):
        address = int(offset, 16)
        data = (Path(source) if i == 2 else folder/NAMES[i]).read_bytes()
        check(0 < len(data) <= [28672,4096,8192,1966080][i], 'overlap')
        check(merged[address:address+len(data)] == data, 'merge mismatch')
        if i in (0,3):
            check(data[0] == 233 and struct.unpack_from('<H',data,12)[0] == TARGETS[chip][1], 'chip header')
        if i == 1:
            layout = [struct.unpack_from('<HBBII', data, n*32) for n in range(4)]
            check(layout == [(0x50aa,1,2,0x9000,0x5000),(0x50aa,1,0,0xe000,8192),
                             (0x50aa,0,16,65536,1966080),(0x50aa,0,17,0x1f0000,1966080)], 'NVS/OTA')
        if i == 2:
            check(len(data)==8192 and data[:4]==b'\x01\x00\x00\x00' and data[4096:4100]==bytes(4), 'OTA not factory')
        if i == 3:
            check(version.encode() in data and b'CHANGE_ME_PASSWORD' not in data, 'release template')
        filename = ['boot','table','ota','app'][i]+'.bin'
        (dest/filename).write_bytes(data)
        parts.append(dict(file=filename, address=address, size=len(data), sha256=hashlib.sha256(data).hexdigest()))
    return parts


def build(cli, dest, version, chip, tmp, existing):
    sketch = tmp/SKETCH
    folder = tmp/'ESP32RadioServerBuild'
    if not existing:
        shutil.copytree(ROOT/'firmware/src',sketch)
        check(not (sketch/'Secrets.h').exists(),'private sketch')
        (sketch/'main.cpp').rename(sketch/'main_impl.h')
        (sketch/APP).write_text('#include "main_impl.h"\n')
        shutil.copy(ROOT/'firmware/include/Config.h',sketch)
        (sketch/'Secrets.example.h').write_text('namespace secrets { constexpr char kWifiSsid[]=""; constexpr char kWifiPassword[]=""; }\n')
        subprocess.run(['python', ROOT/'web/tools/build_web.py','--out',sketch],check=True)
    args = [cli,'compile','--fqbn','esp32:esp32:'+TARGETS[chip][0],
            '--build-property','build.partitions=min_spiffs','--build-property','upload.maximum_size=1966080',
            '--output-dir',folder]
    props = subprocess.check_output([*args,'--show-properties=expanded',sketch],text=True)
    if not existing:
        subprocess.run([*args,'--jobs','3',sketch],check=True)
    return package(chip,dict(l.split('=',1) for l in props.splitlines() if '=' in l),folder,dest/chip,version)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--cli',default='arduino-cli')
    parser.add_argument('--existing',type=Path,help='Local verification only, never used for deployment')
    parser.add_argument('--out',type=Path,required=True)
    opt = parser.parse_args()
    check(not (ROOT/'firmware/include/Secrets.h').exists(),'use a public checkout')
    version = re.search(r'kFirmwareVersion = "([\w.-]+)"',(ROOT/'firmware/include/Config.h').read_text(encoding='utf8'))[1]
    result = {}
    for chip in TARGETS:
        with tempfile.TemporaryDirectory() as work:
            folder = opt.existing/('classic' if chip=='ESP32' else 's2') if opt.existing else Path(work)
            result[chip] = build(opt.cli,opt.out,version,chip,folder,bool(opt.existing))
    (opt.out/'manifest.json').write_text(json.dumps(dict(version=version,targets=result),indent=2))
