#ifndef DRV_DISPLAY_H
#define DRV_DISPLAY_H

#include <stdint.h>

/* Linear framebuffer as the hardware (or the firmware) describes it */
typedef struct {
    uint32_t *framebuffer;  /* 32-bit pixels */
    uint32_t  width;        /* Visible size in pixels */
    uint32_t  height;
    uint32_t  pitch;        /* Pixels per scan line (can be larger than width) */
    int       swap_rb;      /* 1 if pixels are RGB instead of BGR */
} DrvDisplayMode;

/* Fills *mode and returns 1 on success, 0 if no display is available */
int drv_display_init(DrvDisplayMode *mode);

#endif
