// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdint.h>
#include <string.h>
#include "certificate_dates.h"

namespace kielio {
enum class ConnectionIssue { None, InvalidHost, MissingCertificate, MissingToken, InvalidToken, PlaintextToken, ClockMissing };

// Check before constructing a network client or attaching any credentials.
inline ConnectionIssue checkConnection(bool tls, const char *host, const char *ca, const char *token, int64_t now, bool requireToken = true) {
  if (!host || !*host || strlen(host) > 253 || strpbrk(host, ":/@?#\\ \t\r\n")) return ConnectionIssue::InvalidHost;
  if (!token) token = "";
  if (!tls) return *token ? ConnectionIssue::PlaintextToken : ConnectionIssue::None;
  if (!ca || !strstr(ca, "-----BEGIN CERTIFICATE-----") || !strstr(ca, "-----END CERTIFICATE-----")) return ConnectionIssue::MissingCertificate;
  if (!*token && requireToken) return ConnectionIssue::MissingToken;
  if (strlen(token) > 2048) return ConnectionIssue::InvalidToken;
  for (const char *p = token; *p; ++p) {
    bool allowed = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
                   (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' || *p == '.';
    if (!allowed) return ConnectionIssue::InvalidToken;
  }
  // X.509 performs the actual validity-period check. Do not even connect with
  // an unset clock: TLS must never depend on time obtained through that TLS link.
  if (now < MIN_TLS_EPOCH) return ConnectionIssue::ClockMissing;
  return ConnectionIssue::None;
}
}
