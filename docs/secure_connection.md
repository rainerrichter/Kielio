# Sichere Verbindung zu Signal K

Kielio verwendet standardmäßig HTTPS für REST und WSS für den Datenstrom.
Der ESP32 prüft die Server-Zertifikatskette, den Hostnamen und die Gültigkeitszeit.
Das fest gebundene Arduino-SDK hat seine X.509-Datumsprüfung deaktiviert.
Deshalb ergänzt `KielioSecureClient` für HTTPS und WSS die Prüfung aller
CA-/Peer-Zertifikatsdaten, bevor die Verbindung für HTTP-Header freigegeben wird.
Die WebSocket-Anbindung nutzt dafür den Custom-Netzwerkadapter der Bibliothek;
SDK und Drittbibliotheken werden nicht verändert.
Ein Geräte-Token wird als `Authorization: Bearer …` übertragen, nie in der URL.
Der aktuelle Client liest Daten; er sendet keine Schaltbefehle.

## Bordserver vorbereiten

1. Einen aktuellen, gepatchten Signal-K-Server verwenden und HTTPS/WSS bereitstellen.
   Direkt bei Signal K ist der übliche TLS-Port `3443`; ein vorgeschalteter
   Reverse Proxy kann beispielsweise Port `443` verwenden und muss WebSocket-
   Upgrades weiterleiten. Vorhandene SensESP-/HTTP-Clients vor einer Umstellung
   berücksichtigen: Ein zusätzlicher TLS-Proxy lässt sich getrennt einrichten.
2. Ein Zertifikat verwenden, dessen DNS-Name oder IP-SAN zum eingetragenen
   `SK_HOST` passt. Nur IP/DNS eintragen, ohne Protokoll, Port oder Pfad.
   Die CA-Datei über einen vertrauenswürdigen Weg übernehmen. Ein selbst
   ausgestelltes Zertifikat wird nicht automatisch akzeptiert.
3. **Geräteanfragen erlauben** (`Allow Device Access Requests`) aktivieren.
   Für jedes Display einen eigenen Zugang mit **readonly / Leserechten**
   genehmigen. Für ein festes Display die Gültigkeit **NEVER / nie** wählen.
   Damit entfällt ein turnusmäßiger Tokenwechsel; der Zugang bleibt widerrufbar.
4. Anonymer Lesezugriff (`Allow Readonly Access`) ist dafür nicht erforderlich.
   Administratorname und Passwort gehören nicht auf das Display.

Grundlagen: [Signal-K-Sicherheit](https://signalk.org/specification/1.8.4/doc/security.html)
und [Gerätefreigabe](https://signalk.org/specification/1.8.4/doc/access_requests.html).
Kielio folgt dem vom Server gelieferten relativen `href` ausschließlich innerhalb
von `/signalk/v1/requests/` oder `/signalk/v1/access/requests/` desselben TLS-Hosts.

## Display mit dem Smartphone einrichten

1. Standard-Firmware `pio run -e ws43b -t upload` aufspielen. Ohne gespeicherte
   Konfiguration startet das Display sein eigenes **Kielio-Setup-…**-WLAN.
   Später: Zahnrad unten rechts → **Einrichten** bestätigen (Neustart).
2. Mit dem Smartphone den QR-Code scannen oder WLAN-Name und zufälliges Passwort
   vom Display übernehmen. Trotz „kein Internet“ in diesem WLAN bleiben.
   Im Browser **http://192.168.4.1** öffnen.
3. Bord-WLAN und Passwort, Signal-K-Host, HTTPS-Port und öffentliches
   CA-Zertifikat im PEM-Format eintragen (maximal 4096 Byte). Ein bereits
   gespeichertes WLAN-Passwort darf für dieselbe SSID leer bleiben.
   Das Formular zeigt den SHA-256-Fingerabdruck der gespeicherten CA.
   Zertifikat und Fingerabdruck über einen vertrauenswürdigen Weg vom Server
   übernehmen; der private Schlüssel darf niemals auf das Display gelangen.
4. Unter **Zeitquelle** einen erreichbaren NTP-Server einstellen. Leer bedeutet
   Signal-K-Host; öffentlicher Fallback ist `pool.ntp.org`. Ohne Internet einen
   lokalen Zeitserver verwenden und den Fallback bei Bedarf leeren.
5. **Speichern und verbinden**: Das Setup-WLAN verschwindet, Kielio startet neu
   und stellt über geprüftes HTTPS eine eigene Geräteanfrage mit stabiler UUID.
   Das Smartphone wieder mit dem Bord-WLAN verbinden.
6. Den Signal-K-Adminbereich öffnen und als Administrator anmelden. Unter
   **Security → Settings** muss **Allow New Device Registration** eingeschaltet
   sein, damit das Display eine Geräteanfrage stellen kann.
7. **Security → Access Requests** öffnen und die Anfrage **Kielio - Borddisplay**
   anklicken. Die **Client ID** kann mit der Geräte-ID auf der Kielio-Einrichtungsseite
   verglichen werden.
8. **Permissions: Read Only** und **Authentication Timeout: NEVER** einstellen,
   dann **Approve** anklicken. Die Freigabe gilt damit ohne Token-Ablaufdatum
   ausschließlich für lesenden Zugriff.
9. Kielio fragt den Status ab, übernimmt den Token und startet für die sichere
   Speicherung nochmals neu. Danach erscheint **Signal K TLS**. Der Token muss
   nicht manuell kopiert werden. Administrator-Zugangsdaten werden nur im
   Signal-K-Adminbereich eingegeben, nicht auf dem Display.

Nach der Freigabe steht das Display unter **Security → Devices**. Dort lässt sich
sein Zugang jederzeit widerrufen. Falls keine Anfrage erscheint, zuerst
**Allow New Device Registration**, die WLAN-Verbindung und den Status auf dem
Display prüfen. Die englischen Feldnamen beziehen sich auf den Signal-K-Adminbereich.

Die Konfiguration liegt als einzelner, begrenzter NVS-Datensatz im Display.
Normale Firmwareupdates erhalten WLAN, Host, CA, UUID und Gerätefreigabe;
ein vollständiges Flash-Löschen entfernt sie. Vor NVS-Schreibzugriffen werden
RGB-DMA und LVGL angehalten, anschließend startet das Display neu. Auch normale
Setup-/Zurück-Neustarts halten den RGB-Treiber vor dem WLAN-Abschalten an.
Der Standard-Build enthält keine persönlichen Zugangsdaten.

Das Setup ist ein eigener AP-Modus mit maximal einem WLAN-Client, ohne parallele
Verbindung zum Bord-WLAN. Das HTTP-Formular ist nur über diese Schnittstelle
erreichbar; Schreibanfragen benötigen passenden Origin und zufälligen Nonce.
Die Funkverbindung ist mit dem angezeigten WPA2-Passwort geschützt. Im normalen
Bordbetrieb laufen weder Setup-AP noch Konfigurations-Webserver. Das Formular
liefert weder WLAN-Passwort noch Token zurück.

**Grenze:** NVS ist derzeit unverschlüsselt; Secure Boot und Flash Encryption
sind nicht aktiviert. Physischer Zugriff auf Flash/Backups kann Zugangsdaten
preisgeben. TLS schützt den Transport, nicht ein gestohlenes Gerät.

## Widerruf, Ablauf und Wiederherstellung

Ein `NEVER`-Token läuft nicht monatlich ab, kann aber am Server widerrufen werden.
Ein endlich befristeter Token bleibt möglich. Bei `Zugriff abgelehnt` über das
Zahnrad die Einrichtung öffnen und **Gerätefreigabe neu anfordern** wählen;
anschließend am Server erneut genehmigen. Es gibt keine automatische Freigabe
und keine Anmeldung mit gespeicherten Admin-Zugangsdaten. Das Wechseln von
Server, Port oder CA verwirft den bisherigen Token und fordert neue Freigabe an.

Nach Ablehnung wartet Kielio auf eine ausdrückliche neue Anfrage. Bei einem
Serverneustart kann eine noch offene Anfrage verloren gehen; eine noch vorhandene
alte Anfrage am Server ablehnen und über Setup neu anfordern. Bei WLAN- oder
TLS-Problemen zuerst Host, CA und Uhrzeit prüfen. Wiederholte Anfragen mit
identischer UUID werden nicht durch neue Geräte-IDs umgangen.

Serverzertifikate müssen unabhängig vom Token gültig bleiben. Ein neues
Serverzertifikat derselben CA und mit passendem Host benötigt keine Neueinrichtung;
eine neue CA muss über Setup vertrauenswürdig übernommen werden. Automatisierte
Zertifikatserneuerung am Server bleibt ein gesonderter Arbeitsschritt.

## Optionale Compile-Konfiguration für Entwickler

Nur mit `KIELIO_COMPILED_CONFIG=1` werden beim ersten Start ohne gültige NVS-Daten
`src/secrets.h`, `src/signalk_security.h` und Host-/Port-/NTP-Vorgaben aus
`src/config.h` importiert. Die Beispieldateien und lokalen PlatformIO-Profile
zeigen das Format. Gespeicherte Einstellungen haben danach Vorrang; ein neues
Build ändert sie nicht. Persönlich gebaute Firmware mit eingebrannten
Zugangsdaten darf nicht öffentlich angeboten werden. Debug-Ausgaben der
WebSocket-/HTTP-Bibliotheken können Header enthalten und sollten bei echten
Zugangsdaten nicht aktiviert werden.

## Uhrzeit und Offline-Betrieb

Die Zertifikatsprüfung braucht eine gesetzte Uhrzeit **vor** der Verbindung.
Kielio fragt zuerst die gespeicherte lokale Zeitquelle ab (leer = Signal-K-Host),
danach den eingestellten Fallback (standardmäßig `pool.ntp.org`). Währenddessen bleibt die
Oberfläche bedienbar und zeigt bei ungesetzter Uhr `Uhrzeit fehlt`.

Für ein Boot ohne Internet einen NTP-Dienst auf dem Pi bereitstellen, dessen
Uhrzeit beispielsweise über RTC oder GPS gepflegt wird. Bei chrony müssen die
Bord-Clients ausdrücklich zugelassen werden, etwa mit `allow 10.10.10.0/24`
für genau dieses Beispielnetz. Das eigene Bordnetz einsetzen und UDP-Port 123
nur dort freigeben. Ohne öffentlichen Fallback das entsprechende Setup-Feld leeren.
Die Uhrzeit wird nicht durch einen ungesicherten Signal-K-Aufruf oder durch
deaktivierte Zertifikatsprüfung beschafft. Standard-NTP selbst ist nicht
authentifiziert; Zeitserver und Bordnetz müssen entsprechend vertrauenswürdig sein.

Ein korrekt installiertes lokales CA-Zertifikat benötigt im Betrieb keinen
Internetzugang. Nach einem Kaltstart ohne verfügbare Zeitquelle bleibt TLS
absichtlich gesperrt.

## Lokale TLS-Demo

Voraussetzungen: Node >= 22, OpenSSL, Python 3 und ein separat installierter
aktueller Signal-K-Server. Server, Schlüssel und Laufzeitdaten werden nicht
mit Kielio veröffentlicht.

```sh
python3 tools/setup_tls_demo.py --host 192.168.1.100
KIELIO_DEMO_TLS=1 node tools/signalk_demo.cjs /pfad/zum/signalk-server
```

Die IP ist ein Beispiel und muss zum Demo-Rechner passen. Das Setup erzeugt
unter `.pio/signalk-demo-tls` eine private lokale CA, ein Serverzertifikat für
diesen Host und einen **readonly**-Geräte-Token. Die passende lokale
`src/signalk_security.h` wird erzeugt. Vorhandene Zugangsdaten werden nur mit
dem ausdrücklichen Parameter `--force` ersetzt. Dieser Parameter erneuert auch
die Demo-CA; vorhandene Demo-Firmware muss anschließend neu aufgespielt werden.

Neue Demo-Tokens sind standardmäßig dauerhaft und widerrufbar; mit `--token-days 30`
lässt sich ausdrücklich eine Befristung wählen. Bereits erzeugte Tokens werden
nicht verändert. Das Serverzertifikat gilt 365 Tage, die Demo-CA 10 Jahre.
Die HTTPS/WSS-Demo läuft auf `3443`, eine reine HTTP-Weiterleitung auf `3444`.
Die bisherige anonyme HTTP-Demo auf `3000` kann unabhängig davon laufen.
Nicht benötigte Signal-K-/NMEA-TCP-Schnittstellen sind im Demo-Skript deaktiviert.

In `platformio.local.ini` den Abschnitt `env:ws43b-demo-tls` mit der richtigen
IP einstellen (siehe `platformio.local.example.ini`). Für einen Demo-Rechner
ohne eigenen NTP-Dienst beispielsweise `-DSK_NTP_SERVER=\"pool.ntp.org\"`
in dessen `build_flags` ergänzen; dafür braucht das Display Internetzugang.

Alternativ den Standard-Build per Smartphone einrichten: Demo-Host und Port
`3443`, die öffentliche `.pio/signalk-demo-tls/ca.pem` und eine erreichbare
Zeitquelle eintragen. Den Geräteantrag lokal prüfen und gezielt freigeben:

```sh
node tools/approve_demo_device.cjs --list
node tools/approve_demo_device.cjs DIE-ANGEZEIGTE-KIELIO-UUID
```

Dieses Hilfswerkzeug gilt nur für die lokale Demo, nutzt deren privaten
Signaturschlüssel im Speicher und gibt keine Tokens aus. Es genehmigt ausschließlich
einen ausdrücklich ausgewählten Antrag mit Leserechten und `NEVER`.
Bestehende Demogeräte und Benutzer bleiben bei Neustarts des Demo-Skripts erhalten.

Die Compile-Demo ist weiterhin möglich:

```sh
pio run -e ws43b-demo-tls -t upload
```

Bei Erfolg zeigt die Kopfzeile `Signal K TLS`. HTTPS-Tidenabfragen und WSS werden
zum Schutz des internen Speichers nacheinander ausgeführt: Der Datenstrom wird
für die seltene REST-Aktualisierung kurz getrennt und danach neu verbunden.

## Prüfen

```sh
python3 tools/check_connection_policy.py
python3 tools/check_device_settings.py
node tools/check_tls_demo.cjs /pfad/zum/signalk-server
node tools/check_onboarding_demo.cjs
```

Ohne Serverpfad verwendet der Integrationstest die Installation unter
`.pio/signalk-server/node_modules/signalk-server`. Die TLS-Demo muss laufen.
Die Tests prüfen HTTPS/WSS mit gültigem Token, fehlende/falsche/abgelaufene
Tokens, gesperrte Schreibzugriffe des Lesetokens, unbekannte CA, falschen
Hostnamen und ein abgelaufenes Serverzertifikat. Ein tokenfreier Signal-K-
WebSocket darf für die Anmeldung geöffnet werden, liefert aber keine Messdaten.
Der Schreibtest verwendet nur einen erfundenen Testpfad im lokalen Demo-Server;
das Skript niemals gegen einen echten Bootsserver ausführen.

Der Onboarding-Test prüft zusätzlich echte Anfrage, offene Anfrage, dauerhafte
Lesefreigabe, Datenabruf, abgewiesenes Schreiben und Widerruf.

Verbindungs-Policy und Konfigurations-/Freigabezustände werden in CI geprüft; der vollständige TLS-
Integrationstest läuft separat gegen die eingerichtete Demo. Hardwaretests
bleiben zusätzlich nötig, besonders für Kaltstart, Zeitquelle, Reconnects,
Speicher und Zertifikatswechsel. Schaltfunktionen sind ein späterer Ausbau und
benötigen gesonderte, begrenzte Schreibrechte und Sicherheitslogik.

## Lokaler Prüfstand (9. Dezember 2026)

Erneuter Hardwaretest am **9. Dezember 2026**: Am angeschlossenen Display über
den seriellen Befehl `pair` eine neue Geräteanfrage ausgelöst. Der lokale
TLS-Demoserver erhielt die Anfrage mit Leserechten; nach Freigabe mit einer
Gültigkeit von **einer Stunde** speicherte das Display den Token im NVS und
verband sich nach seinem automatischen Neustart wieder über TLS. Der Benutzer
bestätigte `Signal K TLS` und sichtbare, aktualisierte Messwerte am Display.
Anschließend auf ausdrücklichen Wunsch erneut angemeldet und mit **readonly /
NEVER** dauerhaft freigegeben. Die gespeicherte Serverfreigabe hat kein
Token-Ablaufdatum; das Display übernahm den neuen Token ins NVS und verband sich
nach dem automatischen Neustart erfolgreich über TLS. Die dauerhafte Freigabe
ersetzt die einstündige Testfreigabe und bleibt am Server widerrufbar.
Diese ersten Wiederholungen prüften die erneute Geräteanmeldung.

Anschließend wurde am **9. Dezember 2026** der vollständige Erststart mit einem
echten Smartphone geprüft: Die installierte Standard-Firmware wurde per
Flash-Abgleich bestätigt und die NVS-Partition nach privater Sicherung
zurückgesetzt. Das Display startete mit neuer Geräte-ID im Setup-WLAN. Der
Benutzer trug WLAN, Server, öffentliches CA-Zertifikat und Zeitquelle am
Smartphone ein und betätigte **Speichern und verbinden**. Die neue Geräteanfrage
kam am lokalen TLS-Demoserver an und wurde mit **readonly / NEVER** freigegeben.
Die gespeicherte Serverfreigabe enthält kein Token-Ablaufdatum. Nach Übernahme
des Tokens ins NVS und automatischem Neustart bestätigte das serielle Protokoll
die TLS-Verbindung; der Benutzer bestätigte `Signal K TLS` und aktualisierte
Messwerte auf dem Display. Für die Übernahme des öffentlichen CA-Zertifikats
wurde vorübergehend eine Hilfsseite im normalen WLAN bereitgestellt.

Bereits am **8. Dezember 2026** bestanden alle drei Firmwarevarianten,
Verbindungs-Policy, Konfigurationscodec, Freigabezustände, RGB-Treiberprüfung und
Desktop-Touch-/Parsertests.
Die Einrichtung ist zusätzlich für Desktop und Smartphone-Breite im Browser
geprüft. Am angeschlossenen ESP32 wurden Geräteanfrage, Lesefreigabe ohne Ablauf,
Speichern bei gestopptem RGB-Treiber und anschließender Neustart geprüft.
Die allgemeine Firmware ohne eingebrannte Zugangsdaten verwendet die gespeicherte
Konfiguration weiter. Der Wechsel in den Setup-Modus und zurück hält den
RGB-Treiber vor dem Reset an. Nach Neustart des Demoservers verbindet sich das Display
mit derselben Gerätefreigabe erneut.

Langzeitbetrieb und Kaltstart ohne Internet am Boot bleiben gesonderte
Hardwaretests.
