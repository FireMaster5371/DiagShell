/* =========================================================================
 * platform.c - Implementation of api.h on top of the drivers. It contains
 * no UEFI code: every hardware access goes through drv_* functions from
 * src/baremetal/drivers/, implemented for UEFI in uefi_drivers.c.
 * ========================================================================= */

#include <stddef.h>
#include "api.h"
#include "drivers/display/display.h"
#include "drivers/input/input.h"
#include "drivers/system/system.h"
#include "drivers/input/usb_xhci.h"
#include "drivers/input/usb_ehci.h"
#include "drivers/audio/audio.h"

static uint32_t *g_backbuffer = NULL;
static uint32_t *g_fb = NULL;      /* Linear framebuffer from the display driver */
static uint32_t  g_fb_w = 0;
static uint32_t  g_fb_h = 0;
static uint32_t  g_fb_stride = 0;  /* In pixels */
static int       g_fb_swap_rb = 0; /* 1 if pixels are RGB instead of BGR */

/* Key queue filled by input_poll() */
#define KEY_QUEUE_SIZE 64U
static char     g_key_queue[KEY_QUEUE_SIZE];
static uint32_t g_key_head = 0;
static uint32_t g_key_tail = 0;

/* ------------------------------------------------------------------ video */

int video_init(void) {
    DrvDisplayMode mode;
    uint32_t x, y;

    if (!drv_display_init(&mode)) return 0;
    if (mode.width == 0 || mode.height == 0 || !mode.framebuffer) return 0;

    g_fb = mode.framebuffer;
    g_fb_w = mode.width;
    g_fb_h = mode.height;
    g_fb_stride = mode.pitch;
    g_fb_swap_rb = mode.swap_rb;

    /* Back buffer in RAM, same size as the screen: one linear copy per frame */
    g_backbuffer = (uint32_t *)drv_system_alloc_pages((uint64_t)g_fb_w * g_fb_h * 4U);
    if (!g_backbuffer) return 0;

    /* Clear the whole screen once (borders stay black) */
    for (y = 0; y < g_fb_h; y++) {
        for (x = 0; x < g_fb_w; x++) {
            g_fb[y * g_fb_stride + x] = 0;
        }
    }

    return 1;
}

uint32_t video_width(void) {
    return g_fb_w;
}

uint32_t video_height(void) {
    return g_fb_h;
}

uint32_t *video_backbuffer(void) {
    return g_backbuffer;
}

void video_present(void) {
    uint32_t x, y;

    for (y = 0; y < g_fb_h; y++) {
        volatile uint32_t *dst = &g_fb[y * g_fb_stride];
        const uint32_t *src = &g_backbuffer[y * g_fb_w];
        for (x = 0; x < g_fb_w; x++) {
            uint32_t c = src[x];
            if (g_fb_swap_rb) {
                /* RGB framebuffer: swap R and B */
                c = (c & 0xFF00FF00U) | ((c & 0x00FF0000U) >> 16) | ((c & 0x000000FFU) << 16);
            }
            dst[x] = c;
        }
    }
}

/* ------------------------------------------------------------------ input */

static void key_push(char c) {
    uint32_t next = (g_key_head + 1U) % KEY_QUEUE_SIZE;
    if (next == g_key_tail) return;   /* queue full: drop the key */
    g_key_queue[g_key_head] = c;
    g_key_head = next;
}

void input_poll(void) {
    char c;
    while (drv_keyboard_read(&c)) {
        key_push(c);
    }
}

int input_pop_char(char *out) {
    if (g_key_head == g_key_tail) return 0;
    *out = g_key_queue[g_key_tail];
    g_key_tail = (g_key_tail + 1U) % KEY_QUEUE_SIZE;
    return 1;
}

/* ------------------------------------------------------------------- time */

void time_wait_frame(void) {
    drv_system_stall_us(16667U);   /* 60 Hz */
}

void time_udelay(uint32_t us) {
    drv_system_stall_us(us);
}

/* ------------------------------------------------------------------- info */

int usb_xhci_present(void) {
    return drv_usb_xhci_present();
}

int usb_ehci_present(void) {
    return drv_usb_ehci_present();
}

int keyboard_present(void) {
    return drv_keyboard_present();
}

int audio_hda_present(void) {
    return drv_audio_hda_present();
}

int system_get_info(SystemInfo *out) {
    DrvFirmwareInfo fw;
    uint32_t i;

    if (!out) return 0;

    out->gop_width = g_fb_w;
    out->gop_height = g_fb_h;
    out->gop_pitch = g_fb_stride;

    if (!drv_system_firmware_info(&fw)) return 0;

    out->firmware_rev = fw.firmware_rev;
    out->acpi_rsdp = fw.acpi_rsdp;
    for (i = 0; i < SYSINFO_VENDOR_MAX - 1U && fw.firmware_vendor[i] != '\0'; i++) {
        out->firmware_vendor[i] = fw.firmware_vendor[i];
    }
    out->firmware_vendor[i] = '\0';

    out->usb_xhci_present = drv_usb_xhci_present();
    out->usb_ehci_present = drv_usb_ehci_present();
    out->audio_hda_present = drv_audio_hda_present();
    return 1;
}

/* ----------------------------------------------------------------- system */

void system_reboot(void) {
    drv_system_reset();
    for (;;) __asm__ volatile("hlt");
}

void system_shutdown(void) {
    drv_system_poweroff();
    for (;;) __asm__ volatile("hlt");
}