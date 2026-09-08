/*
 * =============================================================================
 *  button.h - Driver do botao USER com debounce e clique longo/curto
 * =============================================================================
 */
#ifndef _BUTTON_H_
#define _BUTTON_H_

#include <stdint.h>

enum ButtonEvent {
    BTN_NONE = 0,
    BTN_SHORT_PRESS,      // < BTN_LONG_PRESS_MS
    BTN_LONG_PRESS        // >= BTN_LONG_PRESS_MS
};

void       button_init();
ButtonEvent button_poll();

#endif
