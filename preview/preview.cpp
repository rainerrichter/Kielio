// Rendert die BordDisplay-Oberflaeche auf dem PC in PNG-Dateien.
// Benutzt unveraendert src/ui.cpp und src/signalk.cpp; die Beispieldaten
// laufen als echte Signal-K-Delta-Nachricht durch den Parser.
#include <lvgl.h>
#include <ArduinoJson.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "data.h"
#include "signalk.h"
#include "ui.h"

BoatData data;
volatile LinkState linkState = LINK_OK;
static uint32_t fakeMs = 100000;          // simulierte millis()
uint32_t millis() { return fakeMs; }
void uiSetBacklight(bool) {}

static const int W = 800, H = 480;
static uint16_t fb[W * H];

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
  const uint16_t *src = (const uint16_t *)px;
  for (int y = a->y1; y <= a->y2; y++)
    for (int x = a->x1; x <= a->x2; x++) fb[y * W + x] = *src++;
  lv_display_flush_ready(d);
}

static void savePpm(const char *path) {      // P6, wird per Python zu PNG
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
  const char *out = argc > 1 ? argv[1] : ".";
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return fakeMs; });
  lv_display_t *d = lv_display_create(W, H);
  static uint16_t buf[W * H];
  lv_display_set_buffers(d, buf, nullptr, sizeof buf, LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(d, flush);

  uiBuild();

  // 1) Startzustand: noch keine Daten, keine Verbindung
  linkState = LINK_NO_SIGNALK;
  render(); savePpm((std::string(out) + "/preview_start.ppm").c_str());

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
    + R"({"path":"navigation.courseOverGroundTrue","value":4.276},)"
    + R"({"path":"environment.wind.speedApparent","value":7.2},)"
    + R"({"path":"environment.wind.angleApparent","value":-0.785},)"
    + R"({"path":"environment.outside.pressure","value":101320},)"
    + R"({"path":"environment.water.temperature","value":281.75},)"
    + R"({"path":"navigation.position","value":{"latitude":53.8721,"longitude":8.7065}})"
    + "]}]}";
  JsonDocument doc;
  if (deserializeJson(doc, delta)) { fprintf(stderr, "JSON-Fehler\n"); return 1; }
  int n = applyDelta(doc);
  printf("Delta: %d Werte uebernommen\n", n);
  linkState = LINK_OK;

  render(); savePpm((std::string(out) + "/preview_tag.ppm").c_str());

  uiSetNight(true);
  render(); savePpm((std::string(out) + "/preview_nacht.ppm").c_str());

  // 3) Tiefe/Wind seit 30 s nicht mehr aktualisiert -> ausgegraut
  uiSetNight(false);
  fakeMs += 30000;
  data.tideHeightNow.ms = fakeMs;
  data.sog.ms = data.cog.ms = data.pressure.ms = data.wtemp.ms = data.lat.ms = fakeMs;
  render(); savePpm((std::string(out) + "/preview_veraltet.ppm").c_str());
  return 0;
}
