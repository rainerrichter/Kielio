// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#include "device_settings.h"
#include <Preferences.h>
#include <esp_random.h>

namespace kielio {
bool loadSettings(DeviceSettings &settings) {
  Preferences prefs;
  if (!prefs.begin("kielio", true)) return false;
  size_t size = prefs.getBytesLength("settings");
  if (!size || size > MAX_SETTINGS_BYTES) { prefs.end(); return false; }
  std::string json(size, '\0');
  size_t read = prefs.getBytes("settings", &json[0], size);
  prefs.end();
  return read == size && decodeSettings(json.data(), json.size(), settings);
}
bool storeSettings(const DeviceSettings &settings) {
  if (validateSettings(settings, true)) return false;
  std::string json = encodeSettings(settings);
  if (json.size() > MAX_SETTINGS_BYTES) return false;
  Preferences prefs;
  if (!prefs.begin("kielio", false)) return false;
  bool ok = prefs.putBytes("settings", json.data(), json.size()) == json.size();
  prefs.end();
  return ok;
}
void ensureDeviceIdentity(DeviceSettings &s) {
  if (!validClientId(s.clientId)) {
    uint8_t bytes[16]; esp_fill_random(bytes, sizeof bytes);
    bytes[6] = (bytes[6] & 15) | 0x40; bytes[8] = (bytes[8] & 63) | 0x80;
    char id[37];
    snprintf(id, sizeof id, "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
      bytes[0],bytes[1],bytes[2],bytes[3],bytes[4],bytes[5],bytes[6],bytes[7],bytes[8],bytes[9],bytes[10],bytes[11],bytes[12],bytes[13],bytes[14],bytes[15]);
    s.clientId = id;
  }
  if (s.setupPassword.size() < 12) {
    const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
    uint8_t bytes[16]; esp_fill_random(bytes, sizeof bytes); s.setupPassword.clear();
    for (uint8_t byte : bytes) s.setupPassword += alphabet[byte % (sizeof alphabet - 1)];
  }
}
}
