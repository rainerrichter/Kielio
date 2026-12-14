// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
// Rendert die Kielio-Oberflaeche auf dem PC in PNG-Dateien.
// Benutzt unveraendert src/ui.cpp und src/signalk.cpp; die Beispieldaten
// laufen als echte Signal-K-Delta-Nachricht durch den Parser.
#include <lvgl.h>
#include <ArduinoJson.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <cassert>
#include <cmath>
#include "data.h"
#include "signalk.h"
#include "ui.h"

BoatData data;
volatile LinkState linkState = LINK_OK;
bool signalKTls = SK_USE_TLS;
static bool setupRequested = false;
void uiRequestSetup() { setupRequested = true; }
void uiRequestRestart() {}
static int languageRequest = -1;
void uiRequestLanguage(UiLanguage language) { languageRequest = language; }
// Second run with "en": English labels, fewer screenshots (suffix _en).
static bool EN = false;
static const char *S(const char *de, const char *en) { return EN ? en : de; }
static uint32_t fakeMs = 100000;          // simulierte millis()
uint32_t millis() { return fakeMs; }
static bool backlightOn = true;
void uiSetBacklight(bool on) { backlightOn = on; }
static lv_indev_data_t touchData;
static void touchRead(lv_indev_t *, lv_indev_data_t *out) { *out = touchData; }
static void touch(lv_indev_t *indev, int x, int y, bool down, uint32_t elapsed = 30) {
  fakeMs += elapsed;
  touchData.point = { x, y };
  touchData.state = down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  lv_indev_read(indev);
  lv_timer_handler();
}
static void swipe(lv_indev_t *indev, bool left, uint32_t stepMs = 30) {
  int x = left ? 650 : 150;
  touch(indev, x, 240, true);
  for (int i = 1; i <= 10; ++i) touch(indev, x + (left ? -1 : 1) * i * 40, 240, true, stepMs);
  touch(indev, left ? 250 : 550, 240, false);
}
static void tap(lv_indev_t *indev) {
  touch(indev, 400, 240, true); touch(indev, 400, 240, false, 80);
}
static lv_obj_t *findText(lv_obj_t *obj, const char *text) {
  if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return nullptr;
  if (lv_obj_check_type(obj, &lv_label_class) && !strcmp(lv_label_get_text(obj), text)) return obj;
  for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
    if (lv_obj_t *found = findText(lv_obj_get_child(obj, i), text)) return found;
  }
  return nullptr;
}

static const int W = 800, H = 480;
static uint16_t fb[W * H];

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
  const uint16_t *src = (const uint16_t *)px;
  for (int y = a->y1; y <= a->y2; y++)
    for (int x = a->x1; x <= a->x2; x++) fb[y * W + x] = *src++;
  lv_display_flush_ready(d);
}

static void savePpm(const char *path) {      // P6, wird per Python zu PNG
  std::string name(path);
  if (EN) {
    static const char *const english[] = { "tag", "nacht", "batterien", "motoren", "tanks", "overview", "setup" };
    size_t start = name.rfind("/preview_") + 9;
    std::string shot = name.substr(start, name.size() - 4 - start);
    bool keep = false;
    for (const char *wanted : english) keep |= shot == wanted;
    if (!keep) return;
    name.insert(name.size() - 4, "_en"); path = name.c_str();
  }
  FILE *f = fopen(path, "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  for (int i = 0; i < W * H; i++) {
    uint16_t c = fb[i];
    unsigned char rgb[3] = { (unsigned char)(((c >> 11) & 0x1F) * 255 / 31),
                             (unsigned char)(((c >> 5) & 0x3F) * 255 / 63),
                             (unsigned char)((c & 0x1F) * 255 / 31) };
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
  printf("geschrieben: %s\n", path);
}

static std::string iso(time_t t) {
  char b[32]; struct tm g; gmtime_r(&t, &g);
  strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%S.000Z", &g);
  return b;
}

static void render() {
  uiRefresh();
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(nullptr);
}

int main(int argc, char **argv) {
  setvbuf(stdout,nullptr,_IONBF,0);
  const char *out = argc > 1 ? argv[1] : ".";
  for (int i = 2; i < argc; ++i) if (std::string(argv[i]) == "en") EN = true;
  uiSetLanguage(EN ? UI_EN : UI_DE);
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return fakeMs; });
  lv_display_t *d = lv_display_create(W, H);
  alignas(LV_DRAW_BUF_ALIGN) static uint16_t buf[W * H];
  lv_display_set_buffers(d, buf, nullptr, sizeof buf, LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(d, flush);

  if (argc > 2 && std::string(argv[2]) == "setup") {
    uiBuildSetup("Kielio-Setup-DEMO","ExamplePass-1234");
    lv_obj_invalidate(lv_screen_active()); lv_refr_now(nullptr);
    savePpm((std::string(out)+"/preview_setup.ppm").c_str());
    assert(findText(lv_screen_active(), S("Kielio einrichten", "Set up Kielio")));
    // Rebuilding for a language change replaces the previous screen.
    uiSetLanguage(EN ? UI_DE : UI_EN); uiBuildSetup("Kielio-Setup-DEMO","ExamplePass-1234");
    assert(findText(lv_screen_active(), S("Set up Kielio", "Kielio einrichten")));
    assert(!findText(lv_screen_active(), S("Kielio einrichten", "Set up Kielio")));
    return 0;
  }

  uiBuild();
  lv_indev_t *indev = lv_indev_create();
  lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(indev, touchRead);
  lv_indev_set_display(indev, d);

  // 1) Startzustand: noch keine Daten, keine Verbindung
  linkState = LINK_NO_SIGNALK;
  render(); savePpm((std::string(out) + "/preview_start.ppm").c_str());
  uiSetPage(UI_TANKS); render(); savePpm((std::string(out) + "/preview_tanks_start.ppm").c_str());
  assert(findText(lv_screen_active(), S("Keine Tankdaten", "No tank data")));
  assert(findText(lv_screen_active(), S("Fuellstand unbekannt", "Level unknown")));
  uiSetPage(UI_OVERVIEW); render(); savePpm((std::string(out) + "/preview_overview_start.ppm").c_str());
  assert(findText(lv_screen_active(), "AWA --")); assert(findText(lv_screen_active(), "COG --"));
  assert(findText(lv_screen_active(), S("Kein Motor erkannt", "No engine detected")));
  uiSetPage(UI_NAVIGATION);

  // 2) Beispieldaten als Signal-K-Delta (SI-Einheiten wie im Signal K Standard)
  time_t now = time(nullptr);
  std::string delta = std::string(R"({"context":"vessels.self","updates":[{"values":[)")
    + R"({"path":"environment.tide.timeHigh","value":")" + iso(now + 2 * 3600 + 14 * 60) + R"("},)"
    + R"({"path":"environment.tide.timeLow","value":")"  + iso(now + 8 * 3600 + 27 * 60) + R"("},)"
    + R"({"path":"environment.tide.heightHigh","value":3.42},)"
    + R"({"path":"environment.tide.heightLow","value":0.31},)"
    + R"({"path":"environment.tide.heightNow","value":2.08},)"
    + R"({"path":"environment.tide.stationName","value":"Cuxhaven"},)"
    + R"({"path":"environment.depth.belowTransducer","value":6.4},)"
    + R"({"path":"navigation.speedOverGround","value":2.83},)"
    + R"({"path":"navigation.speedThroughWater","value":3.05},)"
    + R"({"path":"navigation.courseOverGroundTrue","value":4.276},)"
    + R"({"path":"environment.wind.speedApparent","value":7.2},)"
    + R"({"path":"environment.wind.angleApparent","value":-0.785},)"
    + R"({"path":"environment.wind.speedTrue","value":5.5},)"
    + R"({"path":"environment.wind.angleTrueWater","value":-1.22},)"
    + R"({"path":"environment.outside.pressure","value":101320},)"
    + R"({"path":"environment.water.temperature","value":281.75},)"
    + R"({"path":"navigation.position","value":{"latitude":53.8721,"longitude":8.7065}})"
    + "]}]}";
  JsonDocument doc;
  if (deserializeJson(doc, delta)) { fprintf(stderr, "JSON-Fehler\n"); return 1; }
  JsonArray values = doc["updates"][0]["values"].as<JsonArray>();
  auto number = [&](const std::string &path, double value) {
    JsonObject v = values.add<JsonObject>(); v["path"] = path; v["value"] = value;
  };
  auto text = [&](const std::string &path, const char *value) {
    JsonObject v = values.add<JsonObject>(); v["path"] = path; v["value"] = value;
  };
  const char *ids[] = { "service", "starter", "bow" };
  const char *names[] = { "Verbraucher", "Starter", "Bugstrahl" };
  for (int i = 0; i < 3; ++i) {
    std::string prefix = std::string("electrical.batteries.") + ids[i];
    text(prefix + ".name", names[i]); number(prefix + ".voltage", i == 1 ? 14.15 : 12.65);
    number(prefix + ".current", i == 1 ? -0.8 : 6.4);
    number(prefix + ".capacity.stateOfCharge", i == 1 ? 0.99 : 0.78);
    number(prefix + ".temperature", 296.15); number(prefix + ".capacity.timeRemaining", 46800);
  }
  for (int i = 0; i < 2; ++i) {
    std::string prefix = i == 0 ? "propulsion.port" : "propulsion.starboard";
    text(prefix + ".label", i == 0 ? "Motor BB" : "Motor StB"); text(prefix + ".state", "started");
    number(prefix + ".revolutions", 2200.0 / 60); number(prefix + ".coolantTemperature", 355.15);
    number(prefix + ".temperature", 357.15); number(prefix + ".oilPressure", 280000);
    number(prefix + ".alternatorVoltage", 14.2); number(prefix + ".runTime", 1234.5 * 3600);
  }
  const char *tankTypes[] = { "fuel", "freshWater", "blackWater" };
  const char *tankNames[] = { "Diesel", "Trinkwasser", "Faekalientank" };
  const double tankLevels[] = { 0.71, 0.38, 0.64 };
  const double tankCapacities[] = { 0.150, 0.240, 0.060 };
  for (int i = 0; i < 3; ++i) {
    std::string prefix = std::string("tanks.") + tankTypes[i] + ".0";
    text(prefix + ".name", tankNames[i]); number(prefix + ".currentLevel", tankLevels[i]);
    number(prefix + ".capacity", tankCapacities[i]);
    number(prefix + ".currentVolume", tankCapacities[i] * tankLevels[i]);
  }
  int n = applyDelta(doc);
  printf("Delta: %d Werte uebernommen\n", n);
  linkState = LINK_OK;

  render(); savePpm((std::string(out) + "/preview_tag.ppm").c_str());

  uiSetNight(true);
  render(); savePpm((std::string(out) + "/preview_nacht.ppm").c_str());

  uiSetNight(false);
  uiSetPage(UI_BATTERIES); render(); savePpm((std::string(out) + "/preview_batterien.ppm").c_str());
  assert(findText(lv_screen_active(), "78 %"));
  assert(findText(lv_screen_active(), "-0.8 A"));
  assert(findText(lv_screen_active(), "23.0" "\xC2\xB0" "C"));
  uiSetNight(true); render(); savePpm((std::string(out) + "/preview_batterien_nacht.ppm").c_str());
  uiSetNight(false);
  uiSetPage(UI_ENGINES); render(); savePpm((std::string(out) + "/preview_motoren.ppm").c_str());
  assert(findText(lv_screen_active(), "2200")); assert(findText(lv_screen_active(), "2.8 bar"));
  assert(findText(lv_screen_active(), "1234.5 h"));
  uiSetNight(true); render(); savePpm((std::string(out) + "/preview_motoren_nacht.ppm").c_str());
  uiSetNight(false);
  uiSetPage(UI_TANKS); render(); savePpm((std::string(out) + "/preview_tanks.ppm").c_str());
  assert(findText(lv_screen_active(), "71 %")); assert(findText(lv_screen_active(), "38 %"));
  assert(findText(lv_screen_active(), "64 %")); assert(findText(lv_screen_active(), S("Schwarzwasser", "Black water")));
  assert(findText(lv_screen_active(), "106 l")); assert(findText(lv_screen_active(), S("Kapazitaet: 240 l", "Capacity: 240 l")));
  uiSetNight(true); render(); savePpm((std::string(out) + "/preview_tanks_nacht.ppm").c_str());
  uiSetNight(false);
  uiSetPage(UI_OVERVIEW); render(); savePpm((std::string(out) + "/preview_overview.ppm").c_str());
  assert(findText(lv_screen_active(), "5.5")); assert(findText(lv_screen_active(), "5.9"));
  assert(findText(lv_screen_active(), "10.7")); assert(findText(lv_screen_active(), "COG 245" "\xC2\xB0"));
  assert(findText(lv_screen_active(), S("AWA BB 045" "\xC2\xB0", "AWA Port 045" "\xC2\xB0")));
  assert(findText(lv_screen_active(), S("TWA BB 070" "\xC2\xB0", "TWA Port 070" "\xC2\xB0")));
  assert(findText(lv_screen_active(), "2200")); assert(findText(lv_screen_active(), "82.0" "\xC2\xB0" "C"));
  assert(findText(lv_screen_active(), "2.8 bar")); assert(findText(lv_screen_active(), "14.20 V"));
  assert(findText(lv_screen_active(), S("Motor: Motor BB", "Engine: Motor BB")));
  uiSetNight(true); render(); savePpm((std::string(out) + "/preview_overview_nacht.ppm").c_str());

  // Exercise actual LVGL touch processing, including slow drags and tap/hold separation.
  uiSetNight(false); uiSetPage(UI_NAVIGATION); render();
  swipe(indev, true); assert(uiGetPage() == UI_BATTERIES && !uiIsNight() && backlightOn);
  swipe(indev, true); assert(uiGetPage() == UI_ENGINES && !uiIsNight());
  swipe(indev, true); assert(uiGetPage() == UI_TANKS && !uiIsNight());
  swipe(indev, true); assert(uiGetPage() == UI_OVERVIEW && !uiIsNight());
  swipe(indev, true); assert(uiGetPage() == UI_NAVIGATION);
  swipe(indev, false); assert(uiGetPage() == UI_OVERVIEW);
  swipe(indev, false); assert(uiGetPage() == UI_TANKS);
  swipe(indev, false); assert(uiGetPage() == UI_ENGINES);
  tap(indev); assert(uiIsNight());
  swipe(indev, true, 80); assert(uiGetPage() == UI_TANKS && uiIsNight() && backlightOn);
  swipe(indev, true, 80); assert(uiGetPage() == UI_OVERVIEW && uiIsNight() && backlightOn);
  swipe(indev, true, 80); assert(uiGetPage() == UI_NAVIGATION && uiIsNight() && backlightOn);
  touch(indev, 400, 240, true);
  for (int i = 0; i < 8; ++i) touch(indev, 400, 240, true, 100);
  touch(indev, 400, 240, false);
  assert(!backlightOn); tap(indev); assert(backlightOn && uiIsNight());
  touch(indev, 400, 120, true); touch(indev, 400, 300, true); touch(indev, 400, 300, false);
  assert(uiGetPage() == UI_NAVIGATION && uiIsNight());
  touch(indev, 400, 240, true); touch(indev, 435, 240, true); touch(indev, 435, 240, false);
  assert(uiGetPage() == UI_NAVIGATION && uiIsNight());
  printf("Touch: Wischen, Umlauf, langsames Wischen, Tag/Nacht und Beleuchtung OK\n");

  // Capacity limits, exact instance matching and invalidated values.
  assert(!strcmp(data.batteries[0].id, "service") && !strcmp(data.engines[1].id, "starboard"));
  JsonDocument value;
  value.set(99.0); applyValue("electrical.batteries.extra.voltage", value.as<JsonVariantConst>());
  assert(data.batteries[2].voltage.v == 12.65);
  value.set(nullptr); applyValue("electrical.batteries.service.voltage", value.as<JsonVariantConst>());
  assert(!data.batteries[0].voltage.has);
  value.set(12.65); applyValue("electrical.batteries.service.voltage", value.as<JsonVariantConst>());
  assert(data.batteries[0].voltage.has);
  value.set(1.5); applyValue("electrical.batteries.service.capacity.stateOfCharge", value.as<JsonVariantConst>());
  assert(!data.batteries[0].stateOfCharge.has);
  value.set(0.78); applyValue("electrical.batteries.service.capacity.stateOfCharge", value.as<JsonVariantConst>());
  printf("Parser: Batterie-/Motorinstanzen, Kapazitaetsgrenzen und Nullwerte OK\n");

  // Tank categories must stay separate; malformed/extra instances cannot replace
  // the displayed tank. Invalid readings are unknown, including explicit nulls.
  BoatData savedData = data;
  assert(!strcmp(data.tanks[TANK_FUEL].id, "0"));
  assert(fabs(data.tanks[TANK_FRESH_WATER].capacity.v - 0.240) < 1e-9);
  value.set(0.9); applyValue("tanks.fuel.01.currentLevel", value.as<JsonVariantConst>());
  assert(data.tanks[TANK_FUEL].currentLevel.v == 0.71);
  for (const char *path : { "tanks.wasteWater.bad.unsupported", "tanks.wasteWater..currentLevel",
                           "tanks.wasteWater.bad.deep.currentLevel", "tanks.wasteWater.currentLevel",
                           "tanks.unknown.0.currentLevel" }) {
    applyValue(path, value.as<JsonVariantConst>());
    assert(!data.tanks[TANK_WASTE_WATER].id[0]);
  }
  std::string longPath = "tanks.wasteWater." + std::string(64, 'x') + ".currentLevel";
  applyValue(longPath.c_str(), value.as<JsonVariantConst>());
  assert(!data.tanks[TANK_WASTE_WATER].id[0]);
  value.set(0.23); applyValue("tanks.wasteWater.grey.currentLevel", value.as<JsonVariantConst>());
  assert(data.tanks[TANK_WASTE_WATER].currentLevel.v == 0.23);
  uiSetPage(UI_TANKS); render(); assert(findText(lv_screen_active(), S("Schwarzwasser", "Black water")));
  assert(!findText(lv_screen_active(), S("Grauwasser", "Grey water")));
  data.tanks[TANK_BLACK_WATER] = TankData{};
  render(); assert(findText(lv_screen_active(), S("Grauwasser", "Grey water"))); assert(findText(lv_screen_active(), "23 %"));
  data = savedData;
  for (double invalid : { -0.1, 1.01, INFINITY * 1.0, NAN * 1.0 }) {
    value.set(invalid); applyValue("tanks.fuel.0.currentLevel", value.as<JsonVariantConst>());
    assert(!data.tanks[TANK_FUEL].currentLevel.has);
  }
  value.set("broken"); applyValue("tanks.fuel.0.currentLevel", value.as<JsonVariantConst>());
  assert(!data.tanks[TANK_FUEL].currentLevel.has);
  value.set(nullptr); applyValue("tanks.fuel.0.currentVolume", value.as<JsonVariantConst>());
  assert(!data.tanks[TANK_FUEL].currentVolume.has);
  value.set(-1); applyValue("tanks.fuel.0.capacity", value.as<JsonVariantConst>());
  assert(!data.tanks[TANK_FUEL].capacity.has);
  render(); assert(findText(lv_screen_active(), S("Fuellstand unbekannt", "Level unknown")));
  for (double edge : { 0.0, 1.0 }) {
    value.set(edge); applyValue("tanks.fuel.0.currentLevel", value.as<JsonVariantConst>());
    assert(data.tanks[TANK_FUEL].currentLevel.has && data.tanks[TANK_FUEL].currentLevel.v == edge);
    render(); assert(findText(lv_screen_active(), edge == 0 ? "0 %" : "100 %"));
  }
  data = savedData;
  printf("Parser/UI: Tanktypen, Grau-/Schwarzwasser, Liter, Instanzgrenzen und ungueltige Werte OK\n");

  // Check the rendered dial: negative wind is port (left), positive starboard.
  auto cyanPixels = [&](int x1, int x2) {
    int count = 0;
    for (int y = 175; y < 215; ++y) for (int x = x1; x < x2; ++x) {
      uint16_t pixel = fb[y * W + x];
      if ((pixel & 31) > 20 && ((pixel >> 11) & 31) < 15 && ((pixel >> 5) & 63) > 30) ++count;
    }
    return count;
  };
  uiSetNight(false); uiSetPage(UI_OVERVIEW);
  data.twa.has = false; data.awa.set(-M_PI / 2); render();
  assert(cyanPixels(45, 105) > 40 && cyanPixels(232, 290) == 0);
  data.awa.set(M_PI / 2); render();
  assert(cyanPixels(45, 105) == 0 && cyanPixels(232, 290) > 40);
  value.set(nullptr); applyValue("environment.wind.angleApparent", value.as<JsonVariantConst>()); render();
  assert(findText(lv_screen_active(), "AWA --"));
  assert(cyanPixels(45, 105) == 0 && cyanPixels(232, 290) == 0);
  for (const char *path : { "navigation.speedThroughWater", "environment.wind.speedTrue", "environment.wind.angleTrueWater" }) {
    value.set(nullptr); applyValue(path, value.as<JsonVariantConst>());
  }
  assert(!data.stw.has && !data.tws.has && !data.twa.has);
  render(); savePpm((std::string(out) + "/preview_overview_partial.ppm").c_str());
  assert(findText(lv_screen_active(), "TWA --"));
  for (double invalid : { INFINITY * 1.0, NAN * 1.0, -0.1 }) {
    value.set(invalid); applyValue("navigation.speedThroughWater", value.as<JsonVariantConst>());
    applyValue("environment.wind.speedTrue", value.as<JsonVariantConst>());
    assert(!data.stw.has && !data.tws.has);
  }
  value.set(4.0); applyValue("environment.wind.angleTrueWater", value.as<JsonVariantConst>());
  assert(!data.twa.has);
  value.set(0); applyValue("navigation.speedThroughWater", value.as<JsonVariantConst>());
  applyValue("environment.wind.speedTrue", value.as<JsonVariantConst>());
  assert(data.stw.has && data.tws.has && data.stw.v == 0 && data.tws.v == 0);
  data.engines[0].alternatorVoltage.has = false; render();
  assert(!findText(lv_screen_active(), "14.20 V"));  // No fallback to a different engine or battery.
  data = savedData;
  printf("Uebersicht: Windseiten, fehlende/ungueltige Werte, Null und Motorzuordnung OK\n");

  // 3) Tiefe/Wind seit 30 s nicht mehr aktualisiert -> ausgegraut
  uiSetNight(false);
  uiSetPage(UI_NAVIGATION);
  fakeMs += 30000;
  data.tideHeightNow.ms = fakeMs;
  data.sog.ms = data.cog.ms = data.pressure.ms = data.wtemp.ms = data.lat.ms = fakeMs;
  render(); savePpm((std::string(out) + "/preview_veraltet.ppm").c_str());
  uiSetPage(UI_BATTERIES); render();
  assert(lv_obj_get_style_text_opa(findText(lv_screen_active(), "78 %"), LV_PART_MAIN) == LV_OPA_40);
  uiSetPage(UI_ENGINES); render();
  assert(lv_obj_get_style_text_opa(findText(lv_screen_active(), "2200"), LV_PART_MAIN) == LV_OPA_40);
  uiSetPage(UI_TANKS); render(); savePpm((std::string(out) + "/preview_tanks_veraltet.ppm").c_str());
  assert(lv_obj_get_style_text_opa(findText(lv_screen_active(), "71 %"), LV_PART_MAIN) == LV_OPA_40);
  assert(findText(lv_screen_active(), S("Fuellstand veraltet", "Level stale")));
  uiSetPage(UI_OVERVIEW); render(); savePpm((std::string(out) + "/preview_overview_veraltet.ppm").c_str());
  assert(findText(lv_screen_active(), S("WIND VERALTET", "WIND STALE")));
  assert(lv_obj_get_style_text_opa(findText(lv_screen_active(), "10.7"), LV_PART_MAIN) == LV_OPA_40);
  for (const auto &status : { std::pair<LinkState, const char *>{LINK_SECURITY_CONFIG, S("Konfig pruefen", "Check config")},
      {LINK_WAIT_TIME, S("Uhrzeit fehlt", "No time")}, {LINK_AUTH_FAILED, S("Zugriff abgelehnt", "Access denied")},
      {LINK_TLS_ERROR, "TLS/Server ?"}, {LINK_SYNCING, S("Datenabgleich", "Syncing")} }) {
    linkState = status.first; uiRefresh();
    assert(findText(lv_screen_active(), status.second));
  }
  linkState = LINK_OK; uiRefresh();
  assert(findText(lv_screen_active(), LV_SYMBOL_WIFI " Signal K " SK_TLS_STATUS));
  touch(indev,770,463,true); touch(indev,770,463,false);
  assert(findText(lv_screen_active(), S("Kielio einrichten?", "Set up Kielio?")));
  render();
  // The language button names the other language and asks the app to switch.
  lv_area_t languageArea; lv_obj_get_coords(lv_obj_get_parent(findText(lv_screen_active(),S("English","Deutsch"))),&languageArea);
  int languageX=(languageArea.x1+languageArea.x2)/2,languageY=(languageArea.y1+languageArea.y2)/2;
  touch(indev,languageX,languageY,true); touch(indev,languageX,languageY,false);
  assert(languageRequest == (EN ? UI_DE : UI_EN));
  lv_area_t confirmArea; lv_obj_get_coords(lv_obj_get_parent(findText(lv_screen_active(),S("Einrichten","Set up"))),&confirmArea);
  int confirmX=(confirmArea.x1+confirmArea.x2)/2,confirmY=(confirmArea.y1+confirmArea.y2)/2;
  touch(indev,confirmX,confirmY,true); touch(indev,confirmX,confirmY,false);
  assert(setupRequested);
  lv_mem_monitor_t memory; lv_mem_monitor(&memory);
  printf("LVGL-Speicher: %u Bytes maximal belegt, %u Bytes frei\n", (unsigned)memory.max_used, (unsigned)memory.free_size);
  return 0;
}
