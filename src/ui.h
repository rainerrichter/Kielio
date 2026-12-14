// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <lvgl.h>

enum UiPage { UI_NAVIGATION, UI_BATTERIES, UI_ENGINES, UI_TANKS, UI_OVERVIEW, UI_PAGE_COUNT };
enum UiLanguage { UI_DE, UI_EN };

// Display language. Set it before uiBuild()/uiBuildSetup(); the normal UI is not
// rebuilt at runtime (a language change restarts the device).
void uiSetLanguage(UiLanguage language);
UiLanguage uiGetLanguage();

void uiSetPage(UiPage page);
UiPage uiGetPage();

// Oberflaeche aufbauen (unter LVGL-Lock aufrufen). Startet einen 500-ms-Timer,
// der die Anzeige aus `data` aktualisiert.
void uiBuild();

// Anzeige sofort aus `data` aktualisieren (macht der Timer auch selbst)
void uiRefresh();

// Tag-/Nachtmodus setzen bzw. abfragen
void uiSetNight(bool night);
bool uiIsNight();

// Vom Hauptprogramm bereitzustellen: Hintergrundbeleuchtung ein/aus
void uiSetBacklight(bool on);

// Application handles these outside LVGL callbacks.
void uiRequestSetup();
void uiRequestRestart();
void uiRequestLanguage(UiLanguage language);
void uiBuildSetup(const char *ssid, const char *password);
