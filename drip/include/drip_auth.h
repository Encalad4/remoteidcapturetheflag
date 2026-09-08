/*
 * =============================================================================
 *  drip_auth.h - Authentication Message (DRIP-Lite HMAC-SHA256)
 * =============================================================================
 */
#ifndef _DRIP_AUTH_H_
#define _DRIP_AUTH_H_

#include <stdint.h>

// Authentication Message didatico (cabe em 25 bytes ODID):
//
//  Offset  Size  Campo
//  0       1     Header (MsgType=0x2 nibble alto | ProtoVer=0x2 nibble baixo) = 0x22
//  1       1     AuthType = 0x0A  (DRIP-Lite HMAC-SHA256 - experimental didatico)
//  2       4     Timestamp (uint32 LE, segundos Unix desde 2019-01-01)
//  6       2     Counter do Location sendo assinado (uint16 LE)
//  8      17     HMAC-SHA256 truncado a 17 bytes (MSB)
//
//  MAC = HMAC-SHA256(key, timestamp || counter || location_encoded[25])
//
// Header (byte 0): campo padrao F3411 - nibble alto=MsgType, baixo=ProtoVer.
//   MsgType 0x2 = Authentication Message
//   ProtoVer = 2 (F3411-22a)

#define DRIP_AUTH_HEADER        0x22   // MsgType=2, ProtoVer=2
#define DRIP_AUTH_TYPE_HMAC     0x0A   // AuthType didatico
#define DRIP_MAC_LEN            17     // bytes de HMAC que cabem

#define DRIP_EPOCH_OFFSET       1546300800UL  // 2019-01-01 00:00 UTC (Unix)

// Gera o buffer de 25 bytes de Authentication Message
// @param out25      buffer de 25 bytes que sera preenchido
// @param loc_enc25  Location message ENCODED (25 bytes) que esta sendo assinada
// @param counter    contador do Location message (para casar no verificador)
// @param ts_now     timestamp agora (offset 2019-01-01), em segundos
void drip_auth_build(uint8_t out25[25],
                     const uint8_t loc_enc25[25],
                     uint16_t counter,
                     uint32_t ts_now);

// Retorna o timestamp atual offset 2019-01-01. Como o ESP nao tem RTC,
// usamos millis()/1000 + uma base fixa arbitraria (vale para a demo ja
// que a janela de frescor e configurada no viewer).
uint32_t drip_epoch_now();

#endif
