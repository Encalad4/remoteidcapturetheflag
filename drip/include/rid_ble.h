/*
 * =============================================================================
 *  rid_ble.h - Transmissor OpenDroneID + Authentication Message
 * =============================================================================
 */
#ifndef _RID_BLE_H_
#define _RID_BLE_H_

#include <stdint.h>

enum RidMsgSlot : uint8_t {
    SLOT_BASIC = 0,
    SLOT_LOCATION,
    SLOT_SYSTEM,
    SLOT_OPERATOR,
    SLOT_AUTH,           // <-- novo: DRIP-Lite HMAC
    SLOT_COUNT
};

void rid_ble_init();
void rid_ble_send_slot(RidMsgSlot slot, uint16_t loc_counter);

#endif
