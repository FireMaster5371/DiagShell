/* =========================================================================
 * usb_xhci.c - Bare-metal xHCI (USB 3.0) driver. Empty for now: reports
 * no controller. The real code (PCI scan, MMIO registers, command and
 * event rings, port enumeration) goes here.
 * ========================================================================= */

#include "usb_xhci.h"

int drv_usb_xhci_present(void) {
    return 0;
}
