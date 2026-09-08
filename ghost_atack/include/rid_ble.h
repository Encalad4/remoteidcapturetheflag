/*
 * =============================================================================
 *  rid_ble.h - Transmissor OpenDroneID via BLE4 Legacy Advertising (NimBLE)
 * =============================================================================
 */
#ifndef _RID_BLE_H_
#define _RID_BLE_H_

#include <stdint.h>
#include "drones.h"

enum RidMsgType : uint8_t {
    RID_MSG_BASIC = 0,
    RID_MSG_LOCATION,
    RID_MSG_SYSTEM,
    RID_MSG_OPERATOR,
    RID_MSG_COUNT
};

void rid_ble_init();

/**
 * Transmite 1 mensagem OpenDroneID como o drone indicado.
 * @param drone_idx   indice em drones[]
 * @param msg_type    tipo da mensagem
 * @param msg_counter contador incremental (wrap em 255)
 */
void rid_ble_send(uint8_t drone_idx, RidMsgType msg_type, uint8_t msg_counter);

#endif
