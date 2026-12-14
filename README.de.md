# Kielio - Borddaten Display

[English](README.md) · **Deutsch**

**Signal-K-Anzeige für ESP32-Touchdisplays.**

[GitHub](https://github.com/rainerrichter/Kielio) · [Build-Prüfung](https://github.com/rainerrichter/Kielio/actions/workflows/ci.yml) · [Apache-2.0](LICENSE)

Signal-K-Anzeige mit fünf Seiten: Navigation, Batterien, Motoren, Tanks und Übersicht auf einem
**Waveshare ESP32-S3-Touch-LCD-4.3B(-BOX)** (800×480, Touch).
Kielio ist **zweisprachig**: Display, Setup-Bildschirm und Setup-Webseite gibt es
auf Deutsch und Englisch; die Sprache lässt sich jederzeit am Gerät umschalten.

![Übersichtsseite mit Demodaten](docs/preview_overview.png)

| Nachtmodus (Rotlicht) | Veraltete Werte ausgegraut | Start ohne Daten |
|---|---|---|
| ![Nacht](docs/preview_nacht.png) | ![veraltet](docs/preview_veraltet.png) | ![Start](docs/preview_start.png) |

| Batterien | Motoren |
|---|---|
| ![Batterien](docs/preview_batterien.png) | ![Motoren](docs/preview_motoren.png) |

| Tanks | Tanks im Nachtmodus |
|---|---|
| ![Tanks](docs/preview_tanks.png) | ![Tanks Nacht](docs/preview_tanks_nacht.png) |

| Navigation im Tagmodus | Übersicht im Nachtmodus |
|---|---|
| ![Navigation Tag](docs/preview_tag.png) | ![Übersicht Nacht](docs/preview_overview_nacht.png) |

Die Oberfläche gibt es auf **Deutsch und Englisch**:

| Englisch: Übersicht | Englisch: Navigation |
|---|---|
| ![Overview English](docs/preview_overview_en.png) | ![Navigation English](docs/preview_tag_en.png) |

Die Bilder sind echte Renderings des UI-Codes (`src/ui.cpp`) mit Beispieldaten,
erzeugt auf dem PC mit `preview/build.sh`. Auf dem Gerät können Farben und Schärfe leicht abweichen.

## Prinzip

```
Sensoren (NMEA 0183/2000) ─┐
Tidenmodell → signalk-tides ┼─► Signal K Server (Raspberry Pi, TLS-Port 3443)
                           │            │  WLAN, WSS + HTTPS
                           │            ▼
                           └──  ESP32-S3 Display (eigenständig, nur Strom nötig)
```

## 1. Raspberry Pi / Signal K vorbereiten

1. Signal K Admin (`http://<pi>:3000`) → **Appstore** → **signalk-tides** installieren.
   Die aktuelle [Version ab 2.0](https://github.com/openwatersio/signalk-tides) berechnet
   Vorhersagen lokal mit Slackwater und benötigt keinen API-Schlüssel. Ältere Versionen
   verwenden andere Datenquellen; am Bootsserver die installierte Version prüfen.
   Im **Data Browser** prüfen, dass `environment.tide.*` ankommt.
2. Einen aktuellen, gepatchten Signal-K-Server mit **HTTPS/WSS und Geräteauthentifizierung**
   verwenden. Kielio nutzt standardmäßig TLS mit Zertifikatsprüfung und einem
   Lesetoken. Anonymer Lesezugriff ist dafür nicht nötig.
   Einrichtung: [Sichere Verbindung](docs/secure_connection.md).
3. Dem Pi eine **feste IP** geben (OpenPlotter-Hotspot meist `10.10.10.1`).

## 2. Projekt in VS Code öffnen

1. VS Code + Erweiterung **PlatformIO IDE** installieren (wird beim Öffnen vorgeschlagen).
2. Diesen Ordner öffnen (*Datei → Ordner öffnen*).
3. Display per USB-C anschließen und den Standard-Build aufspielen:

   ```sh
   pio run -e ws43b -t upload
   ```

4. Beim ersten Start zeigt Kielio ein eigenes Setup-WLAN mit QR-Code und Passwort.
   Mit dem Smartphone verbinden und **http://192.168.4.1** öffnen.
5. Bord-WLAN, Signal-K-Host, HTTPS-Port und öffentliches CA-Zertifikat eintragen.
   Für Betrieb ohne Internet einen erreichbaren lokalen NTP-Server einstellen.
   Nach dem Speichern startet das Display neu und stellt selbst die Geräteanfrage.
6. Das Smartphone wieder mit dem **Bord-WLAN** verbinden, den Signal-K-Adminbereich
   öffnen und als Administrator anmelden. Unter **Security → Settings** muss
   **Allow New Device Registration** eingeschaltet sein.
7. Unter **Security → Access Requests** die Anfrage **Kielio - Borddisplay**
   anklicken. Die **Client ID** kann mit der Geräte-ID auf der Kielio-Einrichtungsseite
   verglichen werden.
8. **Permissions: Read Only** und **Authentication Timeout: NEVER** einstellen,
   dann **Approve** anklicken. Damit erhält das Display dauerhaft ausschließlich
   Leserechte; der Token hat kein Ablaufdatum.
9. Kielio übernimmt und speichert den Token automatisch und startet nochmals neu.
   Danach zeigt die Kopfzeile **Signal K TLS** und die Messwerte erscheinen.
   Ein manuelles Kopieren des Tokens ist nicht nötig; Administrator-Zugangsdaten
   werden nur im Signal-K-Adminbereich eingegeben.

Nach der Freigabe steht das Display unter **Security → Devices**. Dort lässt sich
sein Zugang jederzeit widerrufen. Falls keine Anfrage erscheint, zuerst
**Allow New Device Registration**, die WLAN-Verbindung und den Status auf dem
Display prüfen. Die englischen Feldnamen beziehen sich auf den Signal-K-Adminbereich.

WLAN, Server, CA, Geräte-ID und Token bleiben bei normalen Firmwareupdates und
Neustarts erhalten. Die Standard-Firmware enthält keine persönlichen Zugangsdaten.
Spätere Änderungen sind über das Zahnrad unten rechts erreichbar.
Die Einrichtung startet das Display in einen getrennten Setup-Modus neu;
im normalen Bordbetrieb läuft kein Konfigurations-Webserver.
[Ausführliche Anleitung und Grenzen](docs/secure_connection.md).

![Einrichtung auf dem Display mit Beispielzugangsdaten](docs/preview_setup.png)

Beim ersten Build lädt PlatformIO das ESP32-Paket (arduino-esp32 3.1.3) und die
Bibliotheken LVGL 9.5, ArduinoJson und WebSockets automatisch herunter (mehrere hundert MB).

## Bedienung

- **Nach links wischen:** Navigation → Batterien → Motoren → Tanks → Übersicht → Navigation.
- **Nach rechts wischen:** zurück, ebenfalls im Umlauf. Seitenwechsel ohne Animation.
- **Kurz tippen:** Tag ↔ Nacht (Rotlicht)
- **Lange drücken:** Beleuchtung aus; kurz tippen schaltet wieder ein
  (die Beleuchtung ist bei diesem Board nur ein/aus schaltbar, nicht dimmbar)
- **Zahnrad unten rechts:** Einrichtung nach Bestätigung öffnen (Neustart). Im selben
  Dialog wechselt die Schaltfläche **English/Deutsch** die Sprache; das Display speichert
  sie und startet neu. Auch der Setup-Bildschirm und die Setup-Webseite bieten die
  Sprachwahl; die Webseite überträgt sie beim Speichern. Vorhandene Geräte bleiben auf Deutsch.
- Werte, die länger als 15 s nicht kamen, werden ausgegraut (Tidenwerte ausgenommen).

Die Batterieseite erkennt die ersten drei Batterieinstanzen aus Signal K automatisch.
Sie zeigt Name (sonst Instanz-ID), Ladezustand, Spannung, Strom, Temperatur und
Restlaufzeit. Das Vorzeichen des Stroms folgt Signal K: positiv = Entladen,
negativ = Laden. Fehlende Werte erscheinen als `--`.

Die Motorseite erkennt bis zu zwei Antriebsinstanzen. Angezeigt werden Name,
Motorzustand, Drehzahl, Kühlmittel- und Motortemperatur, Öldruck, Ladespannung und
Betriebsstunden. Bei nur einer Batterie oder einem Motor füllt die Karte die Breite.
Es werden gezielt die passenden Felder unter `electrical.batteries.<ID>.*` und
`propulsion.<ID>.*` abonniert. Einheiten werden von Signal K (Hz, K, Pa, s und
Ladezustand als Verhältnis) in U/min, °C, bar, Stunden und Prozent umgerechnet.

Die Tankseite zeigt Kraftstoff, Frischwasser und Schmutzwasser jeweils mit
Prozentwert und Füllbalken. Inhalt und Kapazität erscheinen in Litern, wenn der
Server diese Werte liefert. Fehlende oder ungültige Füllstände erscheinen als
`--`; nach 15 Sekunden ohne Aktualisierung werden die Werte ausgegraut und der
Füllstand als veraltet beschriftet. Auch ein leerer Tank (`0 %`) ist ein gültiger Wert.

Verwendet werden die [standardisierten Signal-K-Tankpfade](https://github.com/SignalK/specification/blob/master/schemas/groups/tanks.json)
`tanks.fuel.<ID>`, `tanks.freshWater.<ID>`, `tanks.blackWater.<ID>` und
`tanks.wasteWater.<ID>` mit den Feldern `name`, `currentLevel`, `currentVolume`
und `capacity`. Je Typ wird die erste erkannte Instanz angezeigt. `currentLevel`
ist ein Verhältnis von 0 bis 1; Volumen und Kapazität werden von m³ in Liter
umgerechnet. Die Schmutzwasser-Karte zeigt bevorzugt **Schwarzwasser**, sonst
**Grauwasser**, und nennt den verwendeten Typ ausdrücklich. Beide Typen werden
getrennt gespeichert und nicht zusammengerechnet. Sind beide vorhanden, wird
der Grauwassertank auf dieser Seite nicht zusätzlich angezeigt.

Die **Übersicht** bündelt die wichtigsten Daten für unterwegs in einer eigenen
Instrumentenansicht für 800 × 480 Pixel:

- Windskala relativ zum Bug: Backbord links, Steuerbord rechts. Der gefüllte
  Zeiger zeigt den scheinbaren Wind (AWA), der Konturzeiger den wahren Windwinkel
  über Wasser (TWA). In der Mitte steht die scheinbare Windgeschwindigkeit (AWS).
  Die Skala ist keine Kompassrose; Kurs über Grund (COG) steht separat bei SOG.
- Große Werte für Fahrt über Grund (SOG), Fahrt durchs Wasser (STW), Tiefe unter
  dem Geber und wahre Windgeschwindigkeit über Wasser (TWS).
- Drehzahl, Kühlmitteltemperatur, Öldruck und Ladespannung des ersten erkannten
  Motors. Name beziehungsweise Instanz-ID steht unten links; die Werte stammen
  durchgehend von diesem Motor, ohne Ersatzwerte von einer anderen Batterie oder
  einem anderen Motor. Beide Motoren bleiben auf der Motorseite sichtbar.

STW und wahrer Wind werden direkt aus `navigation.speedThroughWater`,
`environment.wind.speedTrue` und `environment.wind.angleTrueWater` übernommen
(siehe [Navigation](https://github.com/SignalK/specification/blob/master/schemas/groups/navigation.json)
und [Wind](https://github.com/SignalK/specification/blob/master/schemas/groups/environment.json)).
Sie werden auf dem Display nicht aus GPS- oder anderen Daten berechnet.
Fehlende oder ungültige Werte bleiben `--`, fehlende Windwinkel blenden den
jeweiligen Zeiger aus. Veraltete Werte und Zeiger werden ausgegraut; bei veralteten
scheinbaren Winddaten erscheint zusätzlich `WIND VERALTET`. Tag/Nacht und die
bisherige Tipp-/Langdruckbedienung funktionieren auch auf dieser Seite.

## Lokaler Demo-Test

Ein separat installierter [Signal-K-Server](https://github.com/SignalK/signalk-server) kann
simulierte Daten für alle Anzeigefelder liefern. Der Server selbst ist nicht im
Projekt enthalten; mitgeliefert wird nur das Demo-Skript. Eine aktuelle, gepatchte
Serverversion verwenden (siehe [Sicherheit](#sicherheit)). Den Installationsordner übergeben:

**Für TLS und Authentifizierung:** Die [TLS-Demo-Anleitung](docs/secure_connection.md#lokale-tls-demo)
erzeugt eine lokale CA und einen Geräte-Lesetoken und verwendet `ws43b-demo-tls`.
Die folgenden Schritte beschreiben die ausdrücklich unverschlüsselte Legacy-Demo
mit `SK_USE_TLS=0`. Sie darf keinen Token verwenden; `src/signalk_security.h` muss
dafür fehlen oder einen leeren `SK_AUTH_TOKEN` enthalten.

```bash
node tools/signalk_demo.cjs /pfad/zum/signalk-server
```

Alternativ den Pfad über `KIELIO_SIGNALK_SERVER` setzen. Ohne Angabe wird unter
`.pio/signalk-server/node_modules/signalk-server` gesucht.
Der Server verwendet eine eigene Konfiguration unter `.pio/signalk-demo`, erlaubt
lesenden Zugriff und liefert jede Sekunde neue Werte. Die Station heißt ausdrücklich
`DEMO Cuxhaven`; sämtliche Mess- und Tidenwerte sind simuliert. Beenden mit `Ctrl+C`.

Rechner und Display müssen im selben WLAN sein. `platformio.local.example.ini` nach
`platformio.local.ini` kopieren und dort die IP-Adresse des Demo-Rechners eintragen.
Die lokale Datei ist von Git ausgeschlossen; die Beispieladresse lautet
`192.168.1.100:3000`. Demo-Firmware aufspielen:

```bash
pio run -e ws43b-demo -t upload
```

Danach sollte oben rechts `Signal K OK` stehen. Erwartete Werte sind beispielsweise
rund 6,4 m Tiefe, 5,5 kn Fahrt, 245° Kurs, 14 kn scheinbarer Wind, 1013 hPa und
8,6 °C Wasser. Tiefe, Fahrt, Kurs und Wind ändern sich langsam.
Zusätzlich simuliert die Demo die Batterien Verbraucher, Starter und Bugstrahl
sowie zwei laufende Motoren (BB/StB) mit etwa 2200 U/min.
Die Tankseite erhält einen Dieseltank (150 l, etwa 71 %), einen Frischwassertank
(240 l, etwa 38 %) und einen Schwarzwassertank (60 l, etwa 64 %). Die Füllstände
ändern sich langsam; alle Werte sind simuliert.
Für die Übersicht liefert die Demo zusätzlich Fahrt durchs Wasser sowie passenden
wahren Wind über Wasser. Nur im Demo-Skript wird dafür ein synthetisches
Winddreieck ohne Abdrift berechnet; der Display-Client empfängt reguläre Signal-K-Werte.
Der normale Build `pio run -e ws43b -t upload` verwendet die gespeicherte
Konfiguration; ohne Einrichtung startet er das Setup-WLAN. Compile-Zugangsdaten
werden nur mit `KIELIO_COMPILED_CONFIG=1` beim ersten Start importiert (Demo-/
Entwickleroption). Bereits gespeicherte Einstellungen haben Vorrang. Ein Wechsel
zum Legacy-Demo-Build überschreibt keine vorhandene TLS-Konfiguration.

## Aufbau

| Pfad | Inhalt |
|---|---|
| `src/main.cpp` | Board-Start, WLAN, Signal K WebSocket + REST |
| `src/signalk.cpp` | Signal K Pfade → Daten, ISO-Zeiten, Einheiten |
| `src/ui.cpp` | Oberfläche (LVGL 9) |
| `src/config.h` | IP, Port, Zeitzone, Zeiten |
| `src/device_settings.*` | Validierung und persistente Gerätekonfiguration im NVS |
| `src/setup_portal.*`, `include/setup_page.h` | Getrenntes Setup-WLAN und Smartphone-Formular |
| `src/device_enrollment.*` | HTTPS-Geräteanfrage und Freigabeabfrage |
| `src/secrets.h` | Optionale Compile-Zugangsdaten (nicht im Repository) |
| `src/signalk_security.h` | CA-Zertifikat und Geräte-Token (nicht im Repository) |
| `src/connection_policy.h` | Sperren für fehlende TLS-Konfiguration, Uhrzeit und Token über HTTP |
| `include/lv_conf.h` | LVGL-Konfiguration (Schriftgrößen 20/32/48 aktiv) |
| `include/KielioSecureClient.h`, `include/certificate_dates.h` | Gemeinsamer TLS-Client mit ergänzender Zertifikats-Datumsprüfung |
| `include/WebSocketsNetworkClientSecure.h` | Custom-Netzwerkadapter für den WebSocket-Client |
| `include/esp_panel_board_custom_conf.h` | Pins/Treiber des 4.3B (von Waveshare) |
| `src/esp_lv_adapter_arduino.*` | LVGL-Anbindung (von Waveshare) |
| `src/esp_rgb_panel_override.*`, `lib/esp_lcd_rgb_override/` | SDK-genauer RGB-Treiber mit Wiederherstellung nur bei Bedarf und DMA-Resetzähler |
| `lib/` | ESP32_Display_Panel, ESP32_IO_Expander, esp-lib-utils (von Waveshare) |
| `preview/` | PC-Vorschau: rendert `docs/preview_*.png` |
| `tools/lvgl_fix.py` | deaktiviert LVGLs ARM-Assemblerdatei und priorisiert den TLS-Adapter-Header |
| `tools/signalk_demo.cjs` | startet den vorhandenen lokalen Signal-K-Server mit simulierten Anzeigedaten |
| `tools/setup_tls_demo.py`, `tools/check_tls_demo.cjs` | Private TLS-Demo einrichten und HTTPS/WSS-Negativtests ausführen |

## Vorschau neu erzeugen (Linux/macOS/WSL)

```bash
./preview/build.sh
```

Benötigt einen C/C++-Compiler, `ar` und Python 3; `git` nur, wenn die Bibliotheken
noch nicht über PlatformIO vorhanden sind. Keine zusätzlichen Python-Pakete nötig.
Die Vorschau prüft auch den Signal-K-Parser, Einheiten, veraltete Werte, Tanktypen
und ungültige Füllstände sowie die Wisch-/Tipp-/Langdruckbedienung über alle fünf
Seiten mit simulierten LVGL-Touchereignissen. Die Übersicht wird zusätzlich mit
fehlenden und veralteten Daten gerendert; ein Bildtest prüft, dass negative
Windwinkel links und positive rechts erscheinen.

## Stromversorgung

Laut Waveshare: USB-C 5 V **oder** DC 7–36 V → direkt am 12-V-Bordnetz möglich,
mit eigener kleiner Sicherung.

## Sicherheit

Kielio liest Daten aus Signal K und sendet keine Steuerbefehle an Motoren oder
Batteriesysteme. Standardmäßig verwendet die Verbindung **HTTPS/WSS mit
Serverzertifikatsprüfung und Geräte-Token im Authorization-Header**. Fehlende
CA oder eine nicht gesetzte Uhrzeit sperren TLS; ohne Token ist ausschließlich
die Geräteanmeldung möglich, kein Messdatenabruf.
Es gibt keinen automatischen Rückfall auf HTTP und keinen Modus ohne
Zertifikatsprüfung. Ein Token wird im expliziten HTTP-Legacymodus nicht gesendet.

- Display und Server nur in einem vertrauenswürdigen Bord-WLAN betreiben, vom
  Gäste-WLAN trennen und keine Internet-Portfreigabe für Signal K einrichten.
- Den separat betriebenen Signal-K-Server aktuell halten. Die kritische
  [Sicherheitslücke GHSA-4xm8-rg9h-jhq2](https://github.com/SignalK/signalk-server/security/advisories/GHSA-4xm8-rg9h-jhq2)
  wurde in Serverversion 2.34.0 behoben; eine aktuelle, gepatchte Version verwenden.
- `src/secrets.h`, `src/signalk_security.h`, `platformio.local.ini` und `.pio/`
  sind von Git ausgeschlossen. Persönlich kompilierte Firmware kann dennoch WLAN-Zugangsdaten und Tokens enthalten und
  darf mit diesen Zugangsdaten nicht als öffentlicher Download veröffentlicht werden.
- `Signal K OK` bestätigt die Verbindung, nicht die Aktualität der Messwerte.
  Die bisherige Alterserkennung verwendet die Empfangszeit, nicht den Zeitstempel
  des Servers. Tidenwerte werden bislang nicht als veraltet markiert.
- Kielio vorerst als zusätzliche Anzeige verwenden. Die angezeigte Tiefe ist
  die Tiefe unter dem Geber (`environment.depth.belowTransducer`), nicht unter
  dem Kiel. Sensorzuordnung, Einheiten und Vorzeichen am echten Boot prüfen;
  Motorwarnungen und Batterieschutz bleiben Aufgabe der jeweiligen Systeme.

Hinweise zum vertraulichen Melden von Sicherheitsproblemen: [SECURITY.md](SECURITY.md).

## Fehlersuche

| Anzeige oben rechts (englische Anzeige) | Ursache |
|---|---|
| `kein WLAN` (`no Wi-Fi`) | SSID/Passwort falsch, außer Reichweite; über Zahnrad und Setup korrigieren |
| `Signal K ?` | falscher Host/Port, Server oder Datenstrom nicht erreichbar |
| `Konfig pruefen` (`Check config`) | CA/Token/Host fehlen oder sind ungültig; auch ein Token im HTTP-Modus wird gesperrt |
| `Uhrzeit fehlt` (`No time`) | NTP noch nicht erreichbar; TLS wartet auf eine gesetzte Uhrzeit |
| `Zugriff abgelehnt` (`Access denied`) | Token ungültig, abgelaufen, widerrufen oder ohne passende Leserechte; über Zahnrad neu anfordern |
| `Freigabe am Server` (`Approve on server`) | Geräteanfrage am Signal-K-Server mit Leserechten und NEVER genehmigen |
| `Freigabe pruefen` (`Check approval`) | Anfrage abgelehnt oder verloren; über Setup ausdrücklich neu anfordern |
| `TLS/Server ?` | TLS-Aufbau fehlgeschlagen: Zertifikat, Hostname, Uhrzeit, Erreichbarkeit oder Port prüfen |
| `Signal K TLS` | verschlüsselte Verbindung nach erfolgreicher HTTPS-Abfrage und WSS-Aufbau |
| `Datenabgleich` (`Syncing`) | kurze REST-Aktualisierung vor dem erneuten Aufbau des Datenstroms |
| Tidenfeld leer | Plugin liefert nichts → im Signal K Data Browser prüfen |
| Bild verschiebt sich bei WLAN-Last | bekanntes ESP32-S3-RGB-Thema, siehe FAQ von ESP32_Display_Panel („screen drift“) |
| Kein Text im Serial Monitor | `-DARDUINO_USB_CDC_ON_BOOT=1` in `platformio.ini` prüfen |
| Neustart mit `Cache disabled but cached memory region accessed` | WLAN muss vor dem RGB-LCD starten; `WiFi.persistent(false)` verhindert WLAN-Konfigurationsschreibzugriffe während des LCD-Betriebs |

## Hinweise

- Tidenwerte des Plugins sind Modellvorhersagen, keine amtlichen BSH-Daten.
- Getestet auf dem Waveshare ESP32-S3-Touch-LCD-4.3B(-BOX): Start, Touch, Wischseiten,
  Tag/Nacht, Beleuchtung und lokale Signal-K-Demodaten. Der Test am echten Bootsserver
  und ein längerer Dauerlauf stehen noch aus.
- Ein Kaltstart nach vollständiger Stromtrennung zeigte einmal ein zunächst leeres,
  beleuchtetes Farbbild; ein USB-Reset stellte die Anzeige wieder her. Der autonome
  Kaltstart an einem USB-Netzteil ohne Rechner ist noch nicht bestätigt.
- RGB: DIRECT-Rendering, zwei Bildpuffer, 12 MHz Pixeltakt und 20-Zeilen-Bounce-Puffer.
  Ein SDK-genauer lokaler Treiber-Override verhindert vorsorgliche DMA-Neustarts bei
  jedem VSYNC und behält die Wiederherstellung bei tatsächlichem Bedarf bei.
  Nach der Korrektur aktuell ruhiges Bild bestätigt; noch keine Langzeitfreigabe.
  Details: [RGB-Treiber](lib/esp_lcd_rgb_override/README.md).

## Nächste geplante Schritte

Erledigte Grundlagen und nächste Schritte:

1. [ ] **Datenqualität sichtbar machen:** Signal-K-Kontext, Zeitstempel, Nullwerte
   und Wertebereiche prüfen; veraltete oder ungültige Daten deutlich kennzeichnen.
   Für Tidenvorhersagen eine passende Gültigkeitsprüfung ergänzen.
2. [x] **Verschlüsselte Verbindung ergänzen:** TLS für WebSocket und REST mit
   CA-/Hostnamenprüfung, Uhrzeitsperre und Anleitung für lokale CA und Bord-NTP.
3. [x] **Geräteauthentifizierung ergänzen:** Geräte-Token für beide Verbindungen,
   lokale TLS-Demo mit ausschließlich Leserechten und Negativtests.
   Einrichtung per Smartphone/Setup-WLAN, automatische Geräteanfrage und
   persistente Konfiguration sind umgesetzt. Eine widerrufbare `NEVER`-Freigabe
   vermeidet den monatlichen Tokenwechsel. Befristete/widerrufene Tokens werden
   über Setup neu angefordert und am Server erneut genehmigt.
4. [ ] **Zertifikatsbetrieb vereinfachen:** Erneuerung des Serverzertifikats und
   rechtzeitige Hinweise auf dessen Ablauf erarbeiten.
5. [ ] **Bordbetrieb absichern:** autonomen Kaltstart ohne Rechner, längeren
   Dauerlauf, WLAN-Ausfall und Wiederverbindung sowie TLS-Speicherbedarf und
   Zertifikatsfehler auf dem Display testen. Anschließend die echten Batterie-,
   Motor- und Navigationsdaten am Bootsserver prüfen und das gelegentliche
   Zeilenzucken im Dauerlauf beobachten.
6. [ ] **NMEA 2000 als alternative Datenquelle ergänzen:** Im Setup zwischen
   Signal K über WLAN und direktem N2K-Empfang über die vorhandene CAN-Schnittstelle
   des Waveshare 4.3B wählen. Zunächst einen rein mithörenden Modus vorsehen,
   der ohne WLAN und Signal-K-Server arbeitet und dieselbe Oberfläche versorgt.
   Navigations-, Batterie-, Motor- und Tankdaten einschließlich Instanzzuordnung,
   Einheiten, ungültiger und veralteter Werte abbilden; Verbindungsstatus anpassen.
   Anschluss, Terminierung und Stromversorgung dokumentieren und Empfang sowie
   Wiederanlauf am echten N2K-Netz prüfen. Zusätzliche Serverwerte wie die bisherige
   Tidenvorhersage sind im reinen N2K-Betrieb nicht automatisch verfügbar.
   Gemeinsame Ansätze mit [NauticPinnace](https://github.com/Ranman86/NauticPinnace)
   prüfen.

## Entwicklung und Beiträge

Build- und Testanleitung: [CONTRIBUTING.md](CONTRIBUTING.md).
Die GitHub-Prüfung baut alle drei Firmware-Varianten und führt Verbindungs-Policy-,
Konfigurations-/Freigabe- und Vorschau-/Parser-/Touchtests aus.
Probleme bitte mit Boardversion, Firmwarestand, Serverversion und nachvollziehbaren
Schritten melden. Zugangsdaten und ungefilterte Backups nicht anhängen.

## Lizenzen

Eigener Code und Dokumentation: **Apache-2.0**, siehe [LICENSE](LICENSE).
Enthaltene Drittkomponenten behalten ihre jeweiligen Lizenzen und Urheberhinweise;
siehe [NOTICE](NOTICE), [LICENSES](LICENSES) und die Lizenzdateien unter `lib/`.
