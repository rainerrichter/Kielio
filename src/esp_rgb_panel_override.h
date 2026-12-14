// SPDX-FileCopyrightText: 2026 Rainer Richter and contributors
// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Initial DMA starts plus recoveries requested by the RGB driver.
uint32_t bord_rgb_dma_reset_count(void);
#ifdef __cplusplus
}
#endif
