/* =========================================================================
 * platform.c - Implementation of api.h on top of the drivers. It contains
 * no UEFI code: every hardware access goes through drv_* functions from
 * src/baremetal/drivers/, implemented for UEFI in uefi_drivers.c.
 * ========================================================================= */

#include <stddef.h>
#include <emmintrin.h>     /* SSE2 streaming stores (part of the x86-64 baseline) */
#include "api.h"
#include "memtype.h"
#include "drivers/display/display.h"
#include "drivers/input/input.h"
#include "drivers/system/system.h"
#include "drivers/input/usb_xhci.h"
#include "drivers/input/usb_ehci.h"
#include "drivers/audio/audio.h"

void *memset(void *dst, int value, size_t n);

static uint32_t *g_backbuffer = NULL;
static uint32_t *g_fb = NULL;      /* Linear framebuffer from the display driver */
static uint32_t  g_fb_w = 0;
static uint32_t  g_fb_h = 0;
static uint32_t  g_fb_stride = 0;  /* In pixels */
static int       g_fb_swap_rb = 0; /* 1 if pixels are RGB instead of BGR */

/* Write-combining state (see video_set_wc) */
static int       g_wc_active = 0;
static char      g_wc_msg[96] = "not tried";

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

    /* Try write-combining first: the clear below and every later copy are then
     * fast. If a safety check refuses, the screen simply stays uncached. */
    (void)video_set_wc(1);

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

/* Method used by video_present(). Change it here if the benchmark shows that
 * the other one is faster on the target machines. */
#define DEFAULT_PRESENT_METHOD PRESENT_NONTEMPORAL

/* Row copy using 64-bit string moves (UEFI guarantees DF=0). */
static inline void copy_row_fast(volatile uint32_t *dst_v, const uint32_t *src, uint32_t count) {
    uint32_t *dst = (uint32_t *)dst_v;
    uint64_t qwords = count / 2U;
    __asm__ volatile("rep movsq" : "+D"(dst), "+S"(src), "+c"(qwords) : : "memory");
    if (count & 1U) {
        *dst = *src;
    }
}

/* Row copy with SSE2 streaming stores: full 64-byte bursts that bypass the
 * cache. This is what lets write-combining memory (the usual framebuffer
 * mapping) reach its full speed. Falls back to rep movsq if dst is not
 * 16-byte aligned. Call _mm_sfence() once after the last row. */
static inline void copy_row_nt(volatile uint32_t *dst_v, const uint32_t *src, uint32_t count) {
    uint32_t *dst = (uint32_t *)dst_v;
    uint32_t i = 0;

    if (((uintptr_t)dst & 15U) != 0U) {
        copy_row_fast(dst_v, src, count);
        return;
    }

    for (; i + 16U <= count; i += 16U) {
        __m128i a = _mm_loadu_si128((const __m128i *)(const void *)(src + i));
        __m128i b = _mm_loadu_si128((const __m128i *)(const void *)(src + i + 4U));
        __m128i c = _mm_loadu_si128((const __m128i *)(const void *)(src + i + 8U));
        __m128i d = _mm_loadu_si128((const __m128i *)(const void *)(src + i + 12U));
        _mm_stream_si128((__m128i *)(void *)(dst + i), a);
        _mm_stream_si128((__m128i *)(void *)(dst + i + 4U), b);
        _mm_stream_si128((__m128i *)(void *)(dst + i + 8U), c);
        _mm_stream_si128((__m128i *)(void *)(dst + i + 12U), d);
    }
    for (; i + 4U <= count; i += 4U) {
        _mm_stream_si128((__m128i *)(void *)(dst + i),
                         _mm_loadu_si128((const __m128i *)(const void *)(src + i)));
    }
    for (; i < count; i++) {
        dst[i] = src[i];
    }
}

/* Row copy with R/B swap for RGB framebuffers (branch hoisted out of the pixel loop). */
static void copy_row_swap(volatile uint32_t *dst_v, const uint32_t *src, uint32_t count) {
    uint32_t *dst = (uint32_t *)dst_v;
    uint32_t x;
    for (x = 0; x < count; x++) {
        uint32_t c = src[x];
        dst[x] = (c & 0xFF00FF00U) | ((c & 0x00FF0000U) >> 16) | ((c & 0x000000FFU) << 16);
    }
}

void video_present_with(PresentMethod method) {
    uint32_t y;

    for (y = 0; y < g_fb_h; y++) {
        volatile uint32_t *dst = &g_fb[y * g_fb_stride];
        const uint32_t *src = &g_backbuffer[y * g_fb_w];
        if (g_fb_swap_rb) {
            copy_row_swap(dst, src, g_fb_w);
        } else if (method == PRESENT_NONTEMPORAL) {
            copy_row_nt(dst, src, g_fb_w);
        } else {
            copy_row_fast(dst, src, g_fb_w);
        }
    }
    _mm_sfence();   /* make the streaming stores globally visible */
}

void video_present(void) {
    video_present_with(DEFAULT_PRESENT_METHOD);
}

const char *video_memtype_report(void) {
    return memtype_report((uint64_t)(uintptr_t)g_fb);
}

const char *video_set_wc(int enable) {
    uint64_t size = (uint64_t)g_fb_stride * g_fb_h * 4U;
    const char *msg = memtype_set_wc((uint64_t)(uintptr_t)g_fb, size, enable);
    uint32_t i;

    /* memtype reuses its message buffer: keep our own copy of the last status */
    for (i = 0; msg[i] && i < sizeof(g_wc_msg) - 1U; i++) g_wc_msg[i] = msg[i];
    g_wc_msg[i] = '\0';

    if (msg[0] == 'O' && msg[1] == 'K') {
        g_wc_active = enable ? 1 : 0;
    }
    return g_wc_msg;
}

int video_wc_active(void) {
    return g_wc_active;
}

const char *video_wc_status(void) {
    return g_wc_msg;
}

void video_shutdown(void) {
    if (g_wc_active) {
        (void)video_set_wc(0);
    }
}

#define MEASURE_FRAMES    8U
#define MEASURE_MAX_US    1000000U   /* stop after 1 s when the screen is very slow */

uint32_t video_measure_mbs(void) {
    uint64_t bytes = (uint64_t)g_fb_w * g_fb_h * 4U;
    uint64_t total = 0;
    uint64_t start;
    uint32_t n = 0;

    if (!g_backbuffer || bytes == 0) return 0;

    memset(g_backbuffer, 0, (size_t)bytes);       /* black frames: nothing visible */
    (void)drv_system_time_us();                   /* first call calibrates the clock */
    video_present();                              /* warm-up copy, not timed */

    start = drv_system_time_us();
    while (n < MEASURE_FRAMES) {
        uint64_t t0 = drv_system_time_us();
        video_present();
        uint64_t t1 = drv_system_time_us();
        total += t1 - t0;
        n++;
        if (t1 - start > MEASURE_MAX_US) break;
    }
    /* 1 byte per microsecond = 1 MB/s */
    return total ? (uint32_t)((bytes * n) / total) : 0;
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

/* One frame every 16667 us (60 Hz), whatever the time spent drawing: the
 * wait runs up to a deadline, not for a fixed duration. */
#define FRAME_US 16667U

static uint64_t g_next_frame_us = 0;
static int      g_frame_clock_started = 0;

void time_wait_frame(void) {
    uint64_t now = drv_system_time_us();

    if (!g_frame_clock_started) {
        g_frame_clock_started = 1;
        g_next_frame_us = now;
    }
    g_next_frame_us += FRAME_US;

    if (now >= g_next_frame_us) {
        /* Late. Do not wait; if we are more than a frame behind (a long
         * command, a slow screen), restart the schedule instead of running
         * several frames back to back to catch up. */
        if (now - g_next_frame_us >= FRAME_US) {
            g_next_frame_us = now;
        }
        return;
    }

    while ((now = drv_system_time_us()) < g_next_frame_us) {
        uint64_t left = g_next_frame_us - now;
        drv_system_stall_us(left > 1000U ? 1000U : (uint32_t)left);
    }
}

uint64_t time_now_us(void) {
    return drv_system_time_us();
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