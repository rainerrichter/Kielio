# Project-local RGB driver configuration

This contains unmodified ESP-IDF RGB driver source and its private header from
commit `489d7a2b3a`, exactly matching the SDK recorded in the installed
`framework-arduinoespressif32-libs/versions.txt` (Arduino 3.1.3, ESP-IDF 5.3.2).
The upstream Apache-2.0 license is included.

Sources:

- https://github.com/espressif/esp-idf/blob/489d7a2b3a/components/esp_lcd/rgb/esp_lcd_panel_rgb.c
- https://github.com/espressif/esp-idf/blob/489d7a2b3a/components/esp_lcd/priv_include/esp_lcd_common.h

`src/esp_rgb_panel_override.c` compiles this source as a project object, before
the SDK archives. The SDK's original RGB object must therefore not be pulled
into the final firmware; check the linker map after SDK changes.

The wrapper sets `CONFIG_LCD_RGB_RESTART_IN_VSYNC=0` for this translation unit.
The driver then retains its existing recovery on missed bounce-buffer refills
and explicit restart requests, rather than resetting DMA on every frame. The
upstream comment above `lcd_rgb_panel_try_restart_transmission` describes how
a late forced restart can itself shift a frame.

The wrapper also counts DMA resets for diagnostics. It does not change installed
PlatformIO packages or affect other projects. The IDF version guard requires
review before upgrading the SDK.

SHA-256 of the unchanged upstream files:

- `esp_lcd_panel_rgb.inc`: `d9a21c4808de49507e33b31044dd01c07a942b172e8cb6ea779e5022d5737416`
- `esp_lcd_common.h`: `bbff1d2b72f1f6b255112557a45fef28ce3be5d652541f1203fdc403225b085c`
