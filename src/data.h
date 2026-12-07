#pragma once
#include <Arduino.h>
#include <time.h>
#include "config.h"

// Ein Messwert mit Zeitstempel der letzten Aktualisierung
struct Val {
  double   v   = 0;
  uint32_t ms  = 0;
  bool     has = false;
  void set(double x) { v = x; ms = millis(); has = true; }
  bool fresh() const { return has && (millis() - ms) < STALE_SECONDS * 1000UL; }
};

// Alle angezeigten Daten. Lesen/Schreiben nur unter dem LVGL-Lock.
struct BoatData {
  Val depth, sog, cog, aws, awa, pressure, wtemp, lat, lon;
  Val tideHeightHigh, tideHeightLow, tideHeightNow;
  time_t tideTimeHigh = 0, tideTimeLow = 0;
  char   station[48] = "";
};

extern BoatData data;

// Verbindungsstatus fuer die Kopfzeile
enum LinkState { LINK_NO_WIFI = 0, LINK_NO_SIGNALK, LINK_OK };
extern volatile LinkState linkState;
