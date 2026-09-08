/*
 * =============================================================================
 *  display.h - TFT 0.96" ST7735 - UI do clonador
 * =============================================================================
 */
#ifndef _SIM_DISPLAY_H_
#define _SIM_DISPLAY_H_

#include <stdint.h>
#include "uav_record.h"

void display_init();

// Telas
void display_scanning(int visible_count, int selected_index,
                      const UavRecord* selected_uav);
void display_details(const UavRecord* uav, const char* prompt);
void display_transmitting(const UavRecord* src, uint32_t tx_count);
void display_stopped(const UavRecord* src);
void display_info(const char* line1, const char* line2);

#endif
