// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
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

constexpr size_t MAX_BATTERIES = 3;
constexpr size_t MAX_ENGINES = 2;

enum TankType { TANK_FUEL, TANK_FRESH_WATER, TANK_WASTE_WATER, TANK_BLACK_WATER, TANK_TYPE_COUNT };

// First discovered instance per type; grey and black water are kept separate.
struct TankData {
  char id[64] = "";
  char name[48] = "";
  Val currentLevel, currentVolume, capacity;
};

struct BatteryData {
  char id[64] = "";
  char name[48] = "";
  Val voltage, current, stateOfCharge, temperature, timeRemaining;
};

struct EngineData {
  char id[64] = "";
  char name[48] = "";
  char state[24] = "";
  uint32_t stateMs = 0;
  Val revolutions, temperature, coolantTemperature, oilPressure, alternatorVoltage, runTime;
};

// Alle angezeigten Daten. Lesen/Schreiben nur unter dem LVGL-Lock.
struct BoatData {
  Val depth, sog, cog, aws, awa, pressure, wtemp, lat, lon;
  Val stw, tws, twa;
  Val tideHeightHigh, tideHeightLow, tideHeightNow;
  time_t tideTimeHigh = 0, tideTimeLow = 0;
  char   station[48] = "";
  BatteryData batteries[MAX_BATTERIES];
  EngineData engines[MAX_ENGINES];
  TankData tanks[TANK_TYPE_COUNT];
};

extern BoatData data;

// Verbindungsstatus fuer die Kopfzeile
enum LinkState { LINK_NO_WIFI = 0, LINK_NO_SIGNALK, LINK_OK, LINK_SECURITY_CONFIG, LINK_WAIT_TIME, LINK_AUTH_FAILED, LINK_TLS_ERROR, LINK_SYNCING, LINK_PAIRING, LINK_PAIR_DENIED };
extern volatile LinkState linkState;
extern bool signalKTls;
