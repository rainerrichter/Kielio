# CLAUDE.md – Kontext für Claude Code

## Ziel
Signal-K-Anzeige (Tide, Tiefe, SOG/COG, Wind, Luftdruck, Wassertemperatur) für den
Navigationsplatz eines Boots. Signal K läuft auf einem Raspberry Pi; das Display holt
die Daten per WLAN. Benutzer kommuniziert auf Deutsch.

## Hardware
Waveshare **ESP32-S3-Touch-LCD-4.3B-BOX** (SKU 28141): ESP32-S3, 16 MB Flash, 8 MB OPI-PSRAM,
800×480 RGB-LCD (ST7262), Touch GT911 (I2C SDA 8 / SCL 9), IO-Expander CH422G (0x20) schaltet
Hintergrundbeleuchtung (nur ein/aus, kein Dimmen). Versorgung USB-C 5 V oder DC 7–36 V.
Hat zusätzlich CAN und RS485 (ungenutzt).
Quelle der Board-Dateien: github.com/waveshareteam/ESP32-S3-Touch-LCD-4.3B, Beispiel
`examples/Arduino/examples/10_lvgl_v9_demo`.

## Stand
- Kompiliert erfolgreich (PlatformIO, pioarduino 53.03.13 = arduino-esp32 3.1.3, LVGL 9.5.0,
  ArduinoJson 7.4.2, WebSockets 2.7.3).
- **Noch nie auf echter Hardware gelaufen** und nie gegen einen echten Signal K Server getestet.
- UI per PC-Rendering geprüft (`preview/build.sh` → `docs/preview_*.png`), inkl. Parser mit Beispiel-Delta.

## Architektur
- `src/main.cpp` – Board-Init (wie Waveshare-Beispiel), WLAN, WebSocket
  `/signalk/v1/stream?subscribe=none` + Subscribe-Nachricht, REST-Abfrage
  `/signalk/v1/api/vessels/self/environment/tide` beim Verbinden und alle 300 s.
- `src/signalk.cpp` – Pfad → `BoatData`, ISO-8601-Parser, GPS-Zeit (`navigation.datetime`) stellt Systemuhr.
- `src/ui.cpp` – LVGL-9-Oberfläche, 500-ms-Refresh-Timer, Tag/Nacht (kurz tippen),
  Beleuchtung aus (lange drücken), veraltete Werte (>15 s) ausgegraut.
- Threading: LVGL läuft in eigenem Task (Adapter von Waveshare). Zugriff auf `data` und
  LVGL-Objekte nur unter `esp_lv_adapter_lock()`; der UI-Timer läuft bereits unter dem Lock.
- `src/secrets.h` (WLAN) ist in .gitignore; Vorlage `src/secrets.example.h`.

## Bewusste Entscheidungen / Fallstricke
- `-Iinclude` in build_flags ist nötig, sonst finden LVGL und ESP32_Display_Panel
  `lv_conf.h` bzw. die Board-Konfiguration nicht.
- `lib_ldf_mode = deep` (nicht `deep+`): mit `deep+` wird `WiFi.h` in WebSockets nicht gefunden.
- `tools/lvgl_fix.py` benennt `lv_blend_helium.S` um (Waveshare-Empfehlung für ESP32).
- Die Standardkopie von `esp_panel_board_custom_conf.h` wurde aus `lib/ESP32_Display_Panel/`
  entfernt, damit eindeutig `include/` verwendet wird.
- `-DARDUINO_USB_CDC_ON_BOOT=1`: Annahme aus Waveshares IDF-Beispielen
  (`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`) – auf Hardware noch nicht bestätigt.
- Schriften: Montserrat 14/20/32/48 enthalten nur ASCII + ° → **keine Umlaute** in UI-Texten.
- Tide-Plugin `signalk-tides`: welche Pfade es liefert, variiert je nach Version
  (sicher: heightHigh, timeHigh, heightLow; evtl. timeLow, heightNow, stationName).

## Offene Punkte
1. Erster Test auf Hardware: Display/Touch/Beleuchtung, Serial-Ausgabe über USB-C.
2. Test mit echtem Signal K (Security: „Allow Readonly Access“ nötig, sonst HTTP 401).
3. Mögliches Bildverschieben bei WLAN-Last (bekanntes ESP32-S3-RGB-Thema, Bounce Buffer ist gesetzt).
4. Ideen: Tidenkurve über die Tides-Resource des Plugins, NMEA 2000 direkt über CAN,
   Layout über eine Konfigurationstabelle statt LVGL-Code anpassbar machen.
