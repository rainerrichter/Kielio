// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#include "ui.h"
#include "data.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define F_XS (&lv_font_montserrat_14)
#define F_S (&lv_font_montserrat_20)
#define F_M (&lv_font_montserrat_32)
#define F_L (&lv_font_montserrat_48)
#define DEG "\xC2\xB0"

struct Theme { uint32_t bg, fg, dim, acc, border; };
static const Theme DAY   = { 0x000000, 0xE8E8E8, 0x8A8A8A, 0x4FC3F7, 0x303030 };
static const Theme NIGHT = { 0x000000, 0xC62828, 0x6A1515, 0xE53935, 0x2A0000 };
static bool nightMode = false;
static UiLanguage language = UI_DE;
// Labels use ASCII only (the fonts have no umlauts), German first, English second.
static const char *tr(const char *de, const char *en) { return language == UI_EN ? en : de; }
static const char *portSide() { return tr("BB", "Port"); }
static const char *starboardSide() { return tr("StB", "Stbd"); }
static bool backlightOff = false;
static UiPage currentPage = UI_NAVIGATION;
static lv_obj_t *pages[UI_PAGE_COUNT];
static constexpr size_t MAX_TILES = 24;
static lv_obj_t *tiles[MAX_TILES]; static size_t nTiles = 0;
static lv_obj_t *fgL[128]; static size_t nFg = 0;
static lv_obj_t *dimL[128]; static size_t nDim = 0;
static lv_obj_t *lClock, *lPos, *lStatus, *lPage, *lHint;
static lv_obj_t *lStation, *lHwTime, *lHwHeight, *lNwTime, *lNwHeight, *lTrend, *lNowHeight;
static lv_obj_t *lDepth, *lSog, *lCog, *lAws, *lAwa, *lPress, *lWtemp;
struct BatteryWidgets { lv_obj_t *tile, *name, *soc, *bar, *voltage, *current, *temperature, *remaining; };
struct EngineWidgets { lv_obj_t *tile, *name, *state, *rpm, *coolant, *temperature, *oil, *voltage, *hours; };
struct TankWidgets { lv_obj_t *tile, *name, *kind, *level, *bar, *status, *volume, *capacity; };
static BatteryWidgets batteries[MAX_BATTERIES];
static EngineWidgets engines[MAX_ENGINES];
static TankWidgets tanks[3];
struct OverviewWidgets {
  lv_obj_t *dial, *windTitle, *aws, *awa, *sog, *cog, *stw, *tws, *twa, *depth;
  lv_obj_t *rpm, *coolant, *oil, *voltage;
};
static OverviewWidgets overview;
struct WindDialState { double apparent = 0, trueWater = 0; bool hasApparent = false, hasTrue = false, freshApparent = false, freshTrue = false; };
static WindDialState windDial;

static bool clockValid() { return time(nullptr) > 1700000000; }
static void fmtLocal(time_t t, char *buf, size_t n) {
  if (t == 0) { snprintf(buf, n, "--:--"); return; }
  struct tm lt; localtime_r(&t, &lt); strftime(buf, n, "%H:%M", &lt);
}
static int deg(double rad) {
  int d = (int)lround(rad * 180.0 / M_PI); return ((d % 360) + 360) % 360;
}
static void setText(lv_obj_t *l, const char *s) {
  if (strcmp(lv_label_get_text(l), s)) lv_label_set_text(l, s);
}
static void setStale(lv_obj_t *l, bool fresh) {
  lv_opa_t o = fresh ? LV_OPA_COVER : LV_OPA_40;
  if (lv_obj_get_style_text_opa(l, LV_PART_MAIN) != o) lv_obj_set_style_text_opa(l, o, 0);
}
static lv_obj_t *mkLabel(lv_obj_t *parent, const lv_font_t *font, bool dim, const char *text) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_text_font(l, font, 0); lv_label_set_text(l, text);
  if (dim) { LV_ASSERT(nDim < 128); dimL[nDim++] = l; }
  else { LV_ASSERT(nFg < 128); fgL[nFg++] = l; }
  return l;
}
static lv_obj_t *mkTile(lv_obj_t *parent, int x, int y, int w, int h, const char *title) {
  lv_obj_t *t = lv_obj_create(parent);
  lv_obj_set_pos(t, x, y); lv_obj_set_size(t, w, h);
  lv_obj_set_style_radius(t, 8, 0); lv_obj_set_style_border_width(t, 1, 0);
  lv_obj_set_style_pad_all(t, 12, 0);
  lv_obj_remove_flag(t, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(t, LV_OBJ_FLAG_CLICKABLE);
  LV_ASSERT(nTiles < MAX_TILES); tiles[nTiles++] = t;
  if (title[0]) { lv_obj_t *l = mkLabel(t, F_S, true, title); lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 0); }
  return t;
}
static void applyTheme() {
  const Theme &th = nightMode ? NIGHT : DAY;
  lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(th.bg), 0);
  lv_obj_set_style_bg_opa(lv_screen_active(), LV_OPA_COVER, 0);
  for (size_t i = 0; i < nTiles; ++i) {
    lv_obj_set_style_bg_color(tiles[i], lv_color_hex(th.bg), 0);
    lv_obj_set_style_border_color(tiles[i], lv_color_hex(th.border), 0);
  }
  for (size_t i = 0; i < nFg; ++i) lv_obj_set_style_text_color(fgL[i], lv_color_hex(th.fg), 0);
  for (size_t i = 0; i < nDim; ++i) lv_obj_set_style_text_color(dimL[i], lv_color_hex(th.dim), 0);
  lv_obj_set_style_text_color(lTrend, lv_color_hex(th.acc), 0);
  for (auto &b : batteries) {
    lv_obj_set_style_bg_color(b.bar, lv_color_hex(th.border), LV_PART_MAIN);
    lv_obj_set_style_bg_color(b.bar, lv_color_hex(th.acc), LV_PART_INDICATOR);
  }
  for (auto &t : tanks) {
    lv_obj_set_style_bg_color(t.bar, lv_color_hex(th.border), LV_PART_MAIN);
    lv_obj_set_style_bg_color(t.bar, lv_color_hex(th.acc), LV_PART_INDICATOR);
  }
  lv_obj_invalidate(overview.dial);
}
static void showValue(lv_obj_t *l, const Val &v, const char *fmt, double scale = 1, double offset = 0) {
  char text[48];
  if (v.has) snprintf(text, sizeof text, fmt, v.v * scale + offset);
  else snprintf(text, sizeof text, "--");
  setText(l, text); setStale(l, v.fresh());
}
static void refreshNavigation() {
  char b[64]; time_t now = time(nullptr);
  // Tide
  setText(lStation, data.station);
  fmtLocal(data.tideTimeHigh, b, sizeof b); setText(lHwTime, b);
  fmtLocal(data.tideTimeLow,  b, sizeof b); setText(lNwTime, b);
  if (data.tideHeightHigh.has) { snprintf(b, sizeof b, "%.2f m", data.tideHeightHigh.v); setText(lHwHeight, b); }
  if (data.tideHeightLow.has)  { snprintf(b, sizeof b, "%.2f m", data.tideHeightLow.v);  setText(lNwHeight, b); }
  if (data.tideHeightNow.has)  { snprintf(b, sizeof b, "%.2f m", data.tideHeightNow.v);  setText(lNowHeight, b); }

  b[0] = 0;
  if (clockValid() && (data.tideTimeHigh || data.tideTimeLow)) {
    bool hwNext = data.tideTimeHigh > now, nwNext = data.tideTimeLow > now;
    int rising = -1;
    if (hwNext && (!nwNext || data.tideTimeHigh < data.tideTimeLow)) rising = 1;
    else if (nwNext) rising = 0;
    if (rising >= 0) {
      long mins = (long)(((rising ? data.tideTimeHigh : data.tideTimeLow) - now) / 60);
      snprintf(b, sizeof b, "%s %s  -  %s in %ldh%02ld",
               rising ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, rising ? tr("steigend", "rising") : tr("fallend", "falling"),
               rising ? "HW" : tr("NW", "LW"), mins / 60, mins % 60);
    }
  }
  setText(lTrend, b);

  // Instrumente
  if (data.depth.has)    { snprintf(b, sizeof b, "%.1f", data.depth.v); setText(lDepth, b); }
  if (data.sog.has)      { snprintf(b, sizeof b, "%.1f", data.sog.v * 1.943844); setText(lSog, b); }
  if (data.cog.has)      { snprintf(b, sizeof b, "%03d" DEG, deg(data.cog.v)); setText(lCog, b); }
  if (data.aws.has)      { snprintf(b, sizeof b, "%.1f", data.aws.v * 1.943844); setText(lAws, b); }
  if (data.awa.has)      { snprintf(b, sizeof b, "%s %03d" DEG, data.awa.v < 0 ? portSide() : starboardSide(), deg(fabs(data.awa.v))); setText(lAwa, b); }
  if (data.pressure.has) { snprintf(b, sizeof b, "%.0f", data.pressure.v / 100.0); setText(lPress, b); }
  if (data.wtemp.has)    { snprintf(b, sizeof b, "%s %.1f" DEG "C", tr("Wasser", "Water"), data.wtemp.v - 273.15); setText(lWtemp, b); }

  setStale(lDepth, data.depth.fresh());
  setStale(lSog, data.sog.fresh());        setStale(lCog, data.cog.fresh());
  setStale(lAws, data.aws.fresh());        setStale(lAwa, data.awa.fresh());
  setStale(lPress, data.pressure.fresh()); setStale(lWtemp, data.wtemp.fresh());
}

static void refreshBatteries() {
  size_t count = 0;
  for (const auto &b : data.batteries) if (b.id[0]) ++count;
  size_t columns = count ? count : 1;
  int width = (784 - (columns - 1) * 8) / columns;
  for (size_t i = 0; i < MAX_BATTERIES; ++i) {
    auto &w = batteries[i]; const auto &b = data.batteries[i];
    if (i >= columns) { lv_obj_add_flag(w.tile, LV_OBJ_FLAG_HIDDEN); continue; }
    lv_obj_remove_flag(w.tile, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(w.tile, 8 + i * (width + 8), 0); lv_obj_set_width(w.tile, width);
    char text[64];
    snprintf(text, sizeof text, "%s", b.name[0] ? b.name : (b.id[0] ? b.id : tr("Keine Batteriedaten", "No battery data")));
    setText(w.name, text);
    showValue(w.soc, b.stateOfCharge, "%.0f %%", 100);
    int soc = b.stateOfCharge.has ? (int)lround(b.stateOfCharge.v * 100) : 0;
    if (soc < 0) soc = 0;
    if (soc > 100) soc = 100;
    lv_bar_set_value(w.bar, soc, LV_ANIM_OFF);
    lv_obj_set_style_opa(w.bar, b.stateOfCharge.fresh() ? LV_OPA_COVER : LV_OPA_40, 0);
    showValue(w.voltage, b.voltage, "%.2f V");
    showValue(w.current, b.current, "%+.1f A");
    showValue(w.temperature, b.temperature, "%.1f" DEG "C", 1, -273.15);
    if (b.timeRemaining.has && b.timeRemaining.v >= 0) {
      long minutes = (long)(b.timeRemaining.v / 60);
      snprintf(text, sizeof text, "%s: %ldh%02ld", tr("Rest", "Time left"), minutes / 60, minutes % 60);
    } else snprintf(text, sizeof text, "%s: --", tr("Rest", "Time left"));
    setText(w.remaining, text); setStale(w.remaining, b.timeRemaining.fresh());
  }
}
static void refreshEngines() {
  size_t count = 0;
  for (const auto &m : data.engines) if (m.id[0]) ++count;
  size_t columns = count ? count : 1;
  int width = (784 - (columns - 1) * 8) / columns;
  for (size_t i = 0; i < MAX_ENGINES; ++i) {
    auto &w = engines[i]; const auto &m = data.engines[i];
    if (i >= columns) { lv_obj_add_flag(w.tile, LV_OBJ_FLAG_HIDDEN); continue; }
    lv_obj_remove_flag(w.tile, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(w.tile, 8 + i * (width + 8), 0); lv_obj_set_width(w.tile, width);
    setText(w.name, m.name[0] ? m.name : (m.id[0] ? m.id : tr("Keine Motordaten", "No engine data")));
    const char *state = "Status: --";
    if (!strcmp(m.state, "started")) state = tr("Laeuft", "Running");
    else if (!strcmp(m.state, "stopped")) state = tr("Gestoppt", "Stopped");
    else if (!strcmp(m.state, "unusable")) state = tr("Nicht verfuegbar", "Unavailable");
    setText(w.state, state);
    setStale(w.state, m.state[0] && millis() - m.stateMs < STALE_SECONDS * 1000UL);
    showValue(w.rpm, m.revolutions, "%.0f", 60);
    showValue(w.coolant, m.coolantTemperature, "%.1f" DEG "C", 1, -273.15);
    showValue(w.temperature, m.temperature, "%.1f" DEG "C", 1, -273.15);
    showValue(w.oil, m.oilPressure, "%.1f bar", 0.00001);
    showValue(w.voltage, m.alternatorVoltage, "%.2f V");
    showValue(w.hours, m.runTime, "%.1f h", 1.0 / 3600);
  }
}
static void refreshTanks() {
  const TankType sewage = data.tanks[TANK_BLACK_WATER].id[0] ? TANK_BLACK_WATER : TANK_WASTE_WATER;
  const TankType types[] = { TANK_FUEL, TANK_FRESH_WATER, sewage };
  for (size_t i = 0; i < 3; ++i) {
    auto &w = tanks[i]; const auto &t = data.tanks[types[i]];
    setText(w.name, t.name[0] ? t.name : (t.id[0] ? t.id : tr("Keine Tankdaten", "No tank data")));
    setText(w.kind, i == 2 && t.id[0] ? (sewage == TANK_BLACK_WATER ? tr("Schwarzwasser", "Black water") : tr("Grauwasser", "Grey water")) : "");
    showValue(w.level, t.currentLevel, "%.0f %%", 100);
    lv_bar_set_value(w.bar, t.currentLevel.has ? (int)lround(t.currentLevel.v * 100) : 0, LV_ANIM_OFF);
    lv_obj_set_style_opa(w.bar, t.currentLevel.fresh() ? LV_OPA_COVER : LV_OPA_40, 0);
    setText(w.status, !t.currentLevel.has ? tr("Fuellstand unbekannt", "Level unknown") : (t.currentLevel.fresh() ? tr("Fuellstand", "Level") : tr("Fuellstand veraltet", "Level stale")));
    showValue(w.volume, t.currentVolume, "%.0f l", 1000);
    char text[64];
    if (t.capacity.has) snprintf(text, sizeof text, "%s: %.0f l", tr("Kapazitaet", "Capacity"), t.capacity.v * 1000);
    else snprintf(text, sizeof text, "%s: --", tr("Kapazitaet", "Capacity"));
    setText(w.capacity, text);
  }
}

static lv_point_precise_t windPoint(int cx, int cy, double radians, int radius) {
  return { (lv_value_precise_t)lround(cx + sin(radians) * radius),
           (lv_value_precise_t)lround(cy - cos(radians) * radius) };
}
static void windLine(lv_layer_t *layer, lv_point_precise_t from, lv_point_precise_t to,
                     uint32_t color, int width, lv_opa_t opacity = LV_OPA_COVER) {
  lv_draw_line_dsc_t line; lv_draw_line_dsc_init(&line);
  line.p1 = from; line.p2 = to; line.color = lv_color_hex(color);
  line.width = width; line.opa = opacity; line.round_start = line.round_end = true;
  lv_draw_line(layer, &line);
}
static void drawWindDial(lv_event_t *event) {
  lv_obj_t *dial = (lv_obj_t *)lv_event_get_target(event);
  lv_layer_t *layer = lv_event_get_layer(event);
  lv_area_t area; lv_obj_get_coords(dial, &area);
  const int cx = area.x1 + 147, cy = area.y1 + 112;
  const Theme &th = nightMode ? NIGHT : DAY;
  lv_draw_arc_dsc_t ring; lv_draw_arc_dsc_init(&ring);
  ring.center = { cx, cy }; ring.radius = 96; ring.width = 2;
  ring.start_angle = 0; ring.end_angle = 360; ring.color = lv_color_hex(th.border);
  lv_draw_arc(layer, &ring);
  for (int angle = 0; angle < 360; angle += 15) {
    double radians = angle * M_PI / 180;
    windLine(layer, windPoint(cx, cy, radians, angle % 90 ? 90 : 84),
             windPoint(cx, cy, radians, 96), th.dim, angle % 90 ? 1 : 2);
  }
  // Wind comes FROM the indicated side. A is filled; W is an outlined pointer.
  auto marker = [&](double angle, bool fresh, bool apparent) {
    lv_point_precise_t points[] = { windPoint(cx, cy, angle, apparent ? 80 : 74),
      windPoint(cx, cy, angle - 0.075, apparent ? 107 : 88),
      windPoint(cx, cy, angle + 0.075, apparent ? 107 : 88) };
    uint32_t color = apparent ? th.acc : (nightMode ? 0xC62828 : 0xE7B65A);
    lv_opa_t opacity = fresh ? LV_OPA_COVER : LV_OPA_40;
    if (apparent) {
      lv_draw_triangle_dsc_t triangle; lv_draw_triangle_dsc_init(&triangle);
      for (int i = 0; i < 3; ++i) triangle.p[i] = points[i];
      triangle.color = lv_color_hex(color); triangle.opa = opacity;
      lv_draw_triangle(layer, &triangle);
    } else for (int i = 0; i < 3; ++i) windLine(layer, points[i], points[(i + 1) % 3], color, 2, opacity);
  };
  if (windDial.hasTrue) marker(windDial.trueWater, windDial.freshTrue, false);
  if (windDial.hasApparent) marker(windDial.apparent, windDial.freshApparent, true);
}
static void showWindAngle(lv_obj_t *label, const Val &angle, const char *prefix) {
  char text[48];
  if (angle.has) snprintf(text, sizeof text, "%s%s %03d" DEG, prefix,
    angle.v < 0 ? portSide() : starboardSide(), (int)lround(fabs(angle.v) * 180 / M_PI));
  else snprintf(text, sizeof text, "%s--", prefix);
  setText(label, text); setStale(label, angle.fresh());
}
static void refreshOverview() {
  showValue(overview.aws, data.aws, "%.1f", 1.943844);
  showWindAngle(overview.awa, data.awa, "AWA ");
  showValue(overview.sog, data.sog, "%.1f", 1.943844);
  showValue(overview.stw, data.stw, "%.1f", 1.943844);
  showValue(overview.tws, data.tws, "%.1f", 1.943844);
  showWindAngle(overview.twa, data.twa, "TWA ");
  showValue(overview.depth, data.depth, "%.1f");
  char text[64];
  if (data.cog.has) snprintf(text, sizeof text, "COG %03d" DEG, deg(data.cog.v));
  else snprintf(text, sizeof text, "COG --");
  setText(overview.cog, text); setStale(overview.cog, data.cog.fresh());
  bool staleWind = (data.aws.has && !data.aws.fresh()) || (data.awa.has && !data.awa.fresh());
  setText(overview.windTitle, staleWind ? tr("WIND VERALTET", "WIND STALE") : tr("WIND ZUM BUG", "WIND RELATIVE TO BOW"));
  WindDialState next = { data.awa.v, data.twa.v, data.awa.has, data.twa.has, data.awa.fresh(), data.twa.fresh() };
  if (next.apparent != windDial.apparent || next.trueWater != windDial.trueWater ||
      next.hasApparent != windDial.hasApparent || next.hasTrue != windDial.hasTrue ||
      next.freshApparent != windDial.freshApparent || next.freshTrue != windDial.freshTrue) {
    windDial = next; lv_obj_invalidate(overview.dial);
  }
  const auto &engine = data.engines[0];
  showValue(overview.rpm, engine.revolutions, "%.0f", 60);
  showValue(overview.coolant, engine.coolantTemperature, "%.1f" DEG "C", 1, -273.15);
  showValue(overview.oil, engine.oilPressure, "%.1f bar", 0.00001);
  showValue(overview.voltage, engine.alternatorVoltage, "%.2f V");
  if (engine.id[0]) snprintf(text, sizeof text, "%s: %.24s", tr("Motor", "Engine"), engine.name[0] ? engine.name : engine.id);
  else snprintf(text, sizeof text, "%s", tr("Kein Motor erkannt", "No engine detected"));
  setText(lHint, text);
}
void uiRefresh() {
  char text[96];
  if (clockValid()) fmtLocal(time(nullptr), text, sizeof text); else snprintf(text, sizeof text, "--:--");
  setText(lClock, text);
  if (currentPage == UI_NAVIGATION) {
    if (data.lat.has && data.lon.has) snprintf(text, sizeof text, "%.3f" DEG "%c  %.3f" DEG "%c",
      fabs(data.lat.v), data.lat.v >= 0 ? 'N' : 'S', fabs(data.lon.v), data.lon.v >= 0 ? 'E' : 'W');
    else snprintf(text, sizeof text, "Position --");
    setText(lPos, text); setStale(lPos, data.lat.fresh() && data.lon.fresh());
    refreshNavigation();
  } else {
    setText(lPos, currentPage == UI_BATTERIES ? tr("Batterien", "Batteries") : (currentPage == UI_ENGINES ? tr("Motoren", "Engines") :
                  (currentPage == UI_TANKS ? "Tanks" : tr("Uebersicht", "Overview")))); setStale(lPos, true);
    if (currentPage == UI_BATTERIES) refreshBatteries();
    else if (currentPage == UI_ENGINES) refreshEngines();
    else if (currentPage == UI_TANKS) refreshTanks();
    else refreshOverview();
  }
  switch (linkState) {
    case LINK_NO_WIFI: setText(lStatus, tr(LV_SYMBOL_WIFI " kein WLAN", LV_SYMBOL_WIFI " no Wi-Fi")); break;
    case LINK_NO_SIGNALK: setText(lStatus, LV_SYMBOL_WIFI " Signal K ?"); break;
    case LINK_SECURITY_CONFIG: setText(lStatus, tr("Konfig pruefen", "Check config")); break;
    case LINK_WAIT_TIME: setText(lStatus, tr("Uhrzeit fehlt", "No time")); break;
    case LINK_AUTH_FAILED: setText(lStatus, tr("Zugriff abgelehnt", "Access denied")); break;
    case LINK_TLS_ERROR: setText(lStatus, "TLS/Server ?"); break;
    case LINK_SYNCING: setText(lStatus, tr("Datenabgleich", "Syncing")); break;
    case LINK_PAIRING: setText(lStatus, tr("Freigabe am Server", "Approve on server")); break;
    case LINK_PAIR_DENIED: setText(lStatus, tr("Freigabe pruefen", "Check approval")); break;
    case LINK_OK: setText(lStatus, signalKTls ? LV_SYMBOL_WIFI " Signal K TLS" : LV_SYMBOL_WIFI " Signal K OK"); break;
    default: setText(lStatus, LV_SYMBOL_WIFI " Signal K ?"); break;
  }
}
static void refreshTimer(lv_timer_t *) { uiRefresh(); }
void uiSetNight(bool night) { nightMode = night; applyTheme(); }
void uiSetLanguage(UiLanguage next) { language = next == UI_EN ? UI_EN : UI_DE; }
UiLanguage uiGetLanguage() { return language; }
bool uiIsNight() { return nightMode; }
UiPage uiGetPage() { return currentPage; }
void uiSetPage(UiPage page) {
  if (page < UI_NAVIGATION || page >= UI_PAGE_COUNT) return;
  currentPage = page;
  for (int i = 0; i < UI_PAGE_COUNT; ++i) {
    if (i == page) lv_obj_remove_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
  }
  static const char *const titlesDe[] = { "NAVIGATION", "BATTERIEN", "MOTOREN", "TANKS", "UEBERSICHT" };
  static const char *const titlesEn[] = { "NAVIGATION", "BATTERIES", "ENGINES", "TANKS", "OVERVIEW" };
  char text[64]; snprintf(text, sizeof text, LV_SYMBOL_LEFT "   %s  %d/%d   " LV_SYMBOL_RIGHT, tr(titlesDe[page], titlesEn[page]), page + 1, UI_PAGE_COUNT);
  setText(lPage, text);
  setText(lHint, page == UI_BATTERIES ? tr("+ Entladen / - Laden", "+ discharge / - charge") : "");
  uiRefresh();
}
// Evaluate the entire drag on release so slow swipes work too. A drag must not
// also trigger the short-tap night mode or the stationary long-press action.
static lv_point_t touchStart;
static bool touchMoved = false;
static void onScreenEvent(lv_event_t *event) {
  lv_event_code_t code = lv_event_get_code(event);
  lv_indev_t *indev = lv_indev_active();
  lv_point_t point = touchStart;
  if (indev) lv_indev_get_point(indev, &point);
  int dx = point.x - touchStart.x, dy = point.y - touchStart.y;
  if (code == LV_EVENT_PRESSED) { touchStart = point; touchMoved = false; }
  else if (code == LV_EVENT_PRESSING || code == LV_EVENT_RELEASED) {
    if (abs(dx) > 20 || abs(dy) > 20) touchMoved = true;
    if (code == LV_EVENT_RELEASED && abs(dx) >= 60 && abs(dx) > abs(dy) * 2) {
      if (backlightOff) { uiSetBacklight(true); backlightOff = false; }
      else uiSetPage((UiPage)((currentPage + (dx < 0 ? 1 : UI_PAGE_COUNT - 1)) % UI_PAGE_COUNT));
    }
  } else if (code == LV_EVENT_SHORT_CLICKED && !touchMoved) {
    if (backlightOff) { uiSetBacklight(true); backlightOff = false; }
    else uiSetNight(!nightMode);
  } else if (code == LV_EVENT_LONG_PRESSED && !touchMoved) {
    uiSetBacklight(false); backlightOff = true;
  }
}
static lv_obj_t *positionedLabel(lv_obj_t *parent, const lv_font_t *font, bool dim, const char *text, int x, int y) {
  lv_obj_t *l = mkLabel(parent, font, dim, text); lv_obj_set_pos(l, x, y); return l;
}
static lv_obj_t *engineRow(lv_obj_t *tile, const char *name, int y) {
  positionedLabel(tile, F_S, true, name, 0, y + 6);
  lv_obj_t *value = mkLabel(tile, F_M, false, "--");
  lv_obj_align(value, LV_ALIGN_TOP_RIGHT, 0, y); return value;
}
static void buildBatteries() {
  for (auto &w : batteries) {
    w.tile = mkTile(pages[UI_BATTERIES], 8, 0, 256, 400, "");
    w.name = positionedLabel(w.tile, F_S, false, tr("Batterie", "Battery"), 0, 0);
    lv_obj_set_width(w.name, lv_pct(100)); lv_label_set_long_mode(w.name, LV_LABEL_LONG_DOT);
    w.soc = positionedLabel(w.tile, F_L, false, "-- %", 0, 32);
    w.bar = lv_bar_create(w.tile); lv_obj_set_pos(w.bar, 0, 96); lv_obj_set_size(w.bar, lv_pct(100), 8);
    lv_obj_remove_flag(w.bar, LV_OBJ_FLAG_CLICKABLE);
    positionedLabel(w.tile, F_S, true, tr("Spannung", "Voltage"), 0, 120);
    w.voltage = positionedLabel(w.tile, F_M, false, "--", 0, 142);
    positionedLabel(w.tile, F_S, true, tr("Strom", "Current"), 0, 198);
    w.current = positionedLabel(w.tile, F_M, false, "--", 0, 220);
    positionedLabel(w.tile, F_S, true, tr("Temperatur", "Temperature"), 0, 276);
    w.temperature = positionedLabel(w.tile, F_M, false, "--", 0, 298);
    w.remaining = positionedLabel(w.tile, F_XS, true, tr("Rest: --", "Time left: --"), 0, 350);
  }
}
static void buildEngines() {
  for (auto &w : engines) {
    w.tile = mkTile(pages[UI_ENGINES], 8, 0, 388, 400, "");
    w.name = positionedLabel(w.tile, F_S, false, tr("Motor", "Engine"), 0, 0);
    lv_obj_set_width(w.name, lv_pct(100)); lv_label_set_long_mode(w.name, LV_LABEL_LONG_DOT);
    w.state = positionedLabel(w.tile, F_S, true, "Status: --", 0, 28);
    w.rpm = positionedLabel(w.tile, F_L, false, "--", 0, 62);
    lv_obj_t *unit = mkLabel(w.tile, F_S, true, tr("U/min", "RPM")); lv_obj_align(unit, LV_ALIGN_TOP_RIGHT, 0, 82);
    w.coolant = engineRow(w.tile, tr("Kuehlmittel", "Coolant"), 132);
    w.oil = engineRow(w.tile, tr("Oeldruck", "Oil pressure"), 178);
    w.voltage = engineRow(w.tile, tr("Ladespannung", "Alternator"), 224);
    w.temperature = engineRow(w.tile, tr("Motortemp.", "Engine temp."), 270);
    w.hours = engineRow(w.tile, tr("Betriebsstd.", "Engine hours"), 316);
  }
}
static void buildTanks() {
  static const char *const titlesDe[] = { "KRAFTSTOFF", "FRISCHWASSER", "SCHMUTZWASSER" };
  static const char *const titlesEn[] = { "FUEL", "FRESH WATER", "WASTE WATER" };
  for (size_t i = 0; i < 3; ++i) {
    auto &w = tanks[i];
    w.tile = mkTile(pages[UI_TANKS], 8 + i * 264, 0, 256, 400, tr(titlesDe[i], titlesEn[i]));
    w.name = positionedLabel(w.tile, F_S, false, tr("Keine Tankdaten", "No tank data"), 0, 32);
    lv_obj_set_width(w.name, lv_pct(100)); lv_label_set_long_mode(w.name, LV_LABEL_LONG_DOT);
    w.kind = positionedLabel(w.tile, F_XS, true, "", 0, 60);
    w.level = mkLabel(w.tile, F_L, false, "--"); lv_obj_align(w.level, LV_ALIGN_TOP_MID, 0, 104);
    w.bar = lv_bar_create(w.tile); lv_obj_set_pos(w.bar, 0, 172); lv_obj_set_size(w.bar, lv_pct(100), 24);
    lv_obj_remove_flag(w.bar, LV_OBJ_FLAG_CLICKABLE);
    w.status = positionedLabel(w.tile, F_XS, true, "", 0, 208);
    positionedLabel(w.tile, F_S, true, tr("Inhalt", "Contents"), 0, 264);
    w.volume = positionedLabel(w.tile, F_M, false, "--", 0, 290);
    w.capacity = positionedLabel(w.tile, F_XS, true, tr("Kapazitaet: --", "Capacity: --"), 0, 354);
  }
}
static void buildOverview() {
  lv_obj_t *tile = mkTile(pages[UI_OVERVIEW], 8, 0, 320, 292, "");
  overview.windTitle = positionedLabel(tile, F_S, true, tr("WIND ZUM BUG", "WIND RELATIVE TO BOW"), 0, 0);
  overview.dial = lv_obj_create(tile); lv_obj_remove_style_all(overview.dial);
  lv_obj_set_pos(overview.dial, 0, 22); lv_obj_set_size(overview.dial, 294, 224);
  lv_obj_remove_flag(overview.dial, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(overview.dial, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(overview.dial, drawWindDial, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_t *label = mkLabel(overview.dial, F_XS, true, tr("BUG", "BOW")); lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 1);
  positionedLabel(overview.dial, F_XS, true, portSide(), 7, 103);
  // Right-aligned so the longer English label stays inside the dial area.
  label = mkLabel(overview.dial, F_XS, true, starboardSide()); lv_obj_align(label, LV_ALIGN_TOP_RIGHT, -5, 103);
  positionedLabel(tile, F_XS, true, tr("Voll: scheinbar / Kontur: wahr", "Filled: apparent / outline: true"), 0, 247);
  overview.aws = mkLabel(overview.dial, F_L, false, "--"); lv_obj_align(overview.aws, LV_ALIGN_TOP_MID, 0, 66);
  label = mkLabel(overview.dial, F_XS, true, "AWS kn"); lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 120);
  overview.awa = mkLabel(overview.dial, F_S, false, "AWA --"); lv_obj_align(overview.awa, LV_ALIGN_TOP_MID, 0, 145);
  auto navTile = [&](int x, int y, const char *title, const char *note, lv_obj_t **footer) {
    lv_obj_t *card = mkTile(pages[UI_OVERVIEW], x, y, 224, 142, title);
    lv_obj_t *value = positionedLabel(card, F_L, false, "--", 0, 26);
    lv_obj_t *caption = positionedLabel(card, F_XS, true, note, 0, 96);
    if (footer) *footer = caption;
    return value;
  };
  overview.sog = navTile(336, 0, "SOG  kn", "COG --", &overview.cog);
  overview.depth = navTile(568, 0, tr("TIEFE  m", "DEPTH  m"), tr("unter Geber", "below transducer"), nullptr);
  overview.stw = navTile(336, 150, "STW  kn", tr("durchs Wasser", "through water"), nullptr);
  overview.tws = navTile(568, 150, "TWS  kn", "TWA --", &overview.twa);
  auto engineTile = [&](int x, const char *title) {
    lv_obj_t *card = mkTile(pages[UI_OVERVIEW], x, 300, 190, 100, "");
    positionedLabel(card, F_XS, true, title, 0, 0);
    return positionedLabel(card, F_M, false, "--", 0, 34);
  };
  overview.rpm = engineTile(8, tr("DREHZAHL U/min", "ENGINE RPM"));
  overview.coolant = engineTile(206, tr("KUEHLMITTEL", "COOLANT"));
  overview.oil = engineTile(404, tr("OELDRUCK", "OIL PRESSURE"));
  overview.voltage = engineTile(602, tr("LADESPANNUNG", "ALTERNATOR"));
}
// Button that switches to the other language: shows the target language's own name.
static void languageButton(lv_obj_t *parent, int x, int y) {
  lv_obj_t *button = lv_button_create(parent); lv_obj_set_size(button, 150, 46); lv_obj_set_pos(button, x, y);
  lv_obj_set_style_bg_color(button, lv_color_hex(0x243648), 0);
  lv_obj_t *label = lv_label_create(button); lv_obj_set_style_text_font(label, F_S, 0);
  lv_label_set_text(label, language == UI_EN ? "Deutsch" : "English"); lv_obj_center(label);
  lv_obj_add_event_cb(button, [](lv_event_t *) { uiRequestLanguage(language == UI_EN ? UI_DE : UI_EN); }, LV_EVENT_CLICKED, nullptr);
}
static void setupDialog(lv_event_t *) {
  lv_obj_t *overlay = lv_obj_create(lv_screen_active());
  lv_obj_set_size(overlay,800,480); lv_obj_set_pos(overlay,0,0);
  lv_obj_remove_flag(overlay,LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(overlay,lv_color_hex(0x000000),0); lv_obj_set_style_bg_opa(overlay,LV_OPA_80,0);
  lv_obj_t *box = lv_obj_create(overlay); lv_obj_set_size(box,630,240); lv_obj_center(box);
  lv_obj_set_style_bg_color(box,lv_color_hex(0x111B25),0); lv_obj_remove_flag(box,LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_t *label = lv_label_create(box); lv_obj_set_style_text_font(label,F_M,0); lv_label_set_text(label,tr("Kielio einrichten?","Set up Kielio?")); lv_obj_set_pos(label,4,0);
  lv_obj_set_style_text_color(label,lv_color_hex(0xE8E8E8),0);
  languageButton(box,446,-4);
  label = lv_label_create(box); lv_obj_set_style_text_font(label,F_S,0); lv_label_set_text(label,tr("Die Anzeige startet neu. Danach per Handy\nmit dem Setup-WLAN verbinden.","The display restarts. Then connect your phone\nto the setup Wi-Fi.")); lv_obj_set_pos(label,4,55);
  lv_obj_set_style_text_color(label,lv_color_hex(0xC0CCD8),0);
  for (int i=0;i<2;++i) {
    lv_obj_t *button=lv_button_create(box); lv_obj_set_size(button,270,55); lv_obj_set_pos(button,i?300:4,135);
    label=lv_label_create(button); lv_obj_set_style_text_font(label,F_S,0); lv_label_set_text(label,i?tr("Einrichten","Set up"):tr("Abbrechen","Cancel")); lv_obj_center(label);
    if(i) lv_obj_add_event_cb(button,[](lv_event_t *){uiRequestSetup();},LV_EVENT_CLICKED,nullptr);
    else lv_obj_add_event_cb(button,[](lv_event_t *event){lv_obj_delete((lv_obj_t *)lv_event_get_user_data(event));},LV_EVENT_CLICKED,overlay);
  }
}
// Called again after a language change in setup mode; it replaces the whole screen.
void uiBuildSetup(const char *ssid, const char *password) {
  auto label=[](const char *text,const lv_font_t *font,int x,int y) {
    lv_obj_t *obj=lv_label_create(lv_screen_active()); lv_label_set_text(obj,text); lv_obj_set_style_text_font(obj,font,0);
    lv_obj_set_style_text_color(obj,lv_color_hex(0xE8E8E8),0); lv_obj_set_pos(obj,x,y); return obj;
  };
  lv_obj_clean(lv_screen_active());
  lv_obj_set_style_bg_color(lv_screen_active(),lv_color_hex(0x000000),0);
  lv_obj_remove_flag(lv_screen_active(),LV_OBJ_FLAG_SCROLLABLE);
  label(tr("Kielio einrichten","Set up Kielio"),F_M,28,22);
  languageButton(lv_screen_active(),595,22);
  label(tr("1. Mit Handy oder Rechner ins Setup-WLAN","1. Join the setup Wi-Fi with phone or computer"),F_S,28,83);
  label(ssid,F_M,28,126); label(tr("WLAN-Passwort:","Wi-Fi password:"),F_S,28,184); label(password,F_M,28,214);
  label(tr("2. Im Browser oeffnen:","2. Open in a browser:"),F_S,28,282); label("http://192.168.4.1",F_M,28,315);
  label(tr("QR-Code verbindet mit dem Setup-WLAN.","The QR code joins the setup Wi-Fi."),F_XS,28,382);
  lv_obj_t *qr=lv_qrcode_create(lv_screen_active()); lv_qrcode_set_size(qr,190); lv_qrcode_set_dark_color(qr,lv_color_hex(0)); lv_qrcode_set_light_color(qr,lv_color_hex(0xFFFFFF)); lv_obj_set_pos(qr,575,123);
  char wifi[160]; snprintf(wifi,sizeof wifi,"WIFI:T:WPA;S:%s;P:%s;;",ssid,password); lv_qrcode_update(qr,wifi,strlen(wifi));
  lv_obj_t *button=lv_button_create(lv_screen_active()); lv_obj_set_pos(button,552,410); lv_obj_set_size(button,220,46);
  lv_obj_t *text=lv_label_create(button); lv_obj_set_style_text_font(text,F_S,0); lv_label_set_text(text,tr("Zurueck / Neustart","Back / restart")); lv_obj_center(text);
  lv_obj_add_event_cb(button,[](lv_event_t *){uiRequestRestart();},LV_EVENT_CLICKED,nullptr);
}
void uiBuild() {
  lv_obj_t *scr = lv_screen_active();
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(scr, onScreenEvent, LV_EVENT_ALL, nullptr);
  lClock = mkLabel(scr, F_M, false, "--:--"); lv_obj_align(lClock, LV_ALIGN_TOP_LEFT, 12, 4);
  lPos = mkLabel(scr, F_S, true, "Position --"); lv_obj_align(lPos, LV_ALIGN_TOP_MID, 0, 12);
  lStatus = mkLabel(scr, F_S, true, "Start..."); lv_obj_align(lStatus, LV_ALIGN_TOP_RIGHT, -12, 12);
  for (auto &page : pages) {
    page = lv_obj_create(scr); lv_obj_remove_style_all(page);
    lv_obj_set_pos(page, 0, 48); lv_obj_set_size(page, 800, 400);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_CLICKABLE);
  }
  lv_obj_t *t = mkTile(pages[UI_NAVIGATION], 8, 0, 520, 212, "TIDE");
  lStation = mkLabel(t, F_S, true, "");                lv_obj_align(lStation, LV_ALIGN_TOP_LEFT, 70, 0);
  lv_obj_t *l;
  l = mkLabel(t, F_M, true, "HW");                     lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 34);
  lHwTime    = mkLabel(t, F_M, false, "--:--");        lv_obj_align(lHwTime, LV_ALIGN_TOP_LEFT, 90, 34);
  lHwHeight  = mkLabel(t, F_M, false, "-- m");         lv_obj_align(lHwHeight, LV_ALIGN_TOP_RIGHT, 0, 34);
  l = mkLabel(t, F_M, true, tr("NW", "LW"));                     lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 84);
  lNwTime    = mkLabel(t, F_M, false, "--:--");        lv_obj_align(lNwTime, LV_ALIGN_TOP_LEFT, 90, 84);
  lNwHeight  = mkLabel(t, F_M, false, "-- m");         lv_obj_align(lNwHeight, LV_ALIGN_TOP_RIGHT, 0, 84);
  lTrend     = mkLabel(t, F_S, false, "");             lv_obj_align(lTrend, LV_ALIGN_BOTTOM_LEFT, 0, -6);
  lNowHeight = mkLabel(t, F_M, false, "");             lv_obj_align(lNowHeight, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

  t = mkTile(pages[UI_NAVIGATION], 536, 0, 256, 212, tr("TIEFE  m", "DEPTH  m"));
  lDepth = mkLabel(t, F_L, false, "--");               lv_obj_align(lDepth, LV_ALIGN_CENTER, 0, 10);

  t = mkTile(pages[UI_NAVIGATION], 8, 220, 256, 180, tr("FAHRT kn / KURS", "SOG kn / COG"));
  lSog = mkLabel(t, F_L, false, "--");                 lv_obj_align(lSog, LV_ALIGN_TOP_LEFT, 0, 36);
  lCog = mkLabel(t, F_M, false, "---" DEG);            lv_obj_align(lCog, LV_ALIGN_BOTTOM_LEFT, 0, 0);

  t = mkTile(pages[UI_NAVIGATION], 272, 220, 256, 180, tr("WIND schb. kn", "APP. WIND kn"));
  lAws = mkLabel(t, F_L, false, "--");                 lv_obj_align(lAws, LV_ALIGN_TOP_LEFT, 0, 36);
  lAwa = mkLabel(t, F_M, false, "---" DEG);            lv_obj_align(lAwa, LV_ALIGN_BOTTOM_LEFT, 0, 0);

  t = mkTile(pages[UI_NAVIGATION], 536, 220, 256, 180, tr("LUFTDRUCK hPa", "PRESSURE hPa"));
  lPress = mkLabel(t, F_L, false, "----");             lv_obj_align(lPress, LV_ALIGN_TOP_LEFT, 0, 36);
  lWtemp = mkLabel(t, F_S, false, tr("Wasser --", "Water --"));        lv_obj_align(lWtemp, LV_ALIGN_BOTTOM_LEFT, 0, -6);

  buildBatteries(); buildEngines(); buildTanks(); buildOverview();
  lPage = mkLabel(scr, F_XS, true, ""); lv_obj_align(lPage, LV_ALIGN_BOTTOM_MID, 0, -6);
  lHint = mkLabel(scr, F_XS, true, ""); lv_obj_align(lHint, LV_ALIGN_BOTTOM_LEFT, 12, -6);
  lv_obj_t *settingsButton=lv_button_create(scr); lv_obj_set_size(settingsButton,44,28); lv_obj_align(settingsButton,LV_ALIGN_BOTTOM_RIGHT,-8,-2);
  lv_obj_set_style_bg_color(settingsButton,lv_color_hex(0x202830),0);
  lv_obj_t *gear=mkLabel(settingsButton,F_S,false,LV_SYMBOL_SETTINGS); lv_obj_center(gear);
  lv_obj_add_event_cb(settingsButton,setupDialog,LV_EVENT_CLICKED,nullptr);
  applyTheme(); uiSetPage(UI_NAVIGATION);
  lv_timer_create(refreshTimer, 500, nullptr);
}
