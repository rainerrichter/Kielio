#include "ui.h"
#include "data.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define F_S (&lv_font_montserrat_20)
#define F_M (&lv_font_montserrat_32)
#define F_L (&lv_font_montserrat_48)
#define DEG "\xC2\xB0"

struct Theme { uint32_t bg, fg, dim, acc, border; };
static const Theme DAY   = { 0x000000, 0xE8E8E8, 0x8A8A8A, 0x4FC3F7, 0x303030 };
static const Theme NIGHT = { 0x000000, 0xC62828, 0x6A1515, 0xE53935, 0x2A0000 };

static bool nightMode = false;
static bool backlightOff = false;

static lv_obj_t *tiles[8];   static int nTiles = 0;
static lv_obj_t *fgL[24];    static int nFg = 0;     // Hauptwerte
static lv_obj_t *dimL[24];   static int nDim = 0;    // Beschriftungen

static lv_obj_t *lClock, *lPos, *lStatus;
static lv_obj_t *lStation, *lHwTime, *lHwHeight, *lNwTime, *lNwHeight, *lTrend, *lNowHeight;
static lv_obj_t *lDepth, *lSog, *lCog, *lAws, *lAwa, *lPress, *lWtemp;

// ------------------------------------------------------------- Helfer ----
static bool clockValid() { return time(nullptr) > 1700000000; }

static void fmtLocal(time_t t, char *buf, size_t n) {
  if (t == 0) { snprintf(buf, n, "--:--"); return; }
  struct tm lt;
  localtime_r(&t, &lt);
  strftime(buf, n, "%H:%M", &lt);
}

static int deg(double rad) {
  int d = (int)lround(rad * 180.0 / M_PI);
  return ((d % 360) + 360) % 360;
}

static void setText(lv_obj_t *l, const char *s) {       // nur bei Aenderung neu zeichnen
  if (strcmp(lv_label_get_text(l), s) != 0) lv_label_set_text(l, s);
}

static void setStale(lv_obj_t *l, bool fresh) {
  lv_opa_t o = fresh ? LV_OPA_COVER : LV_OPA_40;
  if (lv_obj_get_style_text_opa(l, LV_PART_MAIN) != o) lv_obj_set_style_text_opa(l, o, 0);
}

static lv_obj_t *mkLabel(lv_obj_t *parent, const lv_font_t *f, bool dim, const char *txt) {
  lv_obj_t *l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, f, 0);
  lv_label_set_text(l, txt);
  if (dim) dimL[nDim++] = l; else fgL[nFg++] = l;
  return l;
}

static lv_obj_t *mkTile(int x, int y, int w, int h, const char *title) {
  lv_obj_t *t = lv_obj_create(lv_screen_active());
  lv_obj_set_pos(t, x, y);
  lv_obj_set_size(t, w, h);
  lv_obj_set_style_radius(t, 8, 0);
  lv_obj_set_style_border_width(t, 1, 0);
  lv_obj_set_style_pad_all(t, 12, 0);
  lv_obj_remove_flag(t, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(t, LV_OBJ_FLAG_CLICKABLE);    // Klicks gehen an den Bildschirm
  tiles[nTiles++] = t;
  lv_obj_t *l = mkLabel(t, F_S, true, title);
  lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 0);
  return t;
}

static void applyTheme() {
  const Theme &th = nightMode ? NIGHT : DAY;
  lv_obj_t *scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, lv_color_hex(th.bg), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  for (int i = 0; i < nTiles; i++) {
    lv_obj_set_style_bg_color(tiles[i], lv_color_hex(th.bg), 0);
    lv_obj_set_style_border_color(tiles[i], lv_color_hex(th.border), 0);
  }
  for (int i = 0; i < nFg; i++)  lv_obj_set_style_text_color(fgL[i], lv_color_hex(th.fg), 0);
  for (int i = 0; i < nDim; i++) lv_obj_set_style_text_color(dimL[i], lv_color_hex(th.dim), 0);
  lv_obj_set_style_text_color(lTrend, lv_color_hex(th.acc), 0);
}

// ---------------------------------------------------------- Anzeige ------
void uiRefresh() {
  char b[64];
  time_t now = time(nullptr);

  // Kopfzeile
  if (clockValid()) fmtLocal(now, b, sizeof b); else snprintf(b, sizeof b, "--:--");
  setText(lClock, b);
  if (data.lat.has && data.lon.has) {
    snprintf(b, sizeof b, "%.3f" DEG "%c  %.3f" DEG "%c",
             fabs(data.lat.v), data.lat.v >= 0 ? 'N' : 'S',
             fabs(data.lon.v), data.lon.v >= 0 ? 'E' : 'W');
    setText(lPos, b);
  }
  setStale(lPos, data.lat.fresh());
  switch (linkState) {
    case LINK_NO_WIFI:    setText(lStatus, LV_SYMBOL_WIFI " kein WLAN");  break;
    case LINK_NO_SIGNALK: setText(lStatus, LV_SYMBOL_WIFI " Signal K ?"); break;
    default:              setText(lStatus, LV_SYMBOL_WIFI " Signal K OK"); break;
  }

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
               rising ? LV_SYMBOL_UP : LV_SYMBOL_DOWN, rising ? "steigend" : "fallend",
               rising ? "HW" : "NW", mins / 60, mins % 60);
    }
  }
  setText(lTrend, b);

  // Instrumente
  if (data.depth.has)    { snprintf(b, sizeof b, "%.1f", data.depth.v); setText(lDepth, b); }
  if (data.sog.has)      { snprintf(b, sizeof b, "%.1f", data.sog.v * 1.943844); setText(lSog, b); }
  if (data.cog.has)      { snprintf(b, sizeof b, "%03d" DEG, deg(data.cog.v)); setText(lCog, b); }
  if (data.aws.has)      { snprintf(b, sizeof b, "%.1f", data.aws.v * 1.943844); setText(lAws, b); }
  if (data.awa.has)      { snprintf(b, sizeof b, "%s %03d" DEG, data.awa.v < 0 ? "BB" : "StB", deg(fabs(data.awa.v))); setText(lAwa, b); }
  if (data.pressure.has) { snprintf(b, sizeof b, "%.0f", data.pressure.v / 100.0); setText(lPress, b); }
  if (data.wtemp.has)    { snprintf(b, sizeof b, "Wasser %.1f" DEG "C", data.wtemp.v - 273.15); setText(lWtemp, b); }

  setStale(lDepth, data.depth.fresh());
  setStale(lSog, data.sog.fresh());        setStale(lCog, data.cog.fresh());
  setStale(lAws, data.aws.fresh());        setStale(lAwa, data.awa.fresh());
  setStale(lPress, data.pressure.fresh()); setStale(lWtemp, data.wtemp.fresh());
}

static void refreshTimer(lv_timer_t *) { uiRefresh(); }

void uiSetNight(bool night) { nightMode = night; applyTheme(); }
bool uiIsNight() { return nightMode; }

static void onScreenEvent(lv_event_t *e) {
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_SHORT_CLICKED) {
    if (backlightOff) { uiSetBacklight(true); backlightOff = false; }
    else uiSetNight(!nightMode);
  } else if (code == LV_EVENT_LONG_PRESSED) {
    uiSetBacklight(false); backlightOff = true;
  }
}

// ------------------------------------------------------------- Layout ----
// 800 x 480:  Kopfzeile 40 px | Tide 520x212 + Tiefe 256x212 | 3 Kacheln 256x204
void uiBuild() {
  lv_obj_t *scr = lv_screen_active();
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(scr, onScreenEvent, LV_EVENT_SHORT_CLICKED, nullptr);
  lv_obj_add_event_cb(scr, onScreenEvent, LV_EVENT_LONG_PRESSED, nullptr);

  lClock  = mkLabel(scr, F_M, false, "--:--");         lv_obj_align(lClock, LV_ALIGN_TOP_LEFT, 12, 4);
  lPos    = mkLabel(scr, F_S, true,  "Position --");   lv_obj_align(lPos, LV_ALIGN_TOP_MID, 0, 12);
  lStatus = mkLabel(scr, F_S, true,  "Start...");      lv_obj_align(lStatus, LV_ALIGN_TOP_RIGHT, -12, 12);

  lv_obj_t *t = mkTile(8, 48, 520, 212, "TIDE");
  lStation = mkLabel(t, F_S, true, "");                lv_obj_align(lStation, LV_ALIGN_TOP_LEFT, 70, 0);
  lv_obj_t *l;
  l = mkLabel(t, F_M, true, "HW");                     lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 34);
  lHwTime    = mkLabel(t, F_M, false, "--:--");        lv_obj_align(lHwTime, LV_ALIGN_TOP_LEFT, 90, 34);
  lHwHeight  = mkLabel(t, F_M, false, "-- m");         lv_obj_align(lHwHeight, LV_ALIGN_TOP_RIGHT, 0, 34);
  l = mkLabel(t, F_M, true, "NW");                     lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 84);
  lNwTime    = mkLabel(t, F_M, false, "--:--");        lv_obj_align(lNwTime, LV_ALIGN_TOP_LEFT, 90, 84);
  lNwHeight  = mkLabel(t, F_M, false, "-- m");         lv_obj_align(lNwHeight, LV_ALIGN_TOP_RIGHT, 0, 84);
  lTrend     = mkLabel(t, F_S, false, "");             lv_obj_align(lTrend, LV_ALIGN_BOTTOM_LEFT, 0, -6);
  lNowHeight = mkLabel(t, F_M, false, "");             lv_obj_align(lNowHeight, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

  t = mkTile(536, 48, 256, 212, "TIEFE  m");
  lDepth = mkLabel(t, F_L, false, "--");               lv_obj_align(lDepth, LV_ALIGN_CENTER, 0, 10);

  t = mkTile(8, 268, 256, 204, "FAHRT kn / KURS");
  lSog = mkLabel(t, F_L, false, "--");                 lv_obj_align(lSog, LV_ALIGN_TOP_LEFT, 0, 36);
  lCog = mkLabel(t, F_M, false, "---" DEG);            lv_obj_align(lCog, LV_ALIGN_BOTTOM_LEFT, 0, 0);

  t = mkTile(272, 268, 256, 204, "WIND schb. kn");
  lAws = mkLabel(t, F_L, false, "--");                 lv_obj_align(lAws, LV_ALIGN_TOP_LEFT, 0, 36);
  lAwa = mkLabel(t, F_M, false, "---" DEG);            lv_obj_align(lAwa, LV_ALIGN_BOTTOM_LEFT, 0, 0);

  t = mkTile(536, 268, 256, 204, "LUFTDRUCK hPa");
  lPress = mkLabel(t, F_L, false, "----");             lv_obj_align(lPress, LV_ALIGN_TOP_LEFT, 0, 36);
  lWtemp = mkLabel(t, F_S, false, "Wasser --");        lv_obj_align(lWtemp, LV_ALIGN_BOTTOM_LEFT, 0, -6);

  applyTheme();
  lv_timer_create(refreshTimer, 500, nullptr);
}
