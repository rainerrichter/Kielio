# Kielio - Boat Data Display

**English** · [Deutsch](README.de.md)

**Signal K dashboard for ESP32 touch displays.**

[GitHub](https://github.com/rainerrichter/Kielio) · [Build check](https://github.com/rainerrichter/Kielio/actions/workflows/ci.yml) · [Apache-2.0](LICENSE)

Signal K display with five pages: navigation, batteries, engines, tanks and overview, on a
**Waveshare ESP32-S3-Touch-LCD-4.3B(-BOX)** (800×480, touch).
Kielio is **bilingual**: the display, the setup screen and the setup web page are available
in English and German, and you can switch the language on the device at any time.

![Overview page with demo data](docs/preview_overview_en.png)

| Navigation | Night mode (red light) |
|---|---|
| ![Navigation](docs/preview_tag_en.png) | ![Night](docs/preview_nacht_en.png) |

| Batteries | Engines |
|---|---|
| ![Batteries](docs/preview_batterien_en.png) | ![Engines](docs/preview_motoren_en.png) |

| Tanks | Setup screen |
|---|---|
| ![Tanks](docs/preview_tanks_en.png) | ![Setup](docs/preview_setup_en.png) |

| German UI: overview | Stale values greyed out (German UI) |
|---|---|
| ![Overview German](docs/preview_overview.png) | ![Stale](docs/preview_veraltet.png) |

The images are real renderings of the UI code (`src/ui.cpp`) with sample data,
generated on a PC with `preview/build.sh`. Colours and sharpness on the device may differ slightly.

## How it works

```
Sensors (NMEA 0183/2000) ─┐
Tide model → signalk-tides ┼─► Signal K server (Raspberry Pi, TLS port 3443)
                           │            │  Wi-Fi, WSS + HTTPS
                           │            ▼
                           └──  ESP32-S3 display (standalone, only needs power)
```

## 1. Prepare the Raspberry Pi / Signal K

1. Signal K admin (`http://<pi>:3000`) → **Appstore** → install **signalk-tides**.
   The current [version 2.0 or later](https://github.com/openwatersio/signalk-tides) calculates
   predictions locally with Slackwater and needs no API key. Older versions use other
   data sources; check the version installed on your boat server.
   In the **Data Browser**, check that `environment.tide.*` arrives.
2. Use a current, patched Signal K server with **HTTPS/WSS and device authentication**.
   By default Kielio uses TLS with certificate validation and a read-only token.
   Anonymous read access is not needed.
   Setup: [Secure connection](docs/secure_connection.md) (German).
3. Give the Pi a **fixed IP** (the OpenPlotter hotspot is usually `10.10.10.1`).

## 2. Open the project in VS Code

1. Install VS Code + the **PlatformIO IDE** extension (suggested when you open the folder).
2. Open this folder (*File → Open Folder*).
3. Connect the display via USB-C and flash the standard build:

   ```sh
   pio run -e ws43b -t upload
   ```

4. On first start Kielio opens its own setup Wi-Fi and shows a QR code and password.
   The **English/Deutsch** button at the top right switches the setup language.
   Connect with your phone and open **http://192.168.4.1**.
5. Enter the boat Wi-Fi, Signal K host, HTTPS port and public CA certificate.
   The language selector at the top of the page also sets the display language.
   For operation without internet, set a reachable local NTP server.
   After saving, the display restarts and sends the device request itself.
6. Reconnect your phone to the **boat Wi-Fi**, open the Signal K admin UI and log in
   as administrator. Under **Security → Settings**, **Allow New Device Registration**
   must be enabled.
7. Under **Security → Access Requests**, click the request **Kielio - Borddisplay**.
   You can compare the **Client ID** with the device ID on the Kielio setup page.
8. Set **Permissions: Read Only** and **Authentication Timeout: NEVER**, then click
   **Approve**. The display then has permanent read-only access; the token does not expire.
9. Kielio picks up and stores the token automatically and restarts once more.
   The header then shows **Signal K TLS** and the values appear.
   There is no need to copy the token by hand; administrator credentials are only
   entered in the Signal K admin UI.

After approval the display is listed under **Security → Devices**, where its access
can be revoked at any time. If no request appears, first check
**Allow New Device Registration**, the Wi-Fi connection and the status on the display.

Wi-Fi, server, CA, device ID, token and language survive normal firmware updates and
restarts. The standard firmware contains no personal credentials.
Later changes are available via the gear icon at the bottom right.
Setup restarts the display into a separate setup mode;
no configuration web server runs during normal operation.
[Detailed guide and limits](docs/secure_connection.md) (German).

On the first build PlatformIO downloads the ESP32 package (arduino-esp32 3.1.3) and the
libraries LVGL 9.5, ArduinoJson and WebSockets automatically (several hundred MB).

## Operation

- **Swipe left:** navigation → batteries → engines → tanks → overview → navigation.
- **Swipe right:** back, also wrapping around. Pages switch without animation.
- **Short tap:** day ↔ night (red light)
- **Long press:** backlight off; a short tap turns it back on
  (on this board the backlight can only be switched on/off, not dimmed)
- **Gear icon at the bottom right:** after confirmation opens setup (restart). In the same
  dialog the **English/Deutsch** button switches the language; the display stores it and
  restarts. Existing devices stay in German until switched.
- Values not updated for more than 15 s are greyed out (tide values excepted).

The batteries page automatically detects the first three battery instances from Signal K.
It shows the name (otherwise the instance ID), state of charge, voltage, current, temperature
and time remaining. The current sign follows Signal K: positive = discharging,
negative = charging. Missing values appear as `--`.

The engines page detects up to two propulsion instances. It shows name, engine state,
RPM, coolant and engine temperature, oil pressure, alternator voltage and engine hours.
With only one battery or engine the card fills the width.
Only the matching fields under `electrical.batteries.<ID>.*` and `propulsion.<ID>.*`
are subscribed. Units are converted from Signal K (Hz, K, Pa, s and state of charge as
a ratio) to RPM, °C, bar, hours and percent.

The tanks page shows fuel, fresh water and waste water, each with a percentage and a
level bar. Contents and capacity are shown in litres when the server provides them.
Missing or invalid levels appear as `--`; after 15 seconds without an update the values
are greyed out and the level is labelled as stale. An empty tank (`0 %`) is a valid value.

Kielio uses the [standard Signal K tank paths](https://github.com/SignalK/specification/blob/master/schemas/groups/tanks.json)
`tanks.fuel.<ID>`, `tanks.freshWater.<ID>`, `tanks.blackWater.<ID>` and
`tanks.wasteWater.<ID>` with the fields `name`, `currentLevel`, `currentVolume`
and `capacity`. For each type the first detected instance is shown. `currentLevel`
is a ratio from 0 to 1; volume and capacity are converted from m³ to litres. The
waste water card prefers **black water**, otherwise **grey water**, and names the type
it uses. Both types are stored separately and never added up. If both exist, the grey
water tank is not shown additionally on this page.

The **overview** combines the most important data underway in its own instrument view
for 800 × 480 pixels:

- Wind dial relative to the bow: port on the left, starboard on the right. The filled
  pointer shows the apparent wind (AWA), the outlined pointer the true wind angle
  through the water (TWA). The apparent wind speed (AWS) is in the centre.
  The dial is not a compass rose; course over ground (COG) is shown separately with SOG.
- Large values for speed over ground (SOG), speed through water (STW), depth below the
  transducer and true wind speed through the water (TWS).
- RPM, coolant temperature, oil pressure and alternator voltage of the first detected
  engine. Its name or instance ID is shown at the bottom left; all values come from this
  engine, without falling back to another battery or engine. Both engines remain
  visible on the engines page.

STW and true wind are taken directly from `navigation.speedThroughWater`,
`environment.wind.speedTrue` and `environment.wind.angleTrueWater`
(see [navigation](https://github.com/SignalK/specification/blob/master/schemas/groups/navigation.json)
and [wind](https://github.com/SignalK/specification/blob/master/schemas/groups/environment.json)).
The display does not calculate them from GPS or other data.
Missing or invalid values stay `--`; missing wind angles hide the corresponding
pointer. Stale values and pointers are greyed out; with stale apparent wind data
`WIND STALE` is shown as well. Day/night and the tap/long-press controls also work
on this page.

## Local demo test

A separately installed [Signal K server](https://github.com/SignalK/signalk-server) can
provide simulated data for all display fields. The server itself is not part of the
project; only the demo script is included. Use a current, patched server version
(see [Security](#security)). Pass the installation folder:

**For TLS and authentication:** the [TLS demo guide](docs/secure_connection.md#lokale-tls-demo)
(German) creates a local CA and a read-only device token and uses `ws43b-demo-tls`.
The following steps describe the explicitly unencrypted legacy demo
with `SK_USE_TLS=0`. It must not use a token; `src/signalk_security.h` must be
missing or contain an empty `SK_AUTH_TOKEN`.

```bash
node tools/signalk_demo.cjs /path/to/signalk-server
```

Alternatively set the path via `KIELIO_SIGNALK_SERVER`. Without it, the script looks under
`.pio/signalk-server/node_modules/signalk-server`.
The server uses its own configuration under `.pio/signalk-demo`, allows read access
and sends new values every second. The station is explicitly named `DEMO Cuxhaven`;
all measurements and tide values are simulated. Stop with `Ctrl+C`.

Computer and display must be on the same Wi-Fi. Copy `platformio.local.example.ini` to
`platformio.local.ini` and enter the IP address of the demo computer there.
The local file is excluded from Git; the example address is
`192.168.1.100:3000`. Flash the demo firmware:

```bash
pio run -e ws43b-demo -t upload
```

The top right should then show `Signal K OK`. Expected values are, for example,
about 6.4 m depth, 5.5 kn speed, 245° course, 14 kn apparent wind, 1013 hPa and
8.6 °C water. Depth, speed, course and wind change slowly.
The demo also simulates the batteries Verbraucher, Starter and Bugstrahl
(service, starter, bow thruster) and two running engines (port/starboard) at about 2200 RPM.
The tanks page gets a diesel tank (150 l, about 71 %), a fresh water tank
(240 l, about 38 %) and a black water tank (60 l, about 64 %). The levels
change slowly; all values are simulated.
For the overview the demo also provides speed through water and matching true wind
through the water. Only the demo script calculates a synthetic wind triangle without
leeway for this; the display client receives regular Signal K values.
The standard build `pio run -e ws43b -t upload` uses the stored configuration; without
setup it starts the setup Wi-Fi. Compile-time credentials are only imported on first
start with `KIELIO_COMPILED_CONFIG=1` (demo/developer option). Stored settings take
precedence. Switching to the legacy demo build does not overwrite an existing TLS
configuration.

## Structure

| Path | Content |
|---|---|
| `src/main.cpp` | Board start, Wi-Fi, Signal K WebSocket + REST |
| `src/signalk.cpp` | Signal K paths → data, ISO times, units |
| `src/ui.cpp` | User interface (LVGL 9), German/English texts via `tr()` |
| `src/config.h` | IP, port, time zone, timings |
| `src/device_settings.*` | Validation and persistent device configuration in NVS, including language |
| `src/setup_portal.*`, `include/setup_page.h` | Separate setup Wi-Fi and bilingual phone form |
| `src/device_enrollment.*` | HTTPS device request and approval polling |
| `src/secrets.h` | Optional compile-time credentials (not in the repository) |
| `src/signalk_security.h` | CA certificate and device token (not in the repository) |
| `src/connection_policy.h` | Blocks missing TLS configuration, missing time and tokens over HTTP |
| `include/lv_conf.h` | LVGL configuration (font sizes 20/32/48 enabled) |
| `include/KielioSecureClient.h`, `include/certificate_dates.h` | Shared TLS client with additional certificate date check |
| `include/WebSocketsNetworkClientSecure.h` | Custom network adapter for the WebSocket client |
| `include/esp_panel_board_custom_conf.h` | Pins/drivers of the 4.3B (from Waveshare) |
| `src/esp_lv_adapter_arduino.*` | LVGL binding (from Waveshare) |
| `src/esp_rgb_panel_override.*`, `lib/esp_lcd_rgb_override/` | SDK-exact RGB driver with on-demand recovery and DMA reset counter |
| `lib/` | ESP32_Display_Panel, ESP32_IO_Expander, esp-lib-utils (from Waveshare) |
| `preview/` | PC preview: renders `docs/preview_*.png` in German and English |
| `tools/lvgl_fix.py` | disables LVGL's ARM assembly file and prioritises the TLS adapter header |
| `tools/signalk_demo.cjs` | starts the existing local Signal K server with simulated display data |
| `tools/setup_tls_demo.py`, `tools/check_tls_demo.cjs` | Set up the private TLS demo and run HTTPS/WSS negative tests |

## Regenerate the previews (Linux/macOS/WSL)

```bash
./preview/build.sh
```

Needs a C/C++ compiler, `ar` and Python 3; `git` only if the libraries are not yet
available via PlatformIO. No additional Python packages are needed.
The preview also tests the Signal K parser, units, stale values, tank types and invalid
levels, and the swipe/tap/long-press controls across all five pages with simulated
LVGL touch events. The overview is additionally rendered with missing and stale data;
an image test checks that negative wind angles appear on the left and positive ones
on the right. A second run renders and checks the English UI.

## Power supply

According to Waveshare: USB-C 5 V **or** DC 7–36 V → can run directly from the 12 V
system, with its own small fuse.

## Security

Kielio reads data from Signal K and sends no control commands to engines or battery
systems. By default the connection uses **HTTPS/WSS with server certificate validation
and a device token in the Authorization header**. A missing CA or an unset clock
blocks TLS; without a token only device enrollment is possible, no data access.
There is no automatic fallback to HTTP and no mode without certificate validation.
A token is never sent in the explicit HTTP legacy mode.

- Run the display and server only on a trusted boat Wi-Fi, separate them from the
  guest Wi-Fi and do not forward Signal K ports to the internet.
- Keep the separately operated Signal K server up to date. The critical
  [vulnerability GHSA-4xm8-rg9h-jhq2](https://github.com/SignalK/signalk-server/security/advisories/GHSA-4xm8-rg9h-jhq2)
  was fixed in server version 2.34.0; use a current, patched version.
- `src/secrets.h`, `src/signalk_security.h`, `platformio.local.ini` and `.pio/`
  are excluded from Git. Personally compiled firmware can still contain Wi-Fi credentials
  and tokens and must not be published as a public download with these credentials.
- `Signal K OK` confirms the connection, not that the values are current.
  Stale detection currently uses the time of reception, not the server's
  timestamp. Tide values are not yet marked as stale.
- For now, use Kielio as an additional display. The depth shown is depth below the
  transducer (`environment.depth.belowTransducer`), not below the keel. Check sensor
  mapping, units and signs on the real boat; engine alarms and battery protection
  remain the job of the respective systems.

How to report security issues confidentially: [SECURITY.md](SECURITY.md).

## Troubleshooting

| Status at the top right (German UI) | Cause |
|---|---|
| `no Wi-Fi` (`kein WLAN`) | wrong SSID/password or out of range; correct it via gear icon and setup |
| `Signal K ?` | wrong host/port, server or data stream not reachable |
| `Check config` (`Konfig pruefen`) | CA/token/host missing or invalid; a token in HTTP mode is blocked as well |
| `No time` (`Uhrzeit fehlt`) | NTP not reachable yet; TLS waits until the clock is set |
| `Access denied` (`Zugriff abgelehnt`) | token invalid, expired, revoked or without matching read permission; request a new one via the gear icon |
| `Approve on server` (`Freigabe am Server`) | approve the device request on the Signal K server with read-only permission and NEVER |
| `Check approval` (`Freigabe pruefen`) | request denied or lost; request again explicitly via setup |
| `TLS/Server ?` | TLS handshake failed: check certificate, host name, clock, reachability or port |
| `Signal K TLS` | encrypted connection after a successful HTTPS request and WSS setup |
| `Syncing` (`Datenabgleich`) | short REST update before the data stream is reconnected |
| Tide field empty | the plugin delivers nothing → check in the Signal K Data Browser |
| Image shifts under Wi-Fi load | known ESP32-S3 RGB issue, see the ESP32_Display_Panel FAQ ("screen drift") |
| No text in the serial monitor | check `-DARDUINO_USB_CDC_ON_BOOT=1` in `platformio.ini` |
| Restart with `Cache disabled but cached memory region accessed` | Wi-Fi must start before the RGB LCD; `WiFi.persistent(false)` prevents Wi-Fi configuration writes while the LCD is running |

## Notes

- The plugin's tide values are model predictions, not official tide tables.
- Tested on the Waveshare ESP32-S3-Touch-LCD-4.3B(-BOX): startup, touch, swipe pages,
  day/night, backlight, language switching and local Signal K demo data. The test on
  a real boat server and a longer endurance run are still pending.
- A cold start after a complete power cut once showed an initially blank, lit colour
  screen; a USB reset restored the display. Standalone cold start on a USB power supply
  without a computer is not yet confirmed.
- RGB: DIRECT rendering, two framebuffers, 12 MHz pixel clock and 20-line bounce buffers.
  An SDK-exact local driver override prevents precautionary DMA restarts on every
  VSYNC and keeps recovery when it is actually needed.
  A stable image has been confirmed after the fix; no long-term approval yet.
  Details: [RGB driver](lib/esp_lcd_rgb_override/README.md).

## Next planned steps

Completed foundations and next steps:

1. [ ] **Make data quality visible:** check Signal K context, timestamps, null values
   and value ranges; mark stale or invalid data clearly.
   Add a suitable validity check for tide predictions.
2. [x] **Add an encrypted connection:** TLS for WebSocket and REST with
   CA/host name validation, clock gate and a guide for a local CA and on-board NTP.
3. [x] **Add device authentication:** device token for both connections,
   local TLS demo with read-only permission and negative tests.
   Setup via phone/setup Wi-Fi, automatic device request and persistent
   configuration are implemented. A revocable `NEVER` approval avoids monthly
   token changes. Time-limited/revoked tokens are requested again via setup
   and approved again on the server.
4. [ ] **Simplify certificate handling:** work out renewal of the server certificate
   and timely warnings before it expires.
5. [ ] **Harden on-board operation:** test standalone cold start without a computer,
   a longer endurance run, Wi-Fi loss and reconnection, as well as TLS memory use and
   certificate errors on the display. Then check real battery, engine and navigation
   data on the boat server and watch the occasional line flicker during long runs.
6. [ ] **Add NMEA 2000 as an alternative data source:** choose in setup between
   Signal K over Wi-Fi and direct N2K reception via the existing CAN interface
   of the Waveshare 4.3B. Start with a listen-only mode that works without Wi-Fi
   and Signal K server and feeds the same UI.
   Map navigation, battery, engine and tank data including instance mapping,
   units, invalid and stale values; adapt the connection status.
   Document wiring, termination and power, and test reception and recovery on a
   real N2K network. Additional server values such as the current tide prediction
   are not automatically available in pure N2K mode.
   Explore common ground with [NauticPinnace](https://github.com/Ranman86/NauticPinnace).

## Development and contributions

Build and test guide: [CONTRIBUTING.md](CONTRIBUTING.md).
The GitHub check builds all three firmware variants and runs the connection policy,
configuration/approval and preview/parser/touch tests.
Please report problems with board version, firmware version, server version and
reproducible steps. Do not attach credentials or unfiltered backups.

## Licenses

Own code and documentation: **Apache-2.0**, see [LICENSE](LICENSE).
Included third-party components keep their respective licenses and copyright notices;
see [NOTICE](NOTICE), [LICENSES](LICENSES) and the license files under `lib/`.
