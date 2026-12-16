/* =========================================================================
 * commands.c - Shell commands. "exit" gives control back to the firmware
 * setup. Only api.h and the console are used here, never firmware headers.
 * ========================================================================= */

#include <stddef.h>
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
    console_print("  bench    - Measure screen copy speed (MB/s)\n", COLOR_TEXT);
    console_print("  memtype  - Show how the CPU maps the framebuffer (UC/WC/WB)\n", COLOR_TEXT);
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
#define BENCH_MAX_US  2000000U   /* each test stops after 2 s on very slow screens */

void *memcpy(void *dst, const void *src, size_t n);

/* Prints a rate in MB/s (1 byte per microsecond = 1 MB/s), or GB/s above 1000 */
static void print_rate(uint64_t bytes, uint64_t us, uint32_t color) {
    uint64_t mbs = us ? bytes / us : 0;

    if (mbs >= 1000U) {
        console_print_uint(mbs / 1000U, color);
        console_putc('.', color);
        console_print_uint((mbs % 1000U) / 100U, color);
        console_print(" GB/s", color);
    } else {
        console_print_uint(mbs, color);
        console_print(" MB/s", color);
    }
}

/* Prints " (X.Y ms per frame)" */
static void print_ms_per_frame(uint64_t us, uint32_t color) {
    console_print("  (", COLOR_MUTED);
    console_print_uint(us / 1000U, color);
    console_putc('.', color);
    console_print_uint((us % 1000U) / 100U, color);
    console_print(" ms/frame)", COLOR_MUTED);
}

/* Times video_present_with(method) over several frames. Returns the average
 * duration of one copy in microseconds. */
static uint64_t bench_present(PresentMethod method) {
    uint64_t total = 0;
    uint32_t n = 0;
    uint64_t start = time_now_us();

    while (n < BENCH_FRAMES) {
        uint64_t t0 = time_now_us();
        video_present_with(method);
        uint64_t t1 = time_now_us();
        total += t1 - t0;
        n++;
        if (t1 - start > BENCH_MAX_US) break;
    }
    return n ? total / n : 0;
}

/* Reference speed: plain RAM to RAM copy of half of the back buffer */
static uint64_t bench_ram(uint64_t *bytes_out) {
    uint8_t *buf = (uint8_t *)video_backbuffer();
    size_t half = ((size_t)video_width() * video_height() * 4U / 2U) & ~(size_t)63U;
    uint64_t total = 0;
    uint32_t n;

    for (n = 0; n < BENCH_FRAMES; n++) {
        uint64_t t0 = time_now_us();
        memcpy(buf + half, buf, half);
        total += time_now_us() - t0;
    }
    *bytes_out = half;
    return total / BENCH_FRAMES;
}

/* Display driver benchmark: how fast can the back buffer reach the screen? */
static void cmd_bench(void) {
    uint32_t *buf = video_backbuffer();
    uint32_t pixels = video_width() * video_height();
    uint64_t frame_bytes = (uint64_t)pixels * 4U;
    uint64_t ram_bytes = 0;
    uint64_t ram_us, rep_us, nt_us;
    uint32_t i;

    console_print("--- Display Benchmark ---\n", COLOR_TITLE);

    /* Varied content, so nothing can be optimised away by the hardware */
    for (i = 0; i < pixels; i++) buf[i] = 0x00010101U * ((i >> 10) & 0xFFU);

    time_now_us();                              /* first call calibrates the timer */
    ram_us = bench_ram(&ram_bytes);
    rep_us = bench_present(PRESENT_REP_MOVSQ);
    nt_us  = bench_present(PRESENT_NONTEMPORAL);

    if (rep_us == 0 && nt_us == 0) {
        console_print("Timer unavailable\n", COLOR_ERROR);
        return;
    }

    console_print("Resolution        : ", COLOR_LABEL);
    console_print_uint(video_width(), COLOR_VALUE);
    console_putc('x', COLOR_VALUE);
    console_print_uint(video_height(), COLOR_VALUE);
    console_print(" (", COLOR_MUTED);
    console_print_uint(frame_bytes / 1024U, COLOR_VALUE);
    console_print(" KiB/frame)\n", COLOR_MUTED);

    console_print("RAM -> RAM        : ", COLOR_LABEL);
    print_rate(ram_bytes, ram_us, COLOR_VALUE);
    console_putc('\n', COLOR_TEXT);

    console_print("Screen, rep movsq : ", COLOR_LABEL);
    print_rate(frame_bytes, rep_us, COLOR_VALUE);
    print_ms_per_frame(rep_us, COLOR_VALUE);
    console_putc('\n', COLOR_TEXT);

    console_print("Screen, streaming : ", COLOR_LABEL);
    print_rate(frame_bytes, nt_us, COLOR_VALUE);
    print_ms_per_frame(nt_us, COLOR_VALUE);
    console_putc('\n', COLOR_TEXT);

    console_print("Framebuffer memory:\n", COLOR_LABEL);
    console_print(video_memtype_report(), COLOR_TEXT);
}

static void cmd_memtype(void) {
    console_print("--- Framebuffer memory type ---\n", COLOR_TITLE);
    console_print(video_memtype_report(), COLOR_TEXT);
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
    } else if (str_eq(cmd, "memtype")) {
        cmd_memtype();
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