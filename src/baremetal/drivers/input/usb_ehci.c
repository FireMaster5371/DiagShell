/* =========================================================================
 * usb_ehci.c - Bare-metal EHCI (USB 2.0) driver. Empty for now: reports
 * no controller. The real code (PCI scan, capability and operational
 * registers, async and periodic schedules) goes here.
 * ========================================================================= */

#include "usb_ehci.h"

int drv_usb_ehci_present(void) {
    return 0;
}
