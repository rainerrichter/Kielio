// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
/*
 * Kielio – Signal K Anzeige (Tide, Tiefe, Fahrt, Wind, Luftdruck)
 * Hardware: Waveshare ESP32-S3-Touch-LCD-4.3B(-BOX), 800x480, GT911-Touch
 *
 * Datenweg:  Signal K Server (Raspberry Pi)  --WLAN/WebSocket-->  ESP32-S3
 *
 * Board-Initialisierung (esp_lv_adapter_arduino.*, include/esp_panel_board_custom_conf.h)
 * stammt aus Waveshares Beispiel 10_lvgl_v9_demo (Apache-2.0).
 */
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "KielioSecureClient.h"
#include <WebSocketsClient.h>
#include <type_traits>
#include <ArduinoJson.h>
#include <esp_display_panel.hpp>
#include <lvgl.h>
#include "esp_panel_board_custom_conf.h"

#include "esp_lv_adapter_arduino.h"
#include "esp_rgb_panel_override.h"
#include "config.h"
#if KIELIO_COMPILED_CONFIG && __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#endif
#if KIELIO_COMPILED_CONFIG && __has_include("signalk_security.h")
#include "signalk_security.h"
#endif
#ifndef SK_AUTH_TOKEN
#define SK_AUTH_TOKEN ""
#endif
#ifndef SK_CA_CERT
#define SK_CA_CERT ""
#endif
#include "connection_policy.h"
#include "device_settings.h"
#include "device_enrollment.h"
#include "setup_portal.h"
#include <esp_system.h>
#include <bootloader_random.h>
#include "data.h"
#include "signalk.h"
#include "ui.h"

static_assert(std::is_same<WEBSOCKETS_NETWORK_SSL_CLASS, KielioSecureClient>::value,
              "WebSockets must use the date-verifying Kielio TLS client");

using namespace esp_panel::drivers;
using namespace esp_panel::board;

BoatData data;
volatile LinkState linkState = LINK_NO_WIFI;
bool signalKTls = SK_USE_TLS;
static kielio::DeviceSettings settings;
static bool setupMode = false;
static volatile bool setupRequested = false, restartRequested = false;
static volatile int languageRequested = -1;
RTC_NOINIT_ATTR static uint32_t setupBootMagic[2];
static constexpr uint32_t SETUP_MAGIC = 0x4B49454C;

static Board *board = nullptr;
static WebSocketsClient ws;
static volatile bool wsConnected = false;
static uint32_t lastTidePoll = 0;
static bool tidePollDue = true;
static bool wsStarted = false;
static bool authFailed = false;
static bool tlsFailed = false;
static String authorization;

static void halt(const char *msg) { Serial.println(msg); while (true) delay(1000); }

void uiRequestSetup() { setupRequested = true; }
void uiRequestRestart() { restartRequested = true; }
void uiRequestLanguage(UiLanguage language) { languageRequested = language; }
static void restartDevice(bool intoSetup = false) {
  // ESP.restart also touches flash/cache. Stop RGB before Wi-Fi shutdown events
  // and the reset sequence, including ordinary setup/back-button restarts.
  uiSetBacklight(false);
  if (esp_lv_adapter_shutdown_for_flash() != ESP_OK) halt("Display konnte vor Neustart nicht gestoppt werden");
  if (setupMode) setupPortalStop();
  WiFi.mode(WIFI_OFF);
  delay(50);
  setupBootMagic[0] = intoSetup ? SETUP_MAGIC : 0;
  setupBootMagic[1] = intoSetup ? ~SETUP_MAGIC : 0;
  ESP.restart();
}
static void saveAndRestart() {
  if (wsStarted) ws.disconnect();
  if (setupMode) setupPortalStop();
  uiSetBacklight(false);
  if (esp_lv_adapter_shutdown_for_flash() != ESP_OK) halt("Display konnte vor Speichern nicht gestoppt werden");
  bool ok = kielio::storeSettings(settings);
  Serial.println(ok ? "Kielio: Einstellungen sicher gespeichert, Neustart" : "Kielio: Speichern fehlgeschlagen; bisherige Einstellungen bleiben erhalten");
  restartDevice(!ok);
}

void uiSetBacklight(bool on) {
  if (board && board->getBacklight()) { if (on) board->getBacklight()->on(); else board->getBacklight()->off(); }
}

// ------------------------------------------------------------ Signal K ----
static void sendSubscription() {
  JsonDocument doc;
  doc["context"] = "vessels.self";
  JsonArray subs = doc["subscribe"].to<JsonArray>();
  for (size_t i = 0; i < SK_SUB_PATH_COUNT; i++) {
    JsonObject s = subs.add<JsonObject>();
    s["path"] = SK_SUB_PATHS[i];
    s["period"] = 1000;
    s["policy"] = "instant";
  }
  String out;
  serializeJson(doc, out);
  ws.sendTXT(out);
}

static void onWsEvent(WStype_t type, uint8_t *payload, size_t len) {
  switch (type) {
    case WStype_CONNECTED:
      wsConnected = true;
      ws.setReconnectInterval(5000);
      Serial.printf("Signal K verbunden (%s), freier Heap %u Bytes\n", settings.tls ? "TLS, Token" : "HTTP, anonym", ESP.getFreeHeap());
      sendSubscription();
      break;
    case WStype_DISCONNECTED:
      wsConnected = false;
      Serial.println("Signal K getrennt");
      break;
    case WStype_TEXT: {
      JsonDocument doc;
      if (deserializeJson(doc, payload, len)) break;
      if (esp_lv_adapter_lock(-1) == ESP_OK) { applyDelta(doc); esp_lv_adapter_unlock(); }
      break;
    }
    default: break;
  }
}

// Tidendaten aendern sich selten: beim Verbinden und periodisch per REST holen
static int pollTide() {
  HTTPClient http;
  std::unique_ptr<NetworkClient> client;
  if (settings.tls) { auto secure = new KielioSecureClient(); secure->setCACert(settings.ca.c_str()); client.reset(secure); }
  else client.reset(new NetworkClient());
  String url = String(settings.tls ? "https://" : "http://") + settings.host.c_str() + ":" + settings.port + "/signalk/v1/api/vessels/self/environment/tide";
  http.setConnectTimeout(5000);
  http.setTimeout(3000);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(*client, url)) return -1;
  if (authorization.length()) http.addHeader("Authorization", authorization);
  int code = http.GET();
  if (code == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, http.getStream()) && esp_lv_adapter_lock(-1) == ESP_OK) {
      applyTideRest(doc);
      esp_lv_adapter_unlock();
    }
  } else {
    Serial.printf("Tide REST: HTTP %d%s\n", code, (code == 401 || code == 403) ? " (Token/Rechte pruefen)" : "");
    if (settings.tls && code < 0) {
      char error[128] = {}; int tlsCode = static_cast<KielioSecureClient *>(client.get())->lastError(error, sizeof error);
      Serial.printf("TLS-Verbindung fehlgeschlagen: %d %s\n", tlsCode, error);
    }
  }
  http.end();
  client->stop();
  return code;
}

static void startWebSocket() {
  if (settings.tls) ws.beginSslWithCA(settings.host.c_str(), settings.port, "/signalk/v1/stream?subscribe=none", settings.ca.c_str());
  else ws.begin(settings.host.c_str(), settings.port, "/signalk/v1/stream?subscribe=none");
  if (authorization.length()) ws.setAuthorization(authorization.c_str());
  ws.onEvent(onWsEvent);
  ws.setReconnectInterval(500);
  ws.enableHeartbeat(15000, 3000, 2);
  wsStarted = true;
}

// --------------------------------------------------------------- setup ----
void setup() {
  Serial.begin(115200);
  Serial.println("Kielio Start");
  bool stored = kielio::loadSettings(settings);
  if (!stored) {
    // Before Wi-Fi/ADC init, explicitly enable hardware entropy for setup credentials.
    bootloader_random_enable();
    kielio::ensureDeviceIdentity(settings);
    bootloader_random_disable();
#if KIELIO_COMPILED_CONFIG
    auto defaults = settings;
    defaults.ssid = WIFI_SSID; defaults.password = WIFI_PASSWORD; defaults.host = SK_HOST;
    defaults.ca = SK_CA_CERT; defaults.token = SK_AUTH_TOKEN; defaults.port = SK_PORT; defaults.tls = SK_USE_TLS;
    defaults.ntp = SK_NTP_SERVER; defaults.ntpFallback = SK_NTP_FALLBACK;
    if (defaults.ssid.compare(0,5,"YOUR_") && !kielio::validateSettings(defaults)) settings = std::move(defaults);
#endif
    if (!kielio::storeSettings(settings)) halt("Ersteinstellungen konnten nicht gespeichert werden");
  }
  setupMode = (esp_reset_reason() == ESP_RST_SW && setupBootMagic[0] == SETUP_MAGIC && setupBootMagic[1] == ~SETUP_MAGIC) ||
              kielio::validateSettings(settings) != nullptr || (SK_USE_TLS && !settings.tls);
  setupBootMagic[0] = setupBootMagic[1] = 0;
  signalKTls = settings.tls;
  Serial.printf("Kielio: Einstellungen %s, Modus %s\n", stored ? "aus NVS" : "neu angelegt", setupMode ? "Einrichtung" : "Bordbetrieb");
  Serial.printf("Kielio Geraet: %s\n",settings.clientId.c_str());

  // WLAN vor dem RGB-LCD starten: die PHY-Kalibrierung kann NVS schreiben.
  // Bei abgeschaltetem Flash/PSRAM-Cache kann der RGB-Bounce-Buffer nicht lesen.
  // Zugangsdaten bleiben im RAM, damit auch Reconnects kein NVS schreiben.
  WiFi.persistent(false);
  WiFi.mode(setupMode ? WIFI_AP : WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  if (setupMode) setupPortalBegin(settings);
  else WiFi.begin(settings.ssid.c_str(), settings.password.c_str());

  board = new Board();
  if (!board || !board->init()) halt("Board init fehlgeschlagen");
  const auto rotation  = ESP_LV_ADAPTER_ROTATE_0;
  const auto tear_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_DEFAULT_RGB;
  LCD *lcd = board->getLCD();
  if (!lcd) halt("LCD fehlt");
  if (lcd->getBus()->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
    if (!lcd->configFrameBufferNumber(esp_lv_adapter_get_required_frame_buffer_count(tear_mode, rotation)))
      halt("RGB-Bildpuffer-Konfiguration fehlgeschlagen");
    if (!static_cast<BusRGB *>(lcd->getBus())->configRGB_BounceBufferSize(ESP_PANEL_BOARD_LCD_RGB_BOUNCE_BUF_SIZE))
      halt("RGB-Bounce-Puffer-Konfiguration fehlgeschlagen");
    Serial.printf("RGB: Bounce-Puffer %u Zeilen, Pixeltakt %u Hz\n",
                  ESP_PANEL_BOARD_LCD_RGB_BOUNCE_BUF_SIZE / lcd->getFrameWidth(),
                  ESP_PANEL_BOARD_LCD_RGB_CLK_HZ);
  }
  if (!board->begin()) halt("Board begin fehlgeschlagen");

  esp_lv_adapter_config_t cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG();
  cfg.task_stack_size = 12 * 1024;
  cfg.task_priority   = 2;
  cfg.task_core_id    = ARDUINO_RUNNING_CORE;
  ESP_ERROR_CHECK(esp_lv_adapter_init(&cfg));

  esp_lv_adapter_display_config_t dcfg =
      ESP_LV_ADAPTER_DISPLAY_RGB_DEFAULT_CONFIG(lcd, lcd->getFrameWidth(), lcd->getFrameHeight(), rotation);
  dcfg.profile.use_psram = true;
  lv_display_t *disp = esp_lv_adapter_register_display(&dcfg);
  if (!disp) halt("Display-Registrierung fehlgeschlagen");
  if (board->getTouch()) {
    esp_lv_adapter_touch_config_t tcfg = ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(disp, board->getTouch());
    if (!esp_lv_adapter_register_touch(&tcfg)) Serial.println("Touch nicht verfuegbar");
  }
  ESP_ERROR_CHECK(esp_lv_adapter_start());

  ESP_ERROR_CHECK(esp_lv_adapter_lock(-1));
  uiSetLanguage(settings.language == "en" ? UI_EN : UI_DE);
  if (setupMode) uiBuildSetup(setupPortalSsid(), settings.setupPassword.c_str());
  else uiBuild();
  esp_lv_adapter_unlock();
  Serial.println("Oberflaeche bereit (800x480)");
  Serial.printf("RGB: Wiederherstellung nur bei Bedarf, DMA-Startresets %u\n", bord_rgb_dma_reset_count());

  if (!setupMode) {
    configTzTime(TZ_STRING, settings.ntp.empty() ? settings.host.c_str() : settings.ntp.c_str(), settings.ntpFallback.c_str());
    if (!settings.token.empty()) authorization = String("Bearer ") + settings.token.c_str();
    Serial.printf("Signal K: %s://%s:%u, Token %s\n", settings.tls ? "https/wss" : "http/ws", settings.host.c_str(), (unsigned)settings.port, settings.token.empty() ? "fehlt" : "gespeichert");
  }
}

void loop() {
  if (setupRequested) restartDevice(true);
  if (restartRequested) restartDevice();
  if (languageRequested >= 0) {
    UiLanguage language = (UiLanguage)languageRequested; languageRequested = -1;
    settings.language = language == UI_EN ? "en" : "de";
    if (setupMode) {
      // Not stored yet: the setup form sends the language with the other settings.
      ESP_ERROR_CHECK(esp_lv_adapter_lock(-1));
      uiSetLanguage(language); uiBuildSetup(setupPortalSsid(), settings.setupPassword.c_str());
      esp_lv_adapter_unlock();
    } else saveAndRestart();  // NVS writes need the RGB panel stopped first.
  }
  static String serialCommand;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n') {
      serialCommand.trim();
      if (serialCommand == "setup") restartDevice(true);
      if (serialCommand == "reboot") restartDevice();
      if (serialCommand == "pair" && !setupMode) {
        settings.token.clear(); settings.pendingPath.clear(); settings.enrollment = kielio::Enrollment::Requested; saveAndRestart();
      }
      serialCommand = "";
    } else if (serialCommand.length() < 24) serialCommand += ch;
  }
  if (setupMode) { if (setupPortalLoop()) saveAndRestart(); delay(5); return; }
  static int lastWifiStatus = -1;
  static uint32_t lastWifiRetry = 0;
  static uint32_t lastRgbCheck = 0;
  static uint32_t lastRgbResets = 0;
  if (millis() - lastRgbCheck >= 10000) {
    lastRgbCheck = millis();
    uint32_t resets = bord_rgb_dma_reset_count();
    if (resets != lastRgbResets) {
      Serial.printf("RGB DMA-Resets: %u (+%u)\n", resets, resets - lastRgbResets);
      lastRgbResets = resets;
    }
  }
  int wifiStatus = WiFi.status();
  if (wifiStatus != lastWifiStatus) {
    lastWifiStatus = wifiStatus;
    if (wifiStatus == WL_CONNECTED) {
      tidePollDue = true;
      Serial.printf("WLAN verbunden: IP %s, Signal %d dBm, freier Heap %u Bytes\n",
                    WiFi.localIP().toString().c_str(), WiFi.RSSI(), ESP.getFreeHeap());
    } else {
      if (wsStarted) ws.disconnect();
      wsConnected = false;
      Serial.printf("WLAN Status: %d\n", wifiStatus);
    }
  }
  if (wifiStatus == WL_CONNECTED) {
    lastWifiRetry = millis();
    if (settings.enrollment == kielio::Enrollment::Requested || settings.enrollment == kielio::Enrollment::Pending) {
      static uint32_t lastEnrollmentAttempt = 0;
      static uint32_t enrollmentInterval = 0;
      if (millis() - lastEnrollmentAttempt >= enrollmentInterval) {
        lastEnrollmentAttempt = millis();
        auto result = runDeviceEnrollment(settings);
        if (result == EnrollmentResult::Changed || result == EnrollmentResult::Denied) saveAndRestart();
        enrollmentInterval = (result == EnrollmentResult::Waiting) ? 3000 : 15000;
        linkState = result == EnrollmentResult::ClockMissing ? LINK_WAIT_TIME : (result == EnrollmentResult::TrustError ? LINK_TLS_ERROR : LINK_PAIRING);
      }
      delay(5); return;
    }
    if (settings.enrollment == kielio::Enrollment::Denied) { linkState = LINK_PAIR_DENIED; delay(5); return; }
    auto issue = kielio::checkConnection(settings.tls, settings.host.c_str(), settings.ca.c_str(), settings.token.c_str(), time(nullptr));
    if (issue != kielio::ConnectionIssue::None) {
      if (wsStarted && wsConnected) ws.disconnect();
      linkState = issue == kielio::ConnectionIssue::ClockMissing ? LINK_WAIT_TIME : LINK_SECURITY_CONFIG;
      static int lastIssue = -1;
      if (lastIssue != (int)issue) {
        Serial.printf("Signal K gesperrt: Konfiguration/Zeit pruefen (Grund %d)\n", (int)issue);
        lastIssue = (int)issue;
      }
    } else {
      if (!wsStarted) startWebSocket();
      uint32_t pollPeriod = (authFailed || tlsFailed) ? 30000UL : TIDE_POLL_SECONDS * 1000UL;
      if (tidePollDue || millis() - lastTidePoll >= pollPeriod) {
        // Use only one TLS session at a time: the RGB display also needs internal
        // DMA memory. Disconnect frees the WebSocket TLS client before HTTPS.
        ws.disconnect(); wsConnected = false;
        linkState = LINK_SYNCING;
        tidePollDue = false; lastTidePoll = millis();
        int code = pollTide();
        authFailed = code == 401 || code == 403;
        tlsFailed = settings.tls && code < 0;
        ws.setReconnectInterval(500);
      }
      if (!authFailed && !tlsFailed) ws.loop();
      linkState = authFailed ? LINK_AUTH_FAILED : (tlsFailed ? LINK_TLS_ERROR : (wsConnected ? LINK_OK : LINK_NO_SIGNALK));
    }
  } else if (millis() - lastWifiRetry >= 15000) {
    // AutoReconnect retries only certain failure reasons; also recover from a
    // failed initial association without waiting for a manual reset.
    lastWifiRetry = millis();
    Serial.println("WLAN: erneuter Verbindungsversuch");
    WiFi.reconnect();
  }
  if (wifiStatus != WL_CONNECTED) linkState = LINK_NO_WIFI;
  delay(5);
}
