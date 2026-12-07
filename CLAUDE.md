# Kielio development context

ESP32-S3 / Waveshare ESP32-S3-Touch-LCD-4.3B(-BOX), 800x480 RGB LCD and GT911 touch.
Signal K data arrives over Wi-Fi using WebSocket subscriptions and REST for tides.

## Build and verification

- Copy src/secrets.example.h to ignored src/secrets.h; use placeholders in CI.
- pio run -e ws43b -e ws43b-demo
- python3 tools/check_rgb_driver.py
- ./preview/build.sh (renders previews and runs parser/touch tests)
- Keep credentials, private paths, flash backups and runtime state out of Git.

## Architecture

- src/main.cpp: board setup, Wi-Fi reconnect, Signal K subscriptions and tide REST.
- src/signalk.cpp and src/data.h: SI values, dynamic battery/engine IDs and bounded arrays.
- src/ui.cpp: navigation, up to 3 batteries, up to 2 engines, swipe/tap/hold input.
- UI/data access requires esp_lv_adapter_lock(); the LVGL timer already holds it.
- Fonts lack German umlauts; use ASCII UI labels plus degree/symbol glyphs.
- Only refresh the active page. Swipe switches pages without animation.

## Hardware constraints

- 16 MB flash, 8 MB Octal PSRAM; pinned Arduino 3.1.3 / ESP-IDF 5.3.2.
- Start Wi-Fi before LCD; WiFi.persistent(false) avoids later configuration writes.
- RGB565 uses 2 bytes/pixel; LVGL 9 lv_color_t itself is 3 bytes.
- DIRECT mode, two framebuffers, 12 MHz pixel clock, 20-line bounce buffers.
- src/esp_rgb_panel_override.c compiles the exact SDK RGB source with forced
  per-VSYNC restart disabled. Recovery on missed refills remains enabled.
- Do not change SDK version without validating the pinned RGB source and link map.
- Hardware startup, touch, themes and demo data have been tested. Rare row shifts
  motivated the driver override; long-duration onboard testing remains open.
- A power cycle once left a blank, lit/color screen; a controlled USB reset restored
  normal UI and Signal K. Standalone cold boot on power-only USB is not yet verified.

## Licensing

Apache-2.0 for original code; preserve third-party headers, NOTICE and LICENSES.
