#include "signalk.h"
#include "data.h"
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <sys/time.h>

const char *const SK_SUB_PATHS[] = {
  "environment.tide.*",
  "environment.depth.belowTransducer",
  "navigation.speedOverGround",
  "navigation.courseOverGroundTrue",
  "environment.wind.speedApparent",
  "environment.wind.angleApparent",
  "environment.outside.pressure",
  "environment.water.temperature",
  "navigation.position",
  "navigation.datetime",
};
const size_t SK_SUB_PATH_COUNT = sizeof(SK_SUB_PATHS) / sizeof(SK_SUB_PATHS[0]);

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
  if (!path || val.isNull()) return;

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
  if      (!strcmp(path, "environment.depth.belowTransducer")) data.depth.set(x);
  else if (!strcmp(path, "navigation.speedOverGround"))        data.sog.set(x);
  else if (!strcmp(path, "navigation.courseOverGroundTrue"))   data.cog.set(x);
  else if (!strcmp(path, "environment.wind.speedApparent"))    data.aws.set(x);
  else if (!strcmp(path, "environment.wind.angleApparent"))    data.awa.set(x);
  else if (!strcmp(path, "environment.outside.pressure"))      data.pressure.set(x);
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
