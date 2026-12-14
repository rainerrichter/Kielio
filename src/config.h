// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#ifndef KIELIO_COMPILED_CONFIG
#define KIELIO_COMPILED_CONFIG 0
#endif
// Optional first-boot compile-time defaults; normal setup uses persistent NVS.
// KIELIO_COMPILED_CONFIG=1 enables ignored secrets.h / signalk_security.h imports.

// IP-Adresse oder Hostname des Signal K Servers (Raspberry Pi)
// z.B. OpenPlotter-Hotspot: 10.10.10.1
#ifndef SK_HOST
#define SK_HOST        "10.10.10.1"
#endif
// Secure by default. Plain HTTP is an explicit, token-free legacy/demo option.
#ifndef SK_USE_TLS
#define SK_USE_TLS     1
#endif
#if SK_USE_TLS != 0 && SK_USE_TLS != 1
#error SK_USE_TLS must be 0 or 1
#endif
#if SK_USE_TLS
#define SK_TLS_STATUS "TLS"
#else
#define SK_TLS_STATUS "OK"
#endif
#ifndef SK_PORT
#define SK_PORT        (SK_USE_TLS ? 3443 : 3000)
#endif
static_assert(SK_PORT > 0 && SK_PORT <= 65535, "Invalid Signal K port");

// First use the onboard time server; public NTP is only a fallback.
#ifndef SK_NTP_SERVER
#define SK_NTP_SERVER SK_HOST
#endif
#ifndef SK_NTP_FALLBACK
#define SK_NTP_FALLBACK "pool.ntp.org"
#endif

// Zeitzone (POSIX-Format). Mitteleuropa mit Sommerzeit:
#define TZ_STRING      "CET-1CEST,M3.5.0,M10.5.0/3"

// Werte, die laenger als so viele Sekunden nicht aktualisiert wurden, werden ausgegraut
#define STALE_SECONDS  15

// Wie oft die Tidendaten zusaetzlich per REST abgefragt werden (Sekunden)
#define TIDE_POLL_SECONDS 300
