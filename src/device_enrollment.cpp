// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#include "device_enrollment.h"
#include "KielioSecureClient.h"
#include <HTTPClient.h>
#include <Arduino.h>

// HTTPClient handles chunk framing; this sink bounds the decoded response.
class EnrollmentResponse : public Stream {
public:
  String text;
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t *bytes, size_t count) override {
    if (text.length() + count > 8192) return 0;
    return text.concat((const char *)bytes, count) ? count : 0;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};

EnrollmentResult runDeviceEnrollment(kielio::DeviceSettings &s) {
  auto trust = kielio::checkConnection(true, s.host.c_str(), s.ca.c_str(), "", time(nullptr), false);
  if (trust == kielio::ConnectionIssue::ClockMissing) return EnrollmentResult::ClockMissing;
  if (trust != kielio::ConnectionIssue::None || !s.tls) return EnrollmentResult::TrustError;
  bool initial = s.enrollment == kielio::Enrollment::Requested;
  std::string path = initial ? "/signalk/v1/access/requests" : s.pendingPath;
  if (!initial && !kielio::validPendingPath(path)) return EnrollmentResult::Denied;
  KielioSecureClient client; client.setCACert(s.ca.c_str());
  HTTPClient http; http.setConnectTimeout(5000); http.setTimeout(3000); http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  String url = String("https://") + s.host.c_str() + ":" + s.port + path.c_str();
  if (!http.begin(client,url)) return EnrollmentResult::Retry;
  int code;
  if (initial) {
    JsonDocument request; request["clientId"] = s.clientId; request["description"] = "Kielio - Borddisplay"; request["permissions"] = "readonly";
    String body; serializeJson(request,body); http.addHeader("Content-Type","application/json"); code = http.POST(body);
  } else code = http.GET();
  EnrollmentResponse response;
  bool bounded = (http.getSize() <= 8192) && code > 0 && http.writeToStream(&response) >= 0;
  char tlsMessage[2] = {}; int tlsError = client.lastError(tlsMessage,sizeof tlsMessage);
  http.end(); client.stop();
  if (code < 0) return tlsError ? EnrollmentResult::TrustError : EnrollmentResult::Retry;
  if (code >= 500) return EnrollmentResult::Retry;
  if (!bounded) return EnrollmentResult::TrustError;
  JsonDocument doc;
  auto jsonError = deserializeJson(doc,response.text,DeserializationOption::NestingLimit(8));
  if (jsonError && code < 400) return EnrollmentResult::Retry;
  switch (kielio::applyEnrollmentReply(s,code,doc.as<JsonVariantConst>())) {
    case kielio::EnrollmentReply::Changed: return EnrollmentResult::Changed;
    case kielio::EnrollmentReply::Denied: return EnrollmentResult::Denied;
    case kielio::EnrollmentReply::Waiting: return EnrollmentResult::Waiting;
    default: return EnrollmentResult::TrustError;
  }
}
