/*
 * =============================================================================
 *  display.h - TFT 0.96" ST7735 da HTIT-Tracker V1.2 (debug minimo)
 * =============================================================================
 */
#ifndef _SIM_DISPLAY_H_
#define _SIM_DISPLAY_H_

#include <stdint.h>

void display_init();
void display_update(uint32_t tx_count, uint8_t drone_idx, uint8_t msg_type_idx);

#endif
