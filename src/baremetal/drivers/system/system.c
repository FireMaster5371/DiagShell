/* =========================================================================
 * system.c - Bare-metal system driver. Empty for now: the calls do nothing
 * and report failure. The real code (ACPI, PIT/TSC timing, memory map,
 * reset via keyboard controller or ACPI) goes here.
 * ========================================================================= */

#include "system.h"

int drv_system_firmware_info(DrvFirmwareInfo *info) {
    (void)info;
    return 0;
}

void *drv_system_alloc_pages(uint64_t bytes) {
    (void)bytes;
    return 0;
}

void drv_system_stall_us(uint32_t us) {
    (void)us;
}

uint64_t drv_system_time_us(void) {
    return 0;
}

void drv_system_reset(void) {
}

void drv_system_poweroff(void) {
}