// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
/* Project-local RGB driver configuration for the pinned Arduino SDK.
 * Upstream source and license: lib/esp_lcd_rgb_override/README.md.
 */
#include "sdkconfig.h"
#include "esp_idf_version.h"
#include "esp_attr.h"
#include "esp_private/gdma.h"
#include "esp_rgb_panel_override.h"

#if !CONFIG_IDF_TARGET_ESP32S3 || ESP_IDF_VERSION != ESP_IDF_VERSION_VAL(5, 3, 2)
#error "Revalidate the pinned RGB driver override before changing the ESP32 SDK"
#endif

// The precompiled Arduino SDK forces a DMA restart every VSYNC. The driver's
// normal fallback instead recovers only after missed bounce-buffer refills or
// an explicit restart request. A late forced restart can shift a single frame.
#undef CONFIG_LCD_RGB_RESTART_IN_VSYNC
#define CONFIG_LCD_RGB_RESTART_IN_VSYNC 0

static volatile uint32_t dma_reset_count;
static IRAM_ATTR esp_err_t bord_rgb_gdma_reset(gdma_channel_handle_t channel)
{
    ++dma_reset_count;
    return gdma_reset(channel);
}

uint32_t bord_rgb_dma_reset_count(void) { return dma_reset_count; }

// Count recoveries without logging or allocating memory from the ISR.
#define gdma_reset bord_rgb_gdma_reset
#include "../lib/esp_lcd_rgb_override/esp_lcd_panel_rgb.inc"
#undef gdma_reset
