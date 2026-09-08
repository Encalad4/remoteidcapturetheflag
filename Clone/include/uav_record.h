/*
 * =============================================================================
 *  uav_record.h - Estrutura para UAV detectado/clonado
 * =============================================================================
 */
#ifndef _UAV_RECORD_H_
#define _UAV_RECORD_H_

#include <stdint.h>

#define UAS_ID_LEN    20   // ODID_ID_SIZE
#define OP_ID_LEN     20

// Snapshot de um UAV recebido via BLE
struct UavRecord {
    uint8_t  mac[6];             // MAC do advertiser
    int8_t   rssi;               // ultimo RSSI
    uint32_t last_seen_ms;       // millis() da ultima recepcao

    // Dados extraidos das mensagens ODID
    char     uas_id[UAS_ID_LEN + 1];   // Serial Number (Basic ID)
    char     op_id[OP_ID_LEN + 1];     // Operator ID
    uint8_t  ua_type;                  // tipo de aeronave
    bool     has_basic_id;
    bool     has_location;
    bool     has_operator;

    // Dados de Location (do Location message)
    double   lat;
    double   lon;
    float    alt_geo_m;
    float    speed_ms;
    float    heading_deg;

    uint16_t msg_count;          // quantos pacotes ODID recebidos

    bool     used;               // slot ocupado
};

#endif
