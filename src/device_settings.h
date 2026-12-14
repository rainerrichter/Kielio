// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <ArduinoJson.h>
#include <string>
#include <utility>
#include "connection_policy.h"

namespace kielio {
enum class Enrollment { Idle, Requested, Pending, Denied };
struct DeviceSettings {
  std::string ssid, password, host, ca, token, clientId, pendingPath, setupPassword;
  std::string ntp = "", ntpFallback = "pool.ntp.org";
  std::string language = "de";  // Display and setup language: "de" or "en".
  uint16_t port = 3443;
  bool tls = true;
  Enrollment enrollment = Enrollment::Idle;
};
constexpr size_t MAX_SETTINGS_BYTES = 8192;
inline bool validClientId(const std::string &id) {
  if (id.size() != 36 || id[14] != '4' || std::string("89abAB").find(id[19]) == std::string::npos) return false;
  for (size_t i = 0; i < id.size(); ++i) {
    if (i == 8 || i == 13 || i == 18 || i == 23) { if (id[i] != '-') return false; }
    else if (!((id[i] >= '0' && id[i] <= '9') || (id[i] >= 'a' && id[i] <= 'f') || (id[i] >= 'A' && id[i] <= 'F'))) return false;
  }
  return true;
}
inline bool validPendingPath(const std::string &path) {
  // Specification examples and current Node server use these two local paths.
  const std::string accessPrefix = "/signalk/v1/access/requests/";
  const std::string prefix = path.compare(0, accessPrefix.size(), accessPrefix) == 0 ? accessPrefix : "/signalk/v1/requests/";
  if (path.compare(0, prefix.size(), prefix) || path.size() <= prefix.size() || path.size() > 200) return false;
  for (size_t i = prefix.size(); i < path.size(); ++i) {
    char c = path[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
  }
  return true;
}
inline const char *validateSettings(const DeviceSettings &s, bool allowEmpty = false) {
  for (const auto *value : {&s.ssid,&s.password,&s.host,&s.ca,&s.token,&s.clientId,&s.pendingPath,&s.setupPassword,&s.ntp,&s.ntpFallback})
    if (value->find('\0') != std::string::npos) return "Nullzeichen in Einstellungen";
  if (s.ssid.size() > 32 || s.password.size() > 64 || s.host.size() > 253 || s.ca.size() > 4096 ||
      s.token.size() > 2048 || s.ntp.size() > 253 || s.ntpFallback.size() > 253 ||
      s.setupPassword.size() < 12 || s.setupPassword.size() > 32 || !validClientId(s.clientId) || !s.port) return "Einstellungen ungueltig";
  for (const auto *host : {&s.ntp,&s.ntpFallback})
    if (!host->empty() && checkConnection(false,host->c_str(),"","",MIN_TLS_EPOCH) != ConnectionIssue::None) return "NTP-Host pruefen";
  if (!s.pendingPath.empty() && !validPendingPath(s.pendingPath)) return "Anfragepfad ungueltig";
  if (s.enrollment == Enrollment::Pending && s.pendingPath.empty()) return "Anfragepfad fehlt";
  if (s.language != "de" && s.language != "en") return "Sprache ungueltig";
  if (allowEmpty && s.ssid.empty() && s.host.empty() && s.ca.empty() && s.token.empty()) return nullptr;
  if (s.ssid.empty()) return "WLAN-Name fehlt";
  if (!s.password.empty() && s.password.size() < 8) return "WLAN-Passwort zu kurz";
  auto issue = checkConnection(s.tls, s.host.c_str(), s.ca.c_str(), s.token.c_str(), MIN_TLS_EPOCH, false);
  if (issue != ConnectionIssue::None) return "Server oder CA pruefen";
  return nullptr;
}
inline std::string encodeSettings(const DeviceSettings &s) {
  JsonDocument doc;
  doc["version"] = 1; doc["ssid"] = s.ssid; doc["password"] = s.password;
  doc["host"] = s.host; doc["port"] = s.port; doc["ca"] = s.ca; doc["token"] = s.token;
  doc["clientId"] = s.clientId; doc["pendingPath"] = s.pendingPath; doc["setupPassword"] = s.setupPassword;
  doc["ntp"] = s.ntp; doc["ntpFallback"] = s.ntpFallback; doc["tls"] = s.tls;
  doc["enrollment"] = (int)s.enrollment; doc["language"] = s.language;
  std::string out; serializeJson(doc, out); return out;
}
inline bool decodeSettings(const char *json, size_t length, DeviceSettings &result) {
  if (!json || !length || length > MAX_SETTINGS_BYTES) return false;
  JsonDocument doc;
  if (deserializeJson(doc, json, length) || doc["version"] != 1 || !doc["port"].is<unsigned>() ||
      doc["port"].as<unsigned>() == 0 || doc["port"].as<unsigned>() > 65535 || !doc["tls"].is<bool>() ||
      !doc["enrollment"].is<int>() || doc["enrollment"].as<int>() < 0 || doc["enrollment"].as<int>() > 3) return false;
  for (const char *key : {"ssid", "password", "host", "ca", "token", "clientId", "pendingPath", "setupPassword", "ntp", "ntpFallback"})
    if (!doc[key].is<const char *>()) return false;
  DeviceSettings s;
  s.ssid = doc["ssid"].as<std::string>(); s.password = doc["password"].as<std::string>();
  s.host = doc["host"].as<std::string>(); s.port = doc["port"].as<unsigned>();
  s.ca = doc["ca"].as<std::string>(); s.token = doc["token"].as<std::string>();
  s.clientId = doc["clientId"].as<std::string>(); s.pendingPath = doc["pendingPath"].as<std::string>();
  s.setupPassword = doc["setupPassword"].as<std::string>(); s.ntp = doc["ntp"].as<std::string>();
  s.ntpFallback = doc["ntpFallback"].as<std::string>(); s.tls = doc["tls"].as<bool>();
  s.enrollment = (Enrollment)doc["enrollment"].as<int>();
  // Settings stored before the language option have no key and stay German.
  if (doc["language"].is<const char *>()) s.language = doc["language"].as<std::string>();
  else if (!doc["language"].isNull()) return false;
  if (validateSettings(s, true)) return false;
  result = std::move(s); return true;
}
inline bool setupRequestAllowed(bool fromSetupInterface, const std::string &origin, const std::string &nonce, const std::string &expected) {
  if (!fromSetupInterface || origin != "http://192.168.4.1" || nonce.size() != expected.size() || expected.size() < 24) return false;
  unsigned diff = 0;
  for (size_t i = 0; i < nonce.size(); ++i) diff |= (unsigned char)nonce[i] ^ (unsigned char)expected[i];
  return diff == 0;
}
enum class EnrollmentReply { Waiting, Changed, Denied, Invalid };
inline EnrollmentReply applyEnrollmentReply(DeviceSettings &s, int code, JsonVariantConst doc) {
  if (doc["statusCode"].is<int>() && doc["statusCode"].as<int>() >= 400) code = doc["statusCode"].as<int>();
  if (code == 400 || code == 401 || code == 403 || code == 404 || doc["accessRequest"]["permission"] == "DENIED") {
    s.token.clear(); s.pendingPath.clear(); s.enrollment = Enrollment::Denied; return EnrollmentReply::Denied;
  }
  if (s.enrollment == Enrollment::Requested && code == 202 && doc["href"].is<const char *>()) {
    std::string href = doc["href"].as<std::string>();
    if (!validPendingPath(href)) return EnrollmentReply::Invalid;
    s.pendingPath = href; s.enrollment = Enrollment::Pending; return EnrollmentReply::Changed;
  }
  if (code == 200 && doc["state"] == "PENDING") return EnrollmentReply::Waiting;
  if (s.enrollment == Enrollment::Pending && code == 200 && doc["accessRequest"]["permission"] == "APPROVED" && doc["accessRequest"]["token"].is<const char *>()) {
    std::string token = doc["accessRequest"]["token"].as<std::string>();
    if (checkConnection(true,s.host.c_str(),s.ca.c_str(),token.c_str(),MIN_TLS_EPOCH) != ConnectionIssue::None) return EnrollmentReply::Invalid;
    s.token = std::move(token); s.pendingPath.clear(); s.enrollment = Enrollment::Idle; return EnrollmentReply::Changed;
  }
  return EnrollmentReply::Invalid;
}
bool loadSettings(DeviceSettings &settings);
bool storeSettings(const DeviceSettings &settings); // Only before LCD init or after safe shutdown.
void ensureDeviceIdentity(DeviceSettings &settings);
}
