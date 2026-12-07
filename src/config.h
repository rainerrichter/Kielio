#pragma once
// ================== HIER ANPASSEN ==================
// WLAN-Zugangsdaten stehen in src/secrets.h (wird nicht ins Repo eingecheckt).

// IP-Adresse oder Hostname des Signal K Servers (Raspberry Pi)
// z.B. OpenPlotter-Hotspot: 10.10.10.1
#ifndef SK_HOST
#define SK_HOST        "10.10.10.1"
#endif
#ifndef SK_PORT
#define SK_PORT        3000
#endif

// Zeitzone (POSIX-Format). Mitteleuropa mit Sommerzeit:
#define TZ_STRING      "CET-1CEST,M3.5.0,M10.5.0/3"

// Werte, die laenger als so viele Sekunden nicht aktualisiert wurden, werden ausgegraut
#define STALE_SECONDS  15

// Wie oft die Tidendaten zusaetzlich per REST abgefragt werden (Sekunden)
#define TIDE_POLL_SECONDS 300
