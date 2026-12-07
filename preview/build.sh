#!/usr/bin/env bash
# Baut die PC-Vorschau und erzeugt docs/preview_*.png
# Voraussetzungen: g++, git, python3 mit Pillow (pip install pillow)
set -euo pipefail
cd "$(dirname "$0")"
B=build; mkdir -p "$B/obj"
[ -d "$B/lvgl" ]        || git clone -q --depth 1 -b v9.5.0 https://github.com/lvgl/lvgl.git "$B/lvgl"
[ -d "$B/ArduinoJson" ] || git clone -q --depth 1 -b v7.4.2 https://github.com/bblanchon/ArduinoJson.git "$B/ArduinoJson"

INC="-I. -Istub -I../src -I../include -I$B/lvgl -I$B/ArduinoJson/src"
DEF="-DLV_CONF_INCLUDE_SIMPLE"

# LVGL einmalig kompilieren (ohne demos/examples)
if [ ! -f "$B/liblvgl.a" ]; then
  find "$B/lvgl/src" -name '*.c' -not -path '*/demos/*' -not -path '*/examples/*' \
    | xargs -P "$(nproc)" -I{} sh -c 'o="'$B'/obj/$(echo {} | tr / _).o"; gcc -O2 -w '"$DEF $INC"' -c {} -o "$o"'
  ar rcs "$B/liblvgl.a" "$B"/obj/*.o
fi

g++ -std=c++17 -O1 -Wall $DEF $INC preview.cpp ../src/ui.cpp ../src/signalk.cpp "$B/liblvgl.a" -o "$B/preview" -lm
mkdir -p ../docs
"./$B/preview" ../docs
python3 - <<'PY'
from PIL import Image
import glob, os
for p in glob.glob("../docs/preview_*.ppm"):
    Image.open(p).save(p[:-4] + ".png"); os.remove(p); print("PNG:", p[:-4] + ".png")
PY
