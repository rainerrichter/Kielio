#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
# SPDX-License-Identifier: Apache-2.0
"""Verify the pinned RGB source and both firmware link maps."""
import hashlib
from pathlib import Path

root = Path(__file__).resolve().parents[1]
sources = {
    "esp_lcd_panel_rgb.inc": "d9a21c4808de49507e33b31044dd01c07a942b172e8cb6ea779e5022d5737416",
    "esp_lcd_common.h": "bbff1d2b72f1f6b255112557a45fef28ce3be5d652541f1203fdc403225b085c",
}
for name, expected in sources.items():
    path = root / "lib/esp_lcd_rgb_override" / name
    if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        raise SystemExit(f"Upstream RGB source changed: {path.relative_to(root)}")

for environment in ("ws43b", "ws43b-demo", "ws43b-demo-tls"):
    path = root / ".pio/build" / environment / "firmware.map"
    if not path.exists():
        raise SystemExit(f"Build {environment} before checking its linker map")
    content = path.read_text()
    if "libesp_lcd.a(esp_lcd_panel_rgb.c.obj)" in content:
        raise SystemExit(f"{environment}: original SDK RGB driver was linked")
    if "src/esp_rgb_panel_override.c.o" not in content:
        raise SystemExit(f"{environment}: local RGB driver is missing")
    print(f"{environment}: pinned RGB source and local driver linkage OK")
