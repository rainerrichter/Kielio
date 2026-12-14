// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <ArduinoJson.h>
#include <time.h>

// Signal K Pfade, die abonniert werden
extern const char *const SK_SUB_PATHS[];
extern const size_t SK_SUB_PATH_COUNT;

// ISO-8601 ("2026-12-07T05:32:00.000Z", auch mit +01:00) -> Unix-Zeit UTC
bool parseIso(const char *s, time_t *out);

// Einen Signal K Wert in BoatData uebernehmen (unter LVGL-Lock aufrufen)
void applyValue(const char *path, JsonVariantConst val);

// Komplette Delta-Nachricht verarbeiten; liefert Anzahl uebernommener Werte
int applyDelta(JsonDocument &doc);

// Antwort von GET /signalk/v1/api/vessels/self/environment/tide verarbeiten
void applyTideRest(JsonDocument &doc);
