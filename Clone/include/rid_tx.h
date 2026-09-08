/*
 * =============================================================================
 *  rid_tx.h - Transmissor OpenDroneID do clone (Bluedroid)
 * =============================================================================
 */
#ifndef _RID_TX_H_
#define _RID_TX_H_

#include <stdint.h>
#include "uav_record.h"

void     rid_tx_init();                  // inicializa o bluedroid
void     rid_tx_set_source(const UavRecord* src);  // define quem clonar
void     rid_tx_start();                 // comeca a advertising
void     rid_tx_stop();                  // para
bool     rid_tx_is_active();

// Chamar periodicamente para cada mensagem ODID (chame a cada TX_INTERVAL_MS)
void     rid_tx_tick();

#endif
