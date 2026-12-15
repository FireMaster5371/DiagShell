/* =========================================================================
 * input.c - Bare-metal keyboard driver. Empty for now: no key is ever
 * reported and no keyboard is detected. The real code (PS/2 or USB HID)
 * goes here, and it must use keyboard_layout_map() for AZERTY.
 * ========================================================================= */

#include "input.h"

int drv_keyboard_read(char *out) {
    (void)out;
    return 0;
}

int drv_keyboard_present(void) {
    return 0;
}