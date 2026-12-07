# BordDisplay

Signal-K-Anzeige für den Navigationsplatz: Tide, Tiefe, Fahrt/Kurs, Wind, Luftdruck
und Wassertemperatur auf einem **Waveshare ESP32-S3-Touch-LCD-4.3B(-BOX)** (800×480, Touch).

![Tagmodus](docs/preview_tag.png)

| Nachtmodus (Rotlicht) | Veraltete Werte ausgegraut | Start ohne Daten |
|---|---|---|
| ![Nacht](docs/preview_nacht.png) | ![veraltet](docs/preview_veraltet.png) | ![Start](docs/preview_start.png) |

Die Bilder sind echte Renderings des UI-Codes (`src/ui.cpp`) mit Beispieldaten,
erzeugt auf dem PC mit `preview/build.sh`. Auf dem Gerät können Farben und Schärfe leicht abweichen.

## Prinzip

```
Sensoren (NMEA 0183/2000) ─┐
Internet → signalk-tides ──┼─► Signal K Server (Raspberry Pi, Port 3000)
                           │            │  WLAN, WebSocket + REST
                           │            ▼
                           └──  ESP32-S3 Display (eigenständig, nur Strom nötig)
```

## 1. Raspberry Pi / Signal K vorbereiten

1. Signal K Admin (`http://<pi>:3000`) → **Appstore** → **signalk-tides** installieren.
   Quelle für Europa: **WorldTides** oder **StormGlass** (API-Schlüssel nötig; NOAA nur USA).
   Im **Data Browser** prüfen, dass `environment.tide.*` ankommt.
2. Ist **Security** aktiv: *Security → Settings* → **„Allow Readonly Access“** einschalten.
3. Dem Pi eine **feste IP** geben (OpenPlotter-Hotspot meist `10.10.10.1`).

## 2. Projekt in VS Code öffnen

1. VS Code + Erweiterung **PlatformIO IDE** installieren (wird beim Öffnen vorgeschlagen).
2. Diesen Ordner öffnen (*Datei → Ordner öffnen*).
3. `src/secrets.example.h` nach `src/secrets.h` kopieren, WLAN-Name und Passwort eintragen.
4. In `src/config.h` die IP des Signal K Servers anpassen.
5. Display per USB-C anschließen → PlatformIO-Leiste unten: **Upload** (→), dann **Serial Monitor**.

Beim ersten Build lädt PlatformIO das ESP32-Paket (arduino-esp32 3.1.3) und die
Bibliotheken LVGL 9.5, ArduinoJson und WebSockets automatisch herunter (mehrere hundert MB).

## Bedienung

- **Kurz tippen:** Tag ↔ Nacht (Rotlicht)
- **Lange drücken:** Beleuchtung aus; kurz tippen schaltet wieder ein
  (die Beleuchtung ist bei diesem Board nur ein/aus schaltbar, nicht dimmbar)
- Werte, die länger als 15 s nicht kamen, werden ausgegraut (Tidenwerte ausgenommen).

## Aufbau

| Pfad | Inhalt |
|---|---|
| `src/main.cpp` | Board-Start, WLAN, Signal K WebSocket + REST |
| `src/signalk.cpp` | Signal K Pfade → Daten, ISO-Zeiten, Einheiten |
| `src/ui.cpp` | Oberfläche (LVGL 9) |
| `src/config.h` | IP, Port, Zeitzone, Zeiten |
| `src/secrets.h` | WLAN-Zugang (nicht im Repository) |
| `include/lv_conf.h` | LVGL-Konfiguration (Schriftgrößen 20/32/48 aktiv) |
| `include/esp_panel_board_custom_conf.h` | Pins/Treiber des 4.3B (von Waveshare) |
| `src/esp_lv_adapter_arduino.*` | LVGL-Anbindung (von Waveshare) |
| `lib/` | ESP32_Display_Panel, ESP32_IO_Expander, esp-lib-utils (von Waveshare) |
| `preview/` | PC-Vorschau: rendert `docs/preview_*.png` |
| `tools/lvgl_fix.py` | deaktiviert LVGLs ARM-Assemblerdatei für den ESP32-Build |

## Vorschau neu erzeugen (Linux/macOS/WSL)

```bash
./preview/build.sh
```

Benötigt `g++`, `git` und Python mit Pillow (`pip install pillow`).

## Stromversorgung

Laut Waveshare: USB-C 5 V **oder** DC 7–36 V → direkt am 12-V-Bordnetz möglich,
mit eigener kleiner Sicherung.

## Fehlersuche

| Anzeige oben rechts | Ursache |
|---|---|
| `kein WLAN` | SSID/Passwort in `src/secrets.h` falsch, außer Reichweite |
| `Signal K ?` | falsche IP/Port, Signal K läuft nicht, oder Security ohne Readonly |
| Tidenfeld leer | Plugin liefert nichts → im Signal K Data Browser prüfen |
| Bild verschiebt sich bei WLAN-Last | bekanntes ESP32-S3-RGB-Thema, siehe FAQ von ESP32_Display_Panel („screen drift“) |
| Kein Text im Serial Monitor | `-DARDUINO_USB_CDC_ON_BOOT=1` in `platformio.ini` prüfen |

## Hinweise

- Tidenwerte des Plugins sind Modellvorhersagen, keine amtlichen BSH-Daten.
- Der Code ist kompiliert, aber noch nicht auf echter Hardware getestet.

## Lizenzen

Eigener Code: Lizenz noch nicht festgelegt. Die Dateien von Waveshare/Espressif
(`lib/*`, `src/esp_lv_adapter_arduino.*`, `include/esp_panel_board_custom_conf.h`)
stehen unter Apache-2.0, siehe deren Lizenzdateien. `include/lv_conf.h` stammt aus LVGL (MIT).
