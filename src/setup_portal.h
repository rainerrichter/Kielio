#pragma once
#include "device_settings.h"
void setupPortalBegin(kielio::DeviceSettings &settings);
bool setupPortalLoop(); // True after an acknowledged save; caller stops LCD, persists and restarts.
void setupPortalStop();
const char *setupPortalSsid();
