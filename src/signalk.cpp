// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#include "signalk.h"
#include "data.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <sys/time.h>
#include <math.h>

const char *const SK_SUB_PATHS[] = {
  "environment.tide.*",
  "environment.depth.belowTransducer",
  "navigation.speedOverGround",
  "navigation.speedThroughWater",
  "navigation.courseOverGroundTrue",
  "environment.wind.speedApparent",
  "environment.wind.angleApparent",
  "environment.wind.speedTrue",
  "environment.wind.angleTrueWater",
  "environment.outside.pressure",
  "environment.water.temperature",
  "navigation.position",
  "navigation.datetime",
  "electrical.batteries.*.name",
  "electrical.batteries.*.label",
  "electrical.batteries.*.voltage",
  "electrical.batteries.*.current",
  "electrical.batteries.*.capacity.stateOfCharge",
  "electrical.batteries.*.temperature",
  "electrical.batteries.*.capacity.timeRemaining",
  "propulsion.*.label",
  "propulsion.*.name",
  "propulsion.*.state",
  "propulsion.*.revolutions",
  "propulsion.*.temperature",
  "propulsion.*.coolantTemperature",
  "propulsion.*.oilPressure",
  "propulsion.*.alternatorVoltage",
  "propulsion.*.runTime",
  "tanks.fuel.*.name",
  "tanks.fuel.*.currentLevel",
  "tanks.fuel.*.currentVolume",
  "tanks.fuel.*.capacity",
  "tanks.freshWater.*.name",
  "tanks.freshWater.*.currentLevel",
  "tanks.freshWater.*.currentVolume",
  "tanks.freshWater.*.capacity",
  "tanks.wasteWater.*.name",
  "tanks.wasteWater.*.currentLevel",
  "tanks.wasteWater.*.currentVolume",
  "tanks.wasteWater.*.capacity",
  "tanks.blackWater.*.name",
  "tanks.blackWater.*.currentLevel",
  "tanks.blackWater.*.currentVolume",
  "tanks.blackWater.*.capacity",
};
const size_t SK_SUB_PATH_COUNT = sizeof(SK_SUB_PATHS) / sizeof(SK_SUB_PATHS[0]);

// Match exactly one instance segment; never truncate IDs into another instance.
template <typename T, size_t N>
static T *findInstance(T (&instances)[N], const char *path, const char **field) {
  const char *dot = strchr(path, '.');
  if (!dot || dot == path || (size_t)(dot - path) >= sizeof(instances[0].id)) return nullptr;
  size_t len = dot - path;
  *field = dot + 1;
  T *empty = nullptr;
  for (auto &instance : instances) {
    if (strlen(instance.id) == len && !strncmp(instance.id, path, len)) return &instance;
    if (!instance.id[0] && !empty) empty = &instance;
  }
  if (empty) {
    memcpy(empty->id, path, len);
    empty->id[len] = '\0';
  }
  return empty;
}

static void setValue(Val &target, JsonVariantConst value) {
  if (value.isNull()) { target.has = false; return; }
  if (value.is<double>() && isfinite(value.as<double>())) target.set(value.as<double>());
}

static bool supportedField(const char *path, const char *const *fields, size_t count) {
  const char *dot = strchr(path, '.');
  if (!dot) return false;
  for (size_t i = 0; i < count; ++i) if (!strcmp(dot + 1, fields[i])) return true;
  return false;
}

static void applyBattery(const char *path, JsonVariantConst value) {
  static const char *const fields[] = { "name", "label", "voltage", "current",
    "capacity.stateOfCharge", "temperature", "capacity.timeRemaining" };
  if (!supportedField(path, fields, sizeof(fields) / sizeof(fields[0]))) return;
  const char *field = nullptr;
  BatteryData *b = findInstance(data.batteries, path, &field);
  if (!b) return;
  if (!strcmp(field, "name") || !strcmp(field, "label")) {
    if (value.is<const char *>()) strlcpy(b->name, value.as<const char *>(), sizeof b->name);
  } else if (!strcmp(field, "voltage")) setValue(b->voltage, value);
  else if (!strcmp(field, "current")) setValue(b->current, value);
  else if (!strcmp(field, "capacity.stateOfCharge")) {
    setValue(b->stateOfCharge, value);
    if (b->stateOfCharge.has && (b->stateOfCharge.v < 0 || b->stateOfCharge.v > 1)) b->stateOfCharge.has = false;
  }
  else if (!strcmp(field, "temperature")) setValue(b->temperature, value);
  else if (!strcmp(field, "capacity.timeRemaining")) setValue(b->timeRemaining, value);
}

static void applyEngine(const char *path, JsonVariantConst value) {
  static const char *const fields[] = { "label", "name", "state", "revolutions", "temperature",
    "coolantTemperature", "oilPressure", "alternatorVoltage", "runTime" };
  if (!supportedField(path, fields, sizeof(fields) / sizeof(fields[0]))) return;
  const char *field = nullptr;
  EngineData *m = findInstance(data.engines, path, &field);
  if (!m) return;
  if (!strcmp(field, "name") || !strcmp(field, "label")) {
    if (value.is<const char *>()) strlcpy(m->name, value.as<const char *>(), sizeof m->name);
  } else if (!strcmp(field, "state")) {
    if (value.isNull()) m->state[0] = '\0';
    else if (value.is<const char *>()) {
      strlcpy(m->state, value.as<const char *>(), sizeof m->state);
      m->stateMs = millis();
    }
  } else if (!strcmp(field, "revolutions")) setValue(m->revolutions, value);
  else if (!strcmp(field, "temperature")) setValue(m->temperature, value);
  else if (!strcmp(field, "coolantTemperature")) setValue(m->coolantTemperature, value);
  else if (!strcmp(field, "oilPressure")) setValue(m->oilPressure, value);
  else if (!strcmp(field, "alternatorVoltage")) setValue(m->alternatorVoltage, value);
  else if (!strcmp(field, "runTime")) setValue(m->runTime, value);
}

static void applyTank(const char *path, JsonVariantConst value) {
  static const char *const types[] = { "fuel", "freshWater", "wasteWater", "blackWater" };
  static const char *const fields[] = { "name", "currentLevel", "currentVolume", "capacity" };
  const char *typeEnd = strchr(path, '.');
  if (!typeEnd) return;
  for (size_t i = 0; i < TANK_TYPE_COUNT; ++i) {
    if (strlen(types[i]) != (size_t)(typeEnd - path) || strncmp(path, types[i], typeEnd - path)) continue;
    const char *instance = typeEnd + 1;
    if (!supportedField(instance, fields, sizeof(fields) / sizeof(fields[0]))) return;
    const char *field = strchr(instance, '.');
    size_t len = field - instance;
    TankData &tank = data.tanks[i];
    if (!len || len >= sizeof tank.id) return;
    if (tank.id[0] && (strlen(tank.id) != len || strncmp(tank.id, instance, len))) return;
    if (!tank.id[0]) { memcpy(tank.id, instance, len); tank.id[len] = '\0'; }
    ++field;
    if (!strcmp(field, "name")) {
      const char *name = value.as<const char *>();
      strlcpy(tank.name, name ? name : "", sizeof tank.name);
      return;
    }
    Val &target = !strcmp(field, "currentLevel") ? tank.currentLevel
                : !strcmp(field, "currentVolume") ? tank.currentVolume : tank.capacity;
    // Unknown/invalid readings must not leave a plausible last value behind.
    target.has = false;
    if (!value.is<double>()) return;
    double x = value.as<double>();
    if (!isfinite(x) || x < 0 || (&target == &tank.currentLevel && x > 1)) return;
    target.set(x);
    return;
  }
}

static long daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long)doe - 719468;
}

bool parseIso(const char *s, time_t *out) {
  if (!s) return false;
  int Y, M, D, h, m;
  if (sscanf(s, "%d-%d-%dT%d:%d", &Y, &M, &D, &h, &m) != 5) return false;
  const char *p = strchr(s, 'T');
  if (!p) return false;
  p += 6;                                   // hinter "THH:MM"
  int sec = 0;
  if (*p == ':') { sec = atoi(p + 1); p += 3; }
  while (*p == '.' || isdigit((unsigned char)*p)) p++;
  long off = 0;
  if (*p == '+' || *p == '-') {
    int oh = 0, om = 0;
    if (strlen(p) >= 5 && p[3] != ':') sscanf(p + 1, "%2d%2d", &oh, &om);
    else sscanf(p + 1, "%d:%d", &oh, &om);
    off = (oh * 3600L + om * 60L) * (*p == '-' ? -1 : 1);
  }
  *out = (time_t)(daysFromCivil(Y, M, D) * 86400L + h * 3600L + m * 60L + sec - off);
  return true;
}

void applyValue(const char *path, JsonVariantConst val) {
  if (!path) return;
  if (!strncmp(path, "electrical.batteries.", 21)) { applyBattery(path + 21, val); return; }
  if (!strncmp(path, "propulsion.", 11)) { applyEngine(path + 11, val); return; }
  if (!strncmp(path, "tanks.", 6)) { applyTank(path + 6, val); return; }
  // Measurements shared by the navigation and overview pages. Explicit nulls
  // and invalid values mark the reading unavailable.
  struct Measurement { const char *path; Val *target; };
  const Measurement measurements[] = {
    { "environment.depth.belowTransducer", &data.depth },
    { "navigation.speedOverGround", &data.sog },
    { "navigation.speedThroughWater", &data.stw },
    { "navigation.courseOverGroundTrue", &data.cog },
    { "environment.wind.speedApparent", &data.aws },
    { "environment.wind.angleApparent", &data.awa },
    { "environment.wind.speedTrue", &data.tws },
    { "environment.wind.angleTrueWater", &data.twa },
  };
  for (const auto &measurement : measurements) {
    if (strcmp(path, measurement.path)) continue;
    Val &target = *measurement.target;
    target.has = false;
    if (!val.is<double>()) return;
    double x = val.as<double>();
    if (!isfinite(x)) return;
    if (&target == &data.awa || &target == &data.twa) {
      if (fabs(x) > M_PI) return;
    } else if (x < 0 || (&target == &data.cog && x > 2 * M_PI)) return;
    target.set(x);
    return;
  }
  if (val.isNull()) return;

  if (!strcmp(path, "navigation.datetime")) {          // GPS-Zeit -> Systemuhr
    time_t t;
    if (parseIso(val.as<const char *>(), &t) && llabs((long long)(t - time(nullptr))) > 2) {
      struct timeval tv = { t, 0 };
      settimeofday(&tv, nullptr);
    }
    return;
  }
  if (!strcmp(path, "navigation.position")) {
    if (val["latitude"].is<double>())  data.lat.set(val["latitude"].as<double>());
    if (val["longitude"].is<double>()) data.lon.set(val["longitude"].as<double>());
    return;
  }
  if (!strncmp(path, "environment.tide.", 17)) {
    const char *k = path + 17;
    if      (!strcmp(k, "heightHigh"))  data.tideHeightHigh.set(val.as<double>());
    else if (!strcmp(k, "heightLow"))   data.tideHeightLow.set(val.as<double>());
    else if (!strcmp(k, "heightNow"))   data.tideHeightNow.set(val.as<double>());
    else if (!strcmp(k, "timeHigh"))    parseIso(val.as<const char *>(), &data.tideTimeHigh);
    else if (!strcmp(k, "timeLow"))     parseIso(val.as<const char *>(), &data.tideTimeLow);
    else if (!strcmp(k, "stationName")) {
      const char *s = val.as<const char *>();
      strlcpy(data.station, s ? s : "", sizeof(data.station));
    }
    return;
  }
  if (!val.is<double>()) return;
  double x = val.as<double>();
  if      (!strcmp(path, "environment.outside.pressure"))      data.pressure.set(x);
  else if (!strcmp(path, "environment.water.temperature"))     data.wtemp.set(x);
}

int applyDelta(JsonDocument &doc) {
  JsonArrayConst updates = doc["updates"];
  if (updates.isNull()) return 0;                      // z.B. "hello"-Nachricht
  int n = 0;
  for (JsonObjectConst u : updates)
    for (JsonObjectConst v : u["values"].as<JsonArrayConst>()) {
      applyValue(v["path"].as<const char *>(), v["value"]);
      n++;
    }
  return n;
}

void applyTideRest(JsonDocument &doc) {
  char path[64];
  for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
    snprintf(path, sizeof path, "environment.tide.%s", kv.key().c_str());
    applyValue(path, kv.value()["value"]);
  }
}
