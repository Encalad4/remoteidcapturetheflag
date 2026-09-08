/*
 * =============================================================================
 *  drones.h - Definicao dos 5 drones ficticios
 * =============================================================================
 */
#ifndef _DRONES_H_
#define _DRONES_H_

#include <stdint.h>
#include "config.h"
#include "opendroneid.h"

struct FakeDrone {
    const char* uas_id;        // Serial ANSI/CTA-2063-A
    const char* op_id;         // Operator ID
    float       lat_offset;    // deslocamento da base (graus)
    float       lon_offset;
    float       alt_offset_m;  // altitude acima da base (m)
    float       heading_deg;   // heading inicial 0-359
    float       speed_ms;      // m/s
    uint8_t     uas_type;      // ODID_uatype_t
    uint8_t     mac[6];        // BLE MAC unico
    float       anim_phase;    // estado interno de animacao
};

extern FakeDrone drones[NUM_DRONES];

#endif
