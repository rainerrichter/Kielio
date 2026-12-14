// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdint.h>

namespace kielio {
constexpr int64_t MIN_TLS_EPOCH = 1735689600LL; // 2025-01-01 UTC
struct CertificateDate { int year, month, day, hour, minute, second; };
inline int compareCertificateDate(const CertificateDate &left, const CertificateDate &right) {
  const int a[] = { left.year, left.month, left.day, left.hour, left.minute, left.second };
  const int b[] = { right.year, right.month, right.day, right.hour, right.minute, right.second };
  for (int i = 0; i < 6; ++i) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
  return 0;
}
inline bool certificateDateValid(const CertificateDate &from, const CertificateDate &until, const CertificateDate &now) {
  return compareCertificateDate(from, now) <= 0 && compareCertificateDate(now, until) <= 0;
}
}
