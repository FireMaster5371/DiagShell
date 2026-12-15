/* =========================================================================
 * commands.c - Shell commands, same set as the previous project except
 * that "exit" replaces "shutdown": it gives control back to the firmware
 * setup. Only api.h and the console are used here, never firmware headers.
 * Anything whose hardware is not yet in api.h answers "not available yet".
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
    console_print("  sysinfo  - Display GOP, ACPI, firmware and volume info\n", COLOR_TEXT);
    console_print("  ls       - List files in mounted FAT16/32 image\n", COLOR_TEXT);
    console_print("  beep     - Play 440Hz test tone via Intel HDA\n", COLOR_TEXT);
    console_print("  clear    - Clear terminal screen\n", COLOR_TEXT);
    console_print("  reboot   - Reset system\n", COLOR_TEXT);
    console_print("  exit     - Leave the shell and return to firmware setup\n", COLOR_TEXT);
}

static void not_ready(const char *name) {
    console_print(name, COLOR_ERROR);
    console_print(": not available yet on this layer\n", COLOR_MUTED);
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

int shell_execute_command(const char *cmd) {
    if (!cmd || cmd[0] == '\0') return 0;

    if (str_eq(cmd, "help")) {
        cmd_help();
    } else if (str_eq(cmd, "clear")) {
        console_clear();
    } else if (str_eq(cmd, "sysinfo")) {
        cmd_sysinfo();
    } else if (str_eq(cmd, "ls")) {
        not_ready("ls");
    } else if (str_eq(cmd, "beep")) {
        not_ready("beep");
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