#ifndef API_H
#define API_H

/* =========================================================================
 * api.h - The ONLY interface between the game/shell and the
 * hardware layer. Implementations live in src/firmware/<name>/ and
 * src/baremetal/.
 * Nothing above this header may include firmware headers or touch hardware.
 * ========================================================================= */

#include <stdint.h>

/* --- Video ------------------------------------------------------------- */
/* Returns 1 on success, 0 if no usable display was found. */
int       video_init(void);
/* Screen size in pixels, as chosen by the firmware (valid after video_init) */
uint32_t  video_width(void);
uint32_t  video_height(void);
/* 32-bit pixels, 0x00RRGGBB, video_width() x video_height() */
uint32_t *video_backbuffer(void);
/* Copies the back buffer to the screen (same size, no scaling) */
void      video_present(void);

/* Diagnostics: how the back buffer is copied to the screen. video_present()
 * uses the best method; video_present_with() lets a benchmark compare them. */
typedef enum {
    PRESENT_REP_MOVSQ   = 0,   /* classic string copy */
    PRESENT_NONTEMPORAL = 1    /* SSE2 streaming stores, 64 bytes per step */
} PresentMethod;
void        video_present_with(PresentMethod method);
/* Multi-line report: how the CPU maps the framebuffer (UC / WC / WB...) */
const char *video_memtype_report(void);
/* Maps the framebuffer write-combining (1) or restores it (0). Returns a
 * status line: "OK..." on success, "Refused..." / "Failed..." otherwise. */
const char *video_set_wc(int enable);

/* video_init() tries to enable write-combining by itself. If a safety check
 * refuses, the framebuffer stays uncached (it works, only slowly).
 * video_wc_active() tells which case it is, video_wc_status() says why. */
int         video_wc_active(void);
const char *video_wc_status(void);

/* Measures how fast the back buffer reaches the screen, in MB/s (average of
 * several copies). Clears the back buffer to black. */
uint32_t    video_measure_mbs(void);

/* Gives the framebuffer back to the firmware as it was found. Call it before
 * leaving the application (exit, reboot). Safe to call at any time. */
void        video_shutdown(void);

/* --- Input ------------------------------------------------------------- */
/* Reads pending key presses into the platform queue. Call once per frame. */
void      input_poll(void);
/* Pops one character from the queue. Returns 1 if *out was filled. */
int       input_pop_char(char *out);

/* --- Time -------------------------------------------------------------- */
/* Waits until the next frame (about 60 Hz). */
void      time_wait_frame(void);
void      time_udelay(uint32_t us);
/* Monotonic clock in microseconds. The first call takes ~50 ms (calibration). */
uint64_t  time_now_us(void);

/* --- System ------------------------------------------------------------ */
void      system_reboot(void);
void      system_shutdown(void);

/* --- System info (read-only, gathered from firmware) ------------------- */
#define SYSINFO_VENDOR_MAX 48
typedef struct {
    uint32_t gop_width;                     /* Screen mode in pixels, 0 if no GOP */
    uint32_t gop_height;
    uint32_t gop_pitch;                     /* Pixels per scan line */
    uint64_t acpi_rsdp;                     /* ACPI RSDP address, 0 if not found */
    uint32_t firmware_rev;                  /* Firmware vendor revision */
    char     firmware_vendor[SYSINFO_VENDOR_MAX];  /* ASCII, NUL-terminated */
    int      usb_xhci_present;              /* USB 3.0 (xHCI) controller found: 1 or 0 */
    int      usb_ehci_present;              /* USB 2.0 (EHCI) controller found: 1 or 0 */
    int      audio_hda_present;             /* Intel HDA audio controller found: 1 or 0 */
} SystemInfo;
/* Fills *out. Returns 1 on success. Call after video_init(). */
int       system_get_info(SystemInfo *out);

/* Device probes: each returns 1 if the device is present, 0 if not */
int       usb_xhci_present(void);
int       usb_ehci_present(void);
int       audio_hda_present(void);
int       keyboard_present(void);

#endif