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
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <esp_display_panel.hpp>
#include <lvgl.h>
#include "esp_panel_board_custom_conf.h"

#include "esp_lv_adapter_arduino.h"
#include "esp_rgb_panel_override.h"
#include "config.h"
#include "secrets.h"
#include "data.h"
#include "signalk.h"
#include "ui.h"

using namespace esp_panel::drivers;
using namespace esp_panel::board;

BoatData data;
volatile LinkState linkState = LINK_NO_WIFI;

static Board *board = nullptr;
static WebSocketsClient ws;
static volatile bool wsConnected = false;
static uint32_t lastTidePoll = 0;
static bool tidePollDue = true;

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
      wsConnected = true; tidePollDue = true;
      Serial.println("Signal K verbunden");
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
static void pollTide() {
  HTTPClient http;
  String url = String("http://") + SK_HOST + ":" + SK_PORT + "/signalk/v1/api/vessels/self/environment/tide";
  http.setTimeout(3000);
  if (!http.begin(url)) return;
  int code = http.GET();
  if (code == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, http.getStream()) && esp_lv_adapter_lock(-1) == ESP_OK) {
      applyTideRest(doc);
      esp_lv_adapter_unlock();
    }
  } else {
    Serial.printf("Tide REST: HTTP %d (401 = Signal K Security: 'Allow Readonly Access' aktivieren)\n", code);
  }
  http.end();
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

  configTzTime(TZ_STRING, "pool.ntp.org");   // Zeitzone; NTP nur falls Internet

  ws.begin(SK_HOST, SK_PORT, "/signalk/v1/stream?subscribe=none");
  ws.onEvent(onWsEvent);
  ws.setReconnectInterval(5000);
  ws.enableHeartbeat(15000, 3000, 2);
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
      Serial.printf("WLAN verbunden: IP %s, Signal %d dBm, freier Heap %u Bytes\n",
                    WiFi.localIP().toString().c_str(), WiFi.RSSI(), ESP.getFreeHeap());
    } else {
      Serial.printf("WLAN Status: %d\n", wifiStatus);
    }
  }
  if (wifiStatus == WL_CONNECTED) {
    lastWifiRetry = millis();
    ws.loop();
  } else if (millis() - lastWifiRetry >= 15000) {
    // AutoReconnect retries only certain failure reasons; also recover from a
    // failed initial association without waiting for a manual reset.
    lastWifiRetry = millis();
    Serial.println("WLAN: erneuter Verbindungsversuch");
    WiFi.reconnect();
  }
  linkState = (wifiStatus != WL_CONNECTED) ? LINK_NO_WIFI : (wsConnected ? LINK_OK : LINK_NO_SIGNALK);
  if (linkState == LINK_OK && (tidePollDue || millis() - lastTidePoll > TIDE_POLL_SECONDS * 1000UL)) {
    tidePollDue = false;
    lastTidePoll = millis();
    pollTide();
  }
  delay(5);
}
