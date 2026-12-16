#ifndef DRV_SYSTEM_H
#define DRV_SYSTEM_H

#include <stdint.h>

/* Firmware facts gathered at boot (vendor, revision, ACPI tables) */
typedef struct {
    char     firmware_vendor[48];  /* ASCII, always NUL-terminated */
    uint32_t firmware_rev;
    uint64_t acpi_rsdp;            /* RSDP address, 0 if not found */
} DrvFirmwareInfo;

/* Fills *info and returns 1 on success */
int   drv_system_firmware_info(DrvFirmwareInfo *info);

/* Returns a block of at least 'bytes' bytes, or NULL. Contents are not zeroed. */
void *drv_system_alloc_pages(uint64_t bytes);

/* Busy-waits for 'us' microseconds */
void  drv_system_stall_us(uint32_t us);

/* Monotonic time in microseconds since the first call. Returns 0 if no timer. */
uint64_t drv_system_time_us(void);

/* Resets or powers off the machine. Neither returns. */
void  drv_system_reset(void);
void  drv_system_poweroff(void);

#endif