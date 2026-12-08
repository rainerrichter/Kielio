# Contributing to Kielio

Kielio is a Signal K display for Waveshare ESP32-S3-Touch-LCD-4.3B(-BOX).
Issues, tested fixes and hardware reports are welcome.

## Local setup

1. Install PlatformIO Core 6.2.0 and a C/C++ compiler (for desktop tests).
2. The standard build needs no secrets files. Flash it and configure through the
   isolated setup AP. Normal firmware updates retain NVS settings.
3. For optional compile-time import on an unconfigured device, set
   `KIELIO_COMPILED_CONFIG=1`, use ignored `src/secrets.h` and
   `src/signalk_security.h`, and configure `src/config.h` / local PlatformIO flags.
   Do not publish credential-bearing builds. Stored NVS settings take precedence.
4. Build and verify:

```sh
pio run -e ws43b -e ws43b-demo -e ws43b-demo-tls
python3 tools/check_rgb_driver.py
python3 tools/check_connection_policy.py
python3 tools/check_device_settings.py
./preview/build.sh
```

The preview runs parser, unit-conversion, stale-value and simulated LVGL touch
checks, then generates images under `docs/`. It uses the PlatformIO dependencies
when available and requires only Python's standard library for PNG generation.
Hardware tests still require a physical board.
Real HTTPS/WSS negative tests against the separate TLS demo:
`node tools/check_tls_demo.cjs` and `node tools/check_onboarding_demo.cjs` (Node >= 22 and OpenSSL required; see
`docs/secure_connection.md`). These tests must never target a real boat server.

## Architecture and hardware constraints

- `src/main.cpp` handles board startup, Wi-Fi reconnects, WebSocket subscriptions
  and tide REST requests. `src/signalk.cpp` and `src/data.h` handle Signal K data;
  `src/ui.cpp` contains the five display pages and touch interaction.
- Protect shared UI/data access with `esp_lv_adapter_lock()`; the LVGL timer
  callback already holds the lock. Refresh only the active page and keep swipe
  transitions without animation.
- The configured fonts lack German umlauts. Use ASCII UI labels and the available
  degree/symbol glyphs.
- Start Wi-Fi before the RGB LCD. Keep `WiFi.persistent(false)` to avoid Wi-Fi
  configuration writes while the LCD is running.
- Persist settings only before LCD startup or through the safe shutdown/reboot
  path. Flash writes while RGB bounce DMA is active can disable the cache needed
  by the RGB interrupt and crash the device. Stop LCD/VSYNC before deleting the
  LVGL task, then write one bounded NVS blob and reboot. Every reset path must
  also stop RGB before Wi-Fi shutdown and ESP.restart; AP shutdown can otherwise
  trigger a cache-disabled panic. Never save in UI callbacks.
- Keep CA verification enabled on both clients. Never add `setInsecure()`, URL
  tokens, automatic plaintext fallback or credential-bearing redirects. Check
  `connection_policy.h` before any network client is started.
- The pinned SDK lacks X.509 validity-date checks. Both HTTP and WebSocket
  connections must use `KielioSecureClient`, including CA/peer-chain date checks
  before connect returns. Preserve `WEBSOCKETS_NETWORK_TYPE=10` and the adapter
  in `include/WebSocketsNetworkClientSecure.h`; do not silently revert to the stock
  TLS client. The pre-build script gives this header priority; main.cpp asserts
  the selected client type at compile time.
- HTTPS tide polling and WSS run sequentially to limit internal TLS/DMA memory
  use. Do not start a second TLS session while the WebSocket client is connected.
  The LVGL task continues during time sync, connection setup and retry backoff.
- RGB565 buffers need two bytes per pixel, although LVGL 9's `lv_color_t` itself
  occupies three bytes. The current setup uses DIRECT rendering, two framebuffers,
  a 12 MHz pixel clock and 20-line bounce buffers on a board with 16 MB flash
  and 8 MB Octal PSRAM.
- The LVGL pool is 96 KiB for the five pages. Check peak memory use in the desktop
  preview when adding widgets, and verify remaining heap on physical hardware.
- The overview wind dial uses native LVGL draw events, with no image assets,
  animation or full-screen canvas. Invalidate it only when angles/validity/freshness
  change or the theme changes. Relative wind angles are negative to port; COG is
  displayed separately and must not be used as heading to orient the wind dial.
- True wind over water and STW are server values, never derived in the display.
  The overview engine strip uses the first discovered engine consistently and
  identifies it in the footer. Missing values must not silently use another engine.
- Desktop LVGL assertions abort the preview instead of hanging the CI job.
- Tank levels use Signal K ratios (0–1) and volumes use cubic metres internally.
  Keep grey/black water and tank instance IDs separate; the sewage card prefers
  the first black-water instance and otherwise shows the first grey-water instance.
- The SDK is pinned to Arduino 3.1.3 / ESP-IDF 5.3.2. Validate any SDK change with
  the RGB source and link-map checks below and physical hardware tests.

Standalone cold boot on power-only USB, long-duration onboard operation and rare
row shifts still need verification. See the current hardware notes in `README.md`.

## Changing the display driver

Keep the SDK pinned unless you can validate its replacement on hardware.
`src/esp_rgb_panel_override.c` uses unchanged upstream source from the exact SDK
commit and changes only the forced VSYNC restart setting. Preserve the version
guard, licenses and checksum/link-map checks. See `lib/esp_lcd_rgb_override/README.md`.

## Pull requests

Explain the problem, resulting behavior and validation. Include relevant preview
images for UI changes and report the board revision for hardware changes.
Keep work focused; preserve existing Signal K SI units and bounded instance arrays.
Never commit credentials, flash dumps, generated firmware or local server state.

Contributions are accepted under Apache-2.0. Preserve third-party license notices.
