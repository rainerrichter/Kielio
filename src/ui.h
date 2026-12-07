#pragma once
#include <lvgl.h>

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
