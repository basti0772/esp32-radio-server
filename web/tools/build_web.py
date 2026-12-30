"""Generate ESP32-only assets from explicitly approved shared resources."""
import argparse
import gzip
import hashlib
import io
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FILES = {
    "index.html": "text/html; charset=utf-8",
    "css/style.css": "text/css; charset=utf-8",
    "js/app.js": "text/javascript; charset=utf-8",
    "icons/radio.svg": "image/svg+xml",
    "icons/cover.svg": "image/svg+xml",
}


def resources(source):
    source = source.resolve()
    for path, mime in sorted(FILES.items()):
        file = (source / path).resolve(strict=True)
        if not file.is_relative_to(source):
            raise ValueError(path)
        raw = file.read_bytes().decode("utf-8").replace("\r\n", "\n").encode()
        out = io.BytesIO()
        with gzip.GzipFile(filename="", fileobj=out, mode="wb", mtime=0, compresslevel=9) as f:
            f.write(raw)
        data = out.getvalue()
        yield path, mime, hashlib.sha256(data).hexdigest(), data


def build(dest, source=ROOT / "web/src"):
    arrays, rows, size = [], [], 0
    for i, (path, mime, digest, data) in enumerate(resources(source)):
        name = f"asset{i}"
        size += len(data)
        arrays.append(f"static const uint8_t {name}[] PROGMEM = {{")
        for j in range(0, len(data), 20):
            arrays.append(",".join(map(str, data[j:j+20])) + ",")
        arrays.append("};")
        rows.append(f'    {{"/{path}", "{mime}", "\\"{digest}\\"", {name}, sizeof({name})}},')
        print(path, len(data))
    header = """#pragma once
#include <stddef.h>
#include <stdint.h>
namespace web {
struct Asset {
    const char *path, *mime, *etag;
    const uint8_t* bytes;
    size_t size;
};
extern const Asset assets[];
extern const size_t count;
}
"""
    cpp = ['#include "WebAssets.h"', '#include <Arduino.h>', 'namespace web {',
           *arrays, 'const Asset assets[] PROGMEM = {', *rows, '};',
           'const size_t count = sizeof(assets)/sizeof(assets[0]);', '}']
    dest.mkdir(parents=True, exist_ok=True)
    for name, text in [('WebAssets.h', header), ('WebAssets.cpp', '\n'.join(cpp)+'\n')]:
        (dest / name).write_bytes(text.encode())
    print('gzip total', size)
    return size


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("--out", type=Path, default=ROOT / "firmware/generated")
    build(cli.parse_args().out)
