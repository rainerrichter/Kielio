// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#include "setup_portal.h"
#include <WiFi.h>
#include <WebServer.h>
#include <esp_random.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/sha256.h>
#include "setup_page.h"

static WebServer server(80);
static kielio::DeviceSettings *settings;
static String nonce, apSsid;
static bool saved = false;
static uint32_t savedAt = 0;
static bool english = false;  // Language of the current request's error messages.
// Server messages are German in code (also used for serial logs); translate for the form.
static const char *localized(const char *message) {
  static const char *const pairs[][2] = {
    {"Nur im Setup-WLAN erreichbar", "Only reachable from the setup Wi-Fi"},
    {"Setup-Anfrage abgewiesen. Seite neu laden.", "Setup request rejected. Reload the page."},
    {"Anfrage zu gross", "Request too large"},
    {"Einstellungen ungueltig", "Invalid settings"},
    {"Einstellungen unvollstaendig", "Incomplete settings"},
    {"Einstellungen zu gross", "Settings too large"},
    {"Gueltiges CA-Zertifikat (PEM) erforderlich", "A valid CA certificate (PEM) is required"},
    {"Nullzeichen in Einstellungen", "Null character in settings"},
    {"NTP-Host pruefen", "Check the NTP host"},
    {"Anfragepfad ungueltig", "Invalid request path"},
    {"Anfragepfad fehlt", "Request path missing"},
    {"Sprache ungueltig", "Invalid language"},
    {"WLAN-Name fehlt", "Wi-Fi name missing"},
    {"WLAN-Passwort zu kurz", "Wi-Fi password too short"},
    {"Server oder CA pruefen", "Check server or CA"},
  };
  if (english) for (const auto &pair : pairs) if (!strcmp(pair[0], message)) return pair[1];
  return message;
}
static bool fromSetupInterface() { return server.client().localIP() == WiFi.softAPIP(); }
static void noCache() {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "DENY");
}
static void error(int code, const char *message) {
  noCache(); JsonDocument doc; doc["error"] = localized(message);
  String out; serializeJson(doc, out); server.send(code, "application/json", out);
}
static bool parseCa(const std::string &pem, String *fingerprint = nullptr) {
  mbedtls_x509_crt ca; mbedtls_x509_crt_init(&ca);
  bool ok = mbedtls_x509_crt_parse(&ca, (const unsigned char *)pem.c_str(), pem.size() + 1) == 0 && ca.version && mbedtls_x509_crt_get_ca_istrue(&ca);
  if (ok && fingerprint) {
    uint8_t digest[32]; mbedtls_sha256(ca.raw.p, ca.raw.len, digest, 0); *fingerprint = "";
    char pair[4]; for (size_t i = 0; i < sizeof digest; ++i) { snprintf(pair, sizeof pair, "%02X", digest[i]); if (i) *fingerprint += ':'; *fingerprint += pair; }
  }
  mbedtls_x509_crt_free(&ca); return ok;
}
void setupPortalBegin(kielio::DeviceSettings &config) {
  settings = &config; english = config.language == "en";
  uint8_t random[24]; esp_fill_random(random, sizeof random); nonce = "";
  char pair[3]; for (uint8_t byte : random) { snprintf(pair, sizeof pair, "%02x", byte); nonce += pair; }
  apSsid = String("Kielio-Setup-") + config.clientId.substr(30).c_str();
  WiFi.softAPConfig(IPAddress(192,168,4,1), IPAddress(192,168,4,1), IPAddress(255,255,255,0));
  WiFi.softAP(apSsid.c_str(), config.setupPassword.c_str(), 1, 0, 1);
  const char *headers[] = { "Origin", "X-Kielio-Setup" };
  server.collectHeaders(headers, 2);
  server.on("/", HTTP_GET, [] {
    if (!fromSetupInterface()) { error(403,"Nur im Setup-WLAN erreichbar"); return; }
    noCache();
    server.sendHeader("Content-Security-Policy", String("default-src 'self'; script-src 'nonce-") + nonce + "'; style-src 'unsafe-inline'; object-src 'none'; frame-ancestors 'none'");
    String page = FPSTR(KIELIO_SETUP_PAGE); page.replace("@@NONCE@@", nonce);
    server.send(200,"text/html; charset=utf-8",page);
  });
  server.on("/api/config", HTTP_GET, [] {
    if (!fromSetupInterface()) { error(403,"Nur im Setup-WLAN erreichbar"); return; }
    noCache(); JsonDocument doc;
    doc["ssid"] = settings->ssid; doc["host"] = settings->host; doc["port"] = settings->port;
    doc["ca"] = settings->ca; doc["ntp"] = settings->ntp; doc["fallback"] = settings->ntpFallback;
    doc["passwordSet"] = !settings->password.empty(); doc["paired"] = !settings->token.empty();
    doc["clientId"] = settings->clientId; doc["nonce"] = nonce; doc["language"] = settings->language;
    String fingerprint; if (!settings->ca.empty()) parseCa(settings->ca, &fingerprint);
    doc["fingerprint"] = fingerprint;
    String out; serializeJson(doc,out); server.send(200,"application/json",out);
  });
  server.on("/api/config", HTTP_POST, [] {
    english = settings->language == "en";
    if (!kielio::setupRequestAllowed(fromSetupInterface(), server.header("Origin").c_str(), server.header("X-Kielio-Setup").c_str(), nonce.c_str())) {
      error(403,"Setup-Anfrage abgewiesen. Seite neu laden."); return;
    }
    String body = server.arg("plain");
    if (body.length() > kielio::MAX_SETTINGS_BYTES) { error(413,"Anfrage zu gross"); return; }
    JsonDocument doc;
    if (deserializeJson(doc,body) || !doc["port"].is<unsigned>() || doc["port"].as<unsigned>() < 1 || doc["port"].as<unsigned>() > 65535) { error(400,"Einstellungen ungueltig"); return; }
    if (doc["language"].is<const char *>()) english = doc["language"] == "en";
    for (const char *key : {"ssid","password","host","ca","ntp","fallback"}) if (!doc[key].is<const char *>()) { error(400,"Einstellungen unvollstaendig"); return; }
    auto next = *settings;
    if (doc["language"].is<const char *>()) next.language = doc["language"].as<std::string>();
    next.ssid = doc["ssid"].as<std::string>(); next.password = doc["password"].as<std::string>();
    if (doc["keepPassword"] == true && next.ssid == settings->ssid && next.password.empty()) next.password = settings->password;
    next.host = doc["host"].as<std::string>(); next.port = doc["port"].as<unsigned>();
    next.ca = doc["ca"].as<std::string>(); next.ntp = doc["ntp"].as<std::string>(); next.ntpFallback = doc["fallback"].as<std::string>(); next.tls = true;
    bool newIdentity = next.host != settings->host || next.port != settings->port || next.ca != settings->ca;
    if (newIdentity || doc["repair"] == true || next.token.empty()) { next.token.clear(); next.pendingPath.clear(); next.enrollment = kielio::Enrollment::Requested; }
    if (auto message = kielio::validateSettings(next)) { error(400,message); return; }
    if (kielio::encodeSettings(next).size() > kielio::MAX_SETTINGS_BYTES) { error(400,"Einstellungen zu gross"); return; }
    if (!parseCa(next.ca)) { error(400,"Gueltiges CA-Zertifikat (PEM) erforderlich"); return; }
    *settings = std::move(next); saved = true; savedAt = millis();
    noCache(); server.send(202,"application/json","{\"accepted\":true}");
  });
  server.onNotFound([] { if (!fromSetupInterface()) error(403,"Nur im Setup-WLAN erreichbar"); else { server.sendHeader("Location","http://192.168.4.1/"); server.send(302,"text/plain",""); } });
  server.begin();
}
bool setupPortalLoop() { server.handleClient(); return saved && millis() - savedAt >= 250; }
void setupPortalStop() { server.stop(); }
const char *setupPortalSsid() { return apSsid.c_str(); }
