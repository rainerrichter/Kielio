// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <NetworkClient.h>
#include <NetworkClientSecure.h>
#include <mbedtls/x509_crt.h>
#include <time.h>
#include "certificate_dates.h"

#if !CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE
#error Kielio requires the peer certificate to enforce certificate validity dates
#endif

// Used by HTTPClient AND WebSockets' supported NETWORK_CUSTOM backend. Arduino
// 3.1.3's prebuilt SDK disables CONFIG_MBEDTLS_HAVE_TIME_DATE. Keep its CA/name
// checks, and additionally validate all configured CA and peer-chain dates
// BEFORE connect() returns to code that can transmit an Authorization header.
class KielioSecureClient : public NetworkClientSecure {
  static kielio::CertificateDate date(const mbedtls_x509_time &value) {
    return { value.year, value.mon, value.day, value.hour, value.min, value.sec };
  }
  static bool chainDatesValid(const mbedtls_x509_crt *chain) {
    time_t now = time(nullptr);
    if (now < kielio::MIN_TLS_EPOCH || !chain || !chain->version) return false;
    struct tm utc;
    if (!gmtime_r(&now, &utc)) return false;
    kielio::CertificateDate current = { utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour, utc.tm_min, utc.tm_sec };
    for (const auto *cert = chain; cert && cert->version; cert = cert->next) {
      if (!kielio::certificateDateValid(date(cert->valid_from), date(cert->valid_to), current)) return false;
    }
    return true;
  }
  int rejected() {
    log_e("TLS certificate date invalid, trust missing, or clock unset");
    stop();
    sslclient->last_error = MBEDTLS_ERR_X509_CERT_VERIFY_FAILED;
    return 0;
  }
  bool trustDatesValid() {
    if (_use_insecure || !_CA_cert || !*_CA_cert) return false;
    mbedtls_x509_crt roots;
    mbedtls_x509_crt_init(&roots);
    int result = mbedtls_x509_crt_parse(&roots, (const unsigned char *)_CA_cert, strlen(_CA_cert) + 1);
    bool valid = result == 0 && chainDatesValid(&roots);
    mbedtls_x509_crt_free(&roots);
    return valid;
  }
  int verified(int connected) {
    if (!connected) return 0;
    return chainDatesValid(getPeerCertificate()) ? 1 : rejected();
  }
public:
  KielioSecureClient() { _timeout = 5000; setHandshakeTimeout(5); }
  int connect(const char *host, uint16_t port) override {
    if (!trustDatesValid()) return rejected();
    return verified(NetworkClientSecure::connect(host, port));
  }
  int connect(const char *host, uint16_t port, int32_t timeout) override {
    _timeout = timeout; return connect(host, port);
  }
  int connect(IPAddress ip, uint16_t port) override {
    if (!trustDatesValid()) return rejected();
    return verified(NetworkClientSecure::connect(ip, port));
  }
  int connect(IPAddress ip, uint16_t port, int32_t timeout) override {
    _timeout = timeout; return connect(ip, port);
  }
};
