#ifndef _SIM_DISPLAY_H_
#define _SIM_DISPLAY_H_
#include <stdint.h>
void display_init();
void display_update(uint32_t cycles, uint32_t auth_txs);
#endif
