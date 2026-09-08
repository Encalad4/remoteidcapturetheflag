/*
 * =============================================================================
 *  rid_sniffer.h - Scanner BLE para pacotes OpenDroneID
 * =============================================================================
 */
#ifndef _RID_SNIFFER_H_
#define _RID_SNIFFER_H_

#include <stdint.h>
#include <esp_gap_ble_api.h>
#include "uav_record.h"

void        sniffer_init();
void        sniffer_start();
void        sniffer_stop();
void        sniffer_handle_gap_event(esp_gap_ble_cb_event_t event,
                                     esp_ble_gap_cb_param_t *param);

// Lista de UAVs detectados (somente os "visiveis" recentemente)
int         sniffer_visible_count();
UavRecord*  sniffer_get(int index);         // 0..visible_count-1
void        sniffer_clear();

#endif
