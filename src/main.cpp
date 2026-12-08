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
#include "secrets.h"
#if __has_include("signalk_security.h")
#include "signalk_security.h"
#endif
#ifndef SK_AUTH_TOKEN
#define SK_AUTH_TOKEN ""
#endif
#ifndef SK_CA_CERT
#define SK_CA_CERT ""
#endif
#include "connection_policy.h"
#include "data.h"
#include "signalk.h"
#include "ui.h"

static_assert(std::is_same<WEBSOCKETS_NETWORK_SSL_CLASS, KielioSecureClient>::value,
              "WebSockets must use the date-verifying Kielio TLS client");

using namespace esp_panel::drivers;
using namespace esp_panel::board;

BoatData data;
volatile LinkState linkState = LINK_NO_WIFI;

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
      Serial.printf("Signal K verbunden (%s), freier Heap %u Bytes\n", SK_USE_TLS ? "TLS, Token" : "HTTP, anonym", ESP.getFreeHeap());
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
#if SK_USE_TLS
  KielioSecureClient client;
  client.setCACert(SK_CA_CERT);
  client.setHandshakeTimeout(5);
#else
  NetworkClient client;
#endif
  String url = String(SK_USE_TLS ? "https://" : "http://") + SK_HOST + ":" + SK_PORT + "/signalk/v1/api/vessels/self/environment/tide";
  http.setConnectTimeout(5000);
  http.setTimeout(3000);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(client, url)) return -1;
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
#if SK_USE_TLS
    if (code < 0) {
      char error[128] = {}; int tlsCode = client.lastError(error, sizeof error);
      Serial.printf("TLS-Verbindung fehlgeschlagen: %d %s\n", tlsCode, error);
    }
#endif
  }
  http.end();
  client.stop();
  return code;
}

static void startWebSocket() {
#if SK_USE_TLS
  ws.beginSslWithCA(SK_HOST, SK_PORT, "/signalk/v1/stream?subscribe=none", SK_CA_CERT);
#else
  ws.begin(SK_HOST, SK_PORT, "/signalk/v1/stream?subscribe=none");
#endif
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

  // WLAN vor dem RGB-LCD starten: die PHY-Kalibrierung kann NVS schreiben.
  // Bei abgeschaltetem Flash/PSRAM-Cache kann der RGB-Bounce-Buffer nicht lesen.
  // Zugangsdaten bleiben im RAM, damit auch Reconnects kein NVS schreiben.
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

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
  uiBuild();
  esp_lv_adapter_unlock();
  Serial.println("Oberflaeche bereit (800x480)");
  Serial.printf("RGB: Wiederherstellung nur bei Bedarf, DMA-Startresets %u\n", bord_rgb_dma_reset_count());

  configTzTime(TZ_STRING, SK_NTP_SERVER, SK_NTP_FALLBACK);
  if (*SK_AUTH_TOKEN) authorization = String("Bearer ") + SK_AUTH_TOKEN;
  Serial.printf("Signal K: %s://%s:%u, Token %s\n", SK_USE_TLS ? "https/wss" : "http/ws", SK_HOST, (unsigned)SK_PORT, *SK_AUTH_TOKEN ? "konfiguriert" : "fehlt");
}

void loop() {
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
    auto issue = kielio::checkConnection(SK_USE_TLS, SK_HOST, SK_CA_CERT, SK_AUTH_TOKEN, time(nullptr));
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
        tlsFailed = SK_USE_TLS && code < 0;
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
