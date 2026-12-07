// Minimaler Arduino-Ersatz, damit ui.cpp/signalk.cpp auf dem PC kompilieren
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef __cplusplus
extern "C++" {
uint32_t millis();
}
#endif
