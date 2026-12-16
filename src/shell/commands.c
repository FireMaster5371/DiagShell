/* =========================================================================
 * commands.c - Shell commands. "exit" gives control back to the firmware
 * setup. Only api.h and the console are used here, never firmware headers.
 * ========================================================================= */

#include "api.h"
#include "console.h"
#include "commands.h"

#define COLOR_TITLE   0x00FFCC33U
#define COLOR_HEADER  0x0066CCFFU
#define COLOR_LABEL   0x00AAAAAAU
#define COLOR_VALUE   0x0066FF66U
#define COLOR_TEXT    0x00CCCCCCU
#define COLOR_ERROR   0x00FF5555U
#define COLOR_WARNING 0x00FFAA00U
#define COLOR_MUTED   0x00888888U
#define COLOR_WHITE   0x00FFFFFFU

static int str_eq(const char *a, const char *b) {
    while (*a && *b) {
        if (*a != *b) return 0;
        a++;
        b++;
    }
    return *a == *b;
}

/* Shows the message on screen for one frame, so it is visible before a reset or exit */
static void flush_frame(void) {
    console_render(video_backbuffer(), video_width(), video_height(), 0);
    video_present();
}

static void cmd_help(void) {
    console_print("Commands:\n", COLOR_HEADER);
    console_print("  help     - Show available commands\n", COLOR_TEXT);
    console_print("  sysinfo  - Display GOP, ACPI, firmware and controller info\n", COLOR_TEXT);
    console_print("  bench    - Measure screen copy speed (FPS)\n", COLOR_TEXT);
    console_print("  clear    - Clear terminal screen\n", COLOR_TEXT);
    console_print("  reboot   - Reset system\n", COLOR_TEXT);
    console_print("  exit     - Leave the shell and return to firmware setup\n", COLOR_TEXT);
}

/* "label : DETECTED" or "label : NOT FOUND" */
static void detected_line(const char *label, int present) {
    console_print(label, COLOR_LABEL);
    console_print(present ? "DETECTED\n" : "NOT FOUND\n", COLOR_VALUE);
}

static void cmd_sysinfo(void) {
    SystemInfo si;

    console_print("--- Hardware & Runtime Diagnostics ---\n", COLOR_TITLE);
    if (!system_get_info(&si)) {
        console_print("System info unavailable\n", COLOR_ERROR);
        return;
    }

    console_print("Firmware           : ", COLOR_LABEL);
    console_print(si.firmware_vendor, COLOR_VALUE);
    console_print(" (rev ", COLOR_MUTED);
    console_print_hex(si.firmware_rev, COLOR_VALUE);
    console_print(")\n", COLOR_MUTED);

    console_print("GOP Resolution     : ", COLOR_LABEL);
    console_print_uint(si.gop_width, COLOR_VALUE);
    console_putc('x', COLOR_VALUE);
    console_print_uint(si.gop_height, COLOR_VALUE);
    console_print(" (pitch ", COLOR_MUTED);
    console_print_uint(si.gop_pitch, COLOR_VALUE);
    console_print(")\n", COLOR_MUTED);

    console_print("ACPI RSDP          : ", COLOR_LABEL);
    if (si.acpi_rsdp) {
        console_print_hex(si.acpi_rsdp, COLOR_VALUE);
        console_putc('\n', COLOR_TEXT);
    } else {
        console_print("NOT FOUND\n", COLOR_ERROR);
    }

    detected_line("PCI Intel HDA      : ", si.audio_hda_present);
    detected_line("PCI USB xHCI (3.0) : ", si.usb_xhci_present);
    detected_line("PCI USB EHCI (2.0) : ", si.usb_ehci_present);
}

#define BENCH_FRAMES  30U
#define BENCH_MAX_US  5000000U   /* stop after 5 s on very slow screens */
#define BENCH_TARGET_FPS 60U

/* Prints a duration in microseconds as "X.Y ms" */
static void print_ms(uint64_t us, uint32_t color) {
    console_print_uint(us / 1000U, color);
    console_putc('.', color);
    console_print_uint((us % 1000U) / 100U, color);
    console_print(" ms", color);
}

/* Display driver test: clears the back buffer and copies it to the screen
 * several times, and times both steps. A frame costs "clear + present". */
static void cmd_bench(void) {
    uint32_t *buf = video_backbuffer();
    uint32_t pixels = video_width() * video_height();
    uint64_t fill_us = 0;
    uint64_t present_us = 0;
    uint64_t start;
    uint32_t frames = 0;
    uint32_t f;
    uint32_t i;

    console_print("--- Display Benchmark ---\n", COLOR_TITLE);

    start = time_now_us();      /* first call calibrates the timer */
    for (f = 0; f < BENCH_FRAMES; f++) {
        uint32_t color = 0x00010101U * (f * 4U);   /* slow grey ramp, no flashing */
        uint64_t t0 = time_now_us();
        for (i = 0; i < pixels; i++) buf[i] = color;
        uint64_t t1 = time_now_us();
        video_present();
        uint64_t t2 = time_now_us();

        fill_us += t1 - t0;
        present_us += t2 - t1;
        frames++;
        if (t2 - start > BENCH_MAX_US) break;
    }

    if (frames == 0 || fill_us + present_us == 0) {
        console_print("Timer unavailable\n", COLOR_ERROR);
        return;
    }

    {
        uint64_t fill_avg = fill_us / frames;
        uint64_t present_avg = present_us / frames;
        uint64_t frame_avg = fill_avg + present_avg;
        uint64_t fps = 1000000U / (frame_avg ? frame_avg : 1U);

        console_print("Resolution        : ", COLOR_LABEL);
        console_print_uint(video_width(), COLOR_VALUE);
        console_putc('x', COLOR_VALUE);
        console_print_uint(video_height(), COLOR_VALUE);
        console_print(" (", COLOR_MUTED);
        console_print_uint(frames, COLOR_VALUE);
        console_print(" frames)\n", COLOR_MUTED);

        console_print("Back buffer clear : ", COLOR_LABEL);
        print_ms(fill_avg, COLOR_VALUE);
        console_putc('\n', COLOR_TEXT);

        console_print("Screen copy       : ", COLOR_LABEL);
        print_ms(present_avg, COLOR_VALUE);
        console_putc('\n', COLOR_TEXT);

        console_print("Max frame rate    : ", COLOR_LABEL);
        console_print_uint(fps, COLOR_VALUE);
        console_print(" FPS\n", COLOR_VALUE);

        console_print("Result            : ", COLOR_LABEL);
        if (fps >= BENCH_TARGET_FPS) {
            console_print("OK (60 FPS reached)\n", COLOR_VALUE);
        } else {
            console_print("SLOW (below 60 FPS)\n", COLOR_ERROR);
        }
    }
}

int shell_execute_command(const char *cmd) {
    if (!cmd || cmd[0] == '\0') return 0;

    if (str_eq(cmd, "help")) {
        cmd_help();
    } else if (str_eq(cmd, "clear")) {
        console_clear();
    } else if (str_eq(cmd, "sysinfo")) {
        cmd_sysinfo();
    } else if (str_eq(cmd, "bench")) {
        cmd_bench();
    } else if (str_eq(cmd, "reboot")) {
        console_print("Rebooting system...\n", COLOR_ERROR);
        flush_frame();
        system_reboot();
    } else if (str_eq(cmd, "exit")) {
        console_print("Returning to firmware setup...\n", COLOR_WARNING);
        flush_frame();
        return 1;
    } else {
        console_print("Unknown command: ", COLOR_ERROR);
        console_print(cmd, COLOR_WHITE);
        console_print(" (type 'help')\n", COLOR_MUTED);
    }
    return 0;
}