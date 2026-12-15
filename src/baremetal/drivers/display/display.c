/* =========================================================================
 * display.c - Bare-metal display driver. Empty for now: it reports that
 * no display is available. The real code (framebuffer or GPU) goes here.
 * ========================================================================= */

#include "display.h"

int drv_display_init(DrvDisplayMode *mode) {
    (void)mode;
    return 0;
}
