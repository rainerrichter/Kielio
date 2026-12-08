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
3. Für jedes Display einen eigenen Gerätezugang mit **readonly** genehmigen.
   Dafür kann zunächst von einem vertrauenswürdigen Rechner eine Access Request
   mit einer frischen UUID und `permissions: "readonly"` gestellt werden:

   ```sh
   curl --cacert bord-ca.pem -H 'Content-Type: application/json' \
     --data '{"clientId":"EINE-FRISCHE-UUID","description":"Kielio Display","permissions":"readonly"}' \
     https://SIGNALK-HOST:3443/signalk/v1/access/requests
   ```

   Die UUID beispielsweise mit `uuidgen` erzeugen und den Platzhalter ersetzen.
   Im Signal-K-Adminbereich unter Security die Anfrage mit Leserechten genehmigen.
   Die vom Server zurückgegebene `href` anschließend am selben HTTPS-Server mit
   `--cacert bord-ca.pem` abfragen und das genehmigte Token lokal übernehmen.
   Administratorname und Passwort gehören nicht in die Firmware.
4. Anonymer Lesezugriff (`Allow Readonly Access`) ist für Kielio mit Token nicht
   erforderlich. Der Token bleibt widerrufbar; Ablauf oder Widerruf ergeben
   `Zugriff abgelehnt`. Erneuerung und erneute Freigabe erfolgen derzeit manuell.

Grundlagen: [Signal-K-Sicherheit](https://signalk.org/specification/1.8.4/doc/security.html)
und [Gerätefreigabe](https://signalk.org/specification/1.8.4/doc/access_requests.html).

## Display konfigurieren

`src/signalk_security.example.h` nach `src/signalk_security.h` kopieren. Dort nur
den rohen Geräte-Token und das öffentliche Root-CA-Zertifikat hinterlegen:

```cpp
#pragma once
#define SK_AUTH_TOKEN "DEIN-GERAETE-TOKEN"
#define SK_CA_CERT R"PEM(-----BEGIN CERTIFICATE-----
HIER-DAS-ECHTE-CA-ZERTIFIKAT
-----END CERTIFICATE-----
)PEM"
```

Diese lokale Datei ist von Git ausgeschlossen. Auch eine persönlich gebaute
Firmware enthält Zugangsdaten und darf so nicht öffentlich angeboten werden.
Der private Schlüssel des Servers oder der CA gehört niemals auf das Display.

In `src/config.h` Host, TLS-Port und Zeitquelle einstellen. Der Standard-Build
`ws43b` verwendet `SK_USE_TLS=1`; fehlende CA oder fehlender Token sperren die
Verbindung. Es gibt keinen automatischen HTTP-Rückfall und kein Überspringen
der Zertifikatsprüfung. Debug-Ausgaben der WebSocket-/HTTP-Bibliotheken können
Header enthalten und sollten bei echten Zugangsdaten nicht aktiviert werden.

## Uhrzeit und Offline-Betrieb

Die Zertifikatsprüfung braucht eine gesetzte Uhrzeit **vor** der Verbindung.
Kielio fragt zuerst `SK_NTP_SERVER` ab (standardmäßig der Signal-K-Host), danach
`SK_NTP_FALLBACK` (standardmäßig `pool.ntp.org`). Währenddessen bleibt die
Oberfläche bedienbar und zeigt bei ungesetzter Uhr `Uhrzeit fehlt`.

Für ein Boot ohne Internet einen NTP-Dienst auf dem Pi bereitstellen, dessen
Uhrzeit beispielsweise über RTC oder GPS gepflegt wird. Bei chrony müssen die
Bord-Clients ausdrücklich zugelassen werden, etwa mit `allow 10.10.10.0/24`
für genau dieses Beispielnetz. Das eigene Bordnetz einsetzen und UDP-Port 123
nur dort freigeben. Ohne öffentlichen Fallback `SK_NTP_FALLBACK` auf `""` setzen.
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

Der Token gilt 30 Tage, das Serverzertifikat 365 Tage und die Demo-CA 10 Jahre.
Die HTTPS/WSS-Demo läuft auf `3443`, eine reine HTTP-Weiterleitung auf `3444`.
Die bisherige anonyme HTTP-Demo auf `3000` kann unabhängig davon laufen.
Nicht benötigte Signal-K-/NMEA-TCP-Schnittstellen sind im Demo-Skript deaktiviert.

In `platformio.local.ini` den Abschnitt `env:ws43b-demo-tls` mit der richtigen
IP einstellen (siehe `platformio.local.example.ini`). Für einen Demo-Rechner
ohne eigenen NTP-Dienst beispielsweise `-DSK_NTP_SERVER=\"pool.ntp.org\"`
in dessen `build_flags` ergänzen; dafür braucht das Display Internetzugang.

```sh
pio run -e ws43b-demo-tls -t upload
```

Bei Erfolg zeigt die Kopfzeile `Signal K TLS`. HTTPS-Tidenabfragen und WSS werden
zum Schutz des internen Speichers nacheinander ausgeführt: Der Datenstrom wird
für die seltene REST-Aktualisierung kurz getrennt und danach neu verbunden.

## Prüfen

```sh
python3 tools/check_connection_policy.py
node tools/check_tls_demo.cjs /pfad/zum/signalk-server
```

Ohne Serverpfad verwendet der Integrationstest die Installation unter
`.pio/signalk-server/node_modules/signalk-server`. Die TLS-Demo muss laufen.
Die Tests prüfen HTTPS/WSS mit gültigem Token, fehlende/falsche/abgelaufene
Tokens, gesperrte Schreibzugriffe des Lesetokens, unbekannte CA, falschen
Hostnamen und ein abgelaufenes Serverzertifikat. Ein tokenfreier Signal-K-
WebSocket darf für die Anmeldung geöffnet werden, liefert aber keine Messdaten.
Der Schreibtest verwendet nur einen erfundenen Testpfad im lokalen Demo-Server;
das Skript niemals gegen einen echten Bootsserver ausführen.

Die reine Verbindungs-Policy wird in CI geprüft; der vollständige TLS-
Integrationstest läuft separat gegen die eingerichtete Demo. Hardwaretests
bleiben zusätzlich nötig, besonders für Kaltstart, Zeitquelle, Reconnects,
Speicher und Zertifikatswechsel. Schaltfunktionen sind ein späterer Ausbau und
benötigen gesonderte, begrenzte Schreibrechte und Sicherheitslogik.
