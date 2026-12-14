#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
# SPDX-License-Identifier: Apache-2.0
# Baut die PC-Vorschau mit den vorhandenen Projektbibliotheken (macOS/Linux).
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build/obj
for env in ws43b-demo ws43b; do
  if [ -d "../.pio/libdeps/$env/lvgl" ]; then
    export BORD_LVGL_PATH="$(cd "../.pio/libdeps/$env/lvgl" && pwd)"
    export BORD_JSON_PATH="$(cd "../.pio/libdeps/$env/ArduinoJson" && pwd)"
    break
  fi
done
if [ -z "${BORD_LVGL_PATH:-}" ]; then
  [ -d build/lvgl ] || git clone -q --depth 1 -b v9.5.0 https://github.com/lvgl/lvgl.git build/lvgl
  [ -d build/ArduinoJson ] || git clone -q --depth 1 -b v7.4.2 https://github.com/bblanchon/ArduinoJson.git build/ArduinoJson
  export BORD_LVGL_PATH="$(cd build/lvgl && pwd)"
  export BORD_JSON_PATH="$(cd build/ArduinoJson && pwd)"
fi
python3 - <<'BUILD'
import concurrent.futures, hashlib, os, pathlib, subprocess
root = pathlib.Path.cwd()
lvgl = pathlib.Path(os.environ['BORD_LVGL_PATH'])
archive = root / 'build/liblvgl.a'
flags = ['-DLV_CONF_INCLUDE_SIMPLE', '-I' + str(root / '../include'), '-I' + str(lvgl)]
if not archive.exists() or any(p.stat().st_mtime > archive.stat().st_mtime for p in [root / 'build.sh', root / '../include/lv_conf.h']):
    sources = sorted((lvgl / 'src').rglob('*.c'))
    def compile_source(source):
        obj = root / 'build/obj' / (hashlib.sha256(str(source).encode()).hexdigest()[:20] + '.o')
        subprocess.run(['cc', '-O2', '-w', *flags, '-c', str(source), '-o', str(obj)], check=True)
        return str(obj)
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 4)) as pool:
        objects = list(pool.map(compile_source, sources))
    subprocess.run(['ar', 'rcs', str(archive), *objects], check=True)
subprocess.run(['c++', '-std=c++17', '-O1', '-Wall', *flags, '-Istub', '-I../src', '-I' + os.environ['BORD_JSON_PATH'] + '/src', 'preview.cpp', '../src/ui.cpp', '../src/signalk.cpp', str(archive), '-o', 'build/preview'], check=True)
BUILD
mkdir -p ../docs
build/preview ../docs
build/preview ../docs setup
build/preview ../docs en
build/preview ../docs setup en
# PPM -> PNG mit Python-Standardbibliothek; kein Pillow erforderlich.
python3 - <<'PNG'
import pathlib, struct, zlib
for source in pathlib.Path('../docs').glob('preview_*.ppm'):
    with source.open('rb') as f:
        assert f.readline().strip() == b'P6'
        w, h = map(int, f.readline().split())
        assert f.readline().strip() == b'255'
        pixels = f.read()
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    scanlines = b''.join(b'\0' + pixels[y*w*3:(y+1)*w*3] for y in range(h))
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(scanlines)) + chunk(b'IEND', b'')
    source.with_suffix('.png').write_bytes(png)
    source.unlink()
    print('PNG:', source.with_suffix('.png'))
PNG
