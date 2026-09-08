/*
 * =============================================================================
 *  drip_auth.cpp - Authentication Message (DRIP-Lite HMAC-SHA256)
 * =============================================================================
 *  Usa mbedTLS (ja incluida no ESP-IDF) para HMAC-SHA256.
 * =============================================================================
 */
#include <Arduino.h>
#include <string.h>
#include <mbedtls/md.h>

#include "config.h"
#include "drip_auth.h"

static const uint8_t kHmacKey[HMAC_KEY_LEN] = HMAC_KEY_BYTES;

// Base arbitraria para simular wall-clock (a placa nao tem RTC).
// Ajuste para um timestamp proximo do dia da aula para manter "frescor".
// 1744848000 = 2025-04-17 00:00 UTC; a ideia e que o viewer tolere +/- 60s.
static const uint32_t kEpochBootApprox = 1744848000UL;

uint32_t drip_epoch_now() {
    // segundos desde Unix epoch aproximados + diferenca desde o boot
    uint32_t unix_secs = kEpochBootApprox + (millis() / 1000);
    return unix_secs - DRIP_EPOCH_OFFSET;
}

void drip_auth_build(uint8_t out25[25],
                     const uint8_t loc_enc25[25],
                     uint16_t counter,
                     uint32_t ts_now) {
    // ---- Cabecalho do Auth Message ----
    memset(out25, 0, 25);
    out25[0] = DRIP_AUTH_HEADER;       // MsgType=2, ProtoVer=2
    out25[1] = DRIP_AUTH_TYPE_HMAC;    // AuthType didatico
    out25[2] = (uint8_t)(ts_now & 0xFF);
    out25[3] = (uint8_t)((ts_now >> 8) & 0xFF);
    out25[4] = (uint8_t)((ts_now >> 16) & 0xFF);
    out25[5] = (uint8_t)((ts_now >> 24) & 0xFF);
    out25[6] = (uint8_t)(counter & 0xFF);
    out25[7] = (uint8_t)((counter >> 8) & 0xFF);

    // ---- Dados cobertos pela assinatura ----
    //   buffer = ts(4) || counter(2) || location_encoded(25)  = 31 bytes
    uint8_t msg[31];
    memcpy(&msg[0], &out25[2], 4);   // timestamp LE
    memcpy(&msg[4], &out25[6], 2);   // counter LE
    memcpy(&msg[6], loc_enc25, 25);

    // ---- HMAC-SHA256 ----
    const mbedtls_md_info_t* md_info =
        mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);

    uint8_t full_mac[32];
    mbedtls_md_hmac(md_info, kHmacKey, HMAC_KEY_LEN,
                    msg, sizeof(msg), full_mac);

    // ---- Trunca para 17 bytes e coloca nos offsets 8..24 ----
    memcpy(&out25[8], full_mac, DRIP_MAC_LEN);
}
