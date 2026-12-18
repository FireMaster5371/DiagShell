/* =========================================================================
 * shell_main.c - Application entry: boot screen, short pause, then the
 * terminal loop. Each boot line is printed as soon as its check finishes.
 * A line typed at the prompt runs as a command; "exit" returns to the
 * firmware setup. The text grid adapts to the screen size.
 * Written only against api.h and the console.
 * ========================================================================= */

#include "api.h"
#include "console.h"
#include "commands.h"

#define COLOR_OK      0x0033CC66U
#define COLOR_INFO    0x0066CCFFU
#define COLOR_WARN    0x00FFCC00U
#define COLOR_FAIL    0x00FF5555U
#define COLOR_TEXT    0x00FFFFFFU
#define COLOR_PROMPT  0x0033CC66U
#define COLOR_MUTED   0x00AAAAAAU
#define CMD_MAX       78
#define BLINK_FRAMES  30U
#define BOOT_WAIT_US    3000000U    /* boot log stays visible before the black screen */
#define BLACK_SCREEN_US  500000U    /* black screen between boot log and shell */
#define BOOT_FB_PAUSE_US  1000000U /* pause after the Framebuffer line, so it can be read */
#define BOOT_ACPI_PAUSE_US 1000000U /* pause after the ACPI line, so it can be read */
#define SCREEN_MIN_MBS     600U     /* below this the screen copy is too slow */
#define SCREEN_GOOD_MBS   2000U     /* comfortable speed for a game */

static char g_cmd[CMD_MAX + 1];
static int  g_cmd_len = 0;

/* Draws the console into the back buffer and shows it on screen */
static void present(int cursor_visible) {
    console_render(video_backbuffer(), video_width(), video_height(), cursor_visible);
    video_present();
}

static void show_prompt(void) {
    console_print("> ", COLOR_PROMPT);
}

/* One boot line: "[ OK ] MESSAGE". The tag is 4 characters wide. Shown at once. */
static void boot_line(uint32_t tag_color, const char *tag, const char *msg) {
    console_print("[", COLOR_MUTED);
    console_print(tag, tag_color);
    console_print("] ", COLOR_MUTED);
    console_print(msg, COLOR_TEXT);
    console_putc('\n', COLOR_TEXT);
    present(0);
}

/* Clears the screen to pure black and keeps it black for 'us' microseconds */
static void black_screen(uint32_t us) {
    uint32_t *buf = video_backbuffer();
    uint32_t i;
    for (i = 0; i < video_width() * video_height(); i++) {
        buf[i] = 0;
    }
    video_present();
    time_udelay(us);
}

/* Appends the decimal text of v to dst (no libc); returns the new end */
static char *append_uint(char *dst, uint32_t v) {
    char tmp[11];
    int n = 0;
    if (v == 0) tmp[n++] = '0';
    while (v) { tmp[n++] = (char)('0' + (v % 10U)); v /= 10U; }
    while (n) *dst++ = tmp[--n];
    return dst;
}

static char *append_str(char *dst, const char *src) {
    while (*src) *dst++ = *src++;
    return dst;
}

/* Reports whether the framebuffer is write-combining and how fast the screen
 * copy is. The measure comes first, while the screen is still black. */
static void show_screen_speed(uint32_t mbs) {
    char msg[96];
    char *p;

    if (video_wc_active()) {
        boot_line(COLOR_OK, " OK ", "FRAMEBUFFER WRITE-COMBINING ACTIVE");
    } else {
        boot_line(COLOR_WARN, "WARN", "FRAMEBUFFER STAYS UNCACHED (SLOW)");
        boot_line(COLOR_INFO, "INFO", video_wc_status());
    }

    p = append_str(msg, "SCREEN COPY SPEED: ");
    p = append_uint(p, mbs);
    p = append_str(p, " MB/S");
    if (mbs >= SCREEN_GOOD_MBS) {
        *p = '\0';
        boot_line(COLOR_OK, " OK ", msg);
    } else if (mbs >= SCREEN_MIN_MBS) {
        p = append_str(p, " (BELOW ");
        p = append_uint(p, SCREEN_GOOD_MBS);
        p = append_str(p, " MB/S RECOMMENDED)");
        *p = '\0';
        boot_line(COLOR_INFO, "INFO", msg);
    } else {
        p = append_str(p, " (BELOW ");
        p = append_uint(p, SCREEN_MIN_MBS);
        p = append_str(p, " MB/S MINIMUM)");
        *p = '\0';
        boot_line(COLOR_WARN, "WARN", msg);
    }
}

/* Each check runs in order, and its line is shown as soon as it returns */
static void show_boot_screen(void) {
    SystemInfo si;

    uint32_t screen_mbs = video_measure_mbs();

    system_get_info(&si);
    boot_line(COLOR_OK, " OK ", "GOP FRAMEBUFFER READY");


    if (si.acpi_rsdp) {
        boot_line(COLOR_OK, " OK ", "ACPI RSDP FOUND");
    } else {
        boot_line(COLOR_FAIL, "FAIL", "ACPI RSDP NOT FOUND");
    }
    time_udelay(BOOT_ACPI_PAUSE_US);

    time_udelay(BOOT_FB_PAUSE_US);
    show_screen_speed(screen_mbs);

    if (usb_xhci_present()) {
        boot_line(COLOR_OK, " OK ", "USB 3.0 XHCI CONTROLLER DETECTED");
    } else {
        boot_line(COLOR_WARN, "WARN", "USB 3.0 XHCI CONTROLLER NOT PRESENT");
    }

    if (usb_ehci_present()) {
        boot_line(COLOR_OK, " OK ", "USB 2.0 EHCI CONTROLLER DETECTED");
    } else {
        boot_line(COLOR_WARN, "WARN", "USB 2.0 EHCI CONTROLLER NOT PRESENT");
    }

    if (audio_hda_present()) {
        boot_line(COLOR_OK, " OK ", "INTEL HDA AUDIO CONTROLLER DETECTED");
    } else {
        boot_line(COLOR_WARN, "WARN", "INTEL HDA AUDIO CONTROLLER NOT DETECTED");
    }

    if (keyboard_present()) {
        boot_line(COLOR_OK, " OK ", "KEYBOARD DETECTED");
    } else {
        boot_line(COLOR_FAIL, "FAIL", "KEYBOARD NOT DETECTED");
    }
    boot_line(COLOR_INFO, "INFO", "WAITING FOR SHELL...");

    time_udelay(BOOT_WAIT_US);
    black_screen(BLACK_SCREEN_US);
}

static void show_banner(void) {
    console_print("UEFI Bare-Metal Diagnostic Shell v1.2\n", COLOR_OK);
    console_print("Commands: help, sysinfo, bench, memtype, wc, clear, reboot, exit\n", COLOR_MUTED);
    console_print("keyboard mode : ", COLOR_MUTED);
    console_print("UEFI firmware driver\n", COLOR_TEXT);
    console_putc('\n', COLOR_TEXT);
}

/* Returns 1 when the shell must stop */
static int handle_char(char c) {
    if (c == '\r') {
        console_putc('\n', COLOR_TEXT);
        g_cmd[g_cmd_len] = '\0';
        int quit = shell_execute_command(g_cmd);
        g_cmd_len = 0;
        g_cmd[0] = '\0';
        if (quit) return 1;
        show_prompt();
    } else if (c == '\b') {
        if (g_cmd_len > 0) {
            g_cmd_len--;
            g_cmd[g_cmd_len] = '\0';
            console_putc('\b', COLOR_TEXT);
        }
    } else if (g_cmd_len < CMD_MAX) {
        g_cmd[g_cmd_len++] = c;
        g_cmd[g_cmd_len] = '\0';
        console_putc(c, COLOR_TEXT);
    }
    return 0;
}

void app_main(void) {
    char c;
    uint32_t frame = 0;

    if (!video_init()) {
        /* No usable display: nothing to show, give control back to firmware */
        video_shutdown();
        return;
    }

    console_init(video_width(), video_height());
    show_boot_screen();
    console_clear();

    show_banner();
    show_prompt();

    for (;;) {
        int cursor_visible = ((frame / BLINK_FRAMES) % 2U) == 0U;

        input_poll();
        while (input_pop_char(&c)) {
            if (handle_char(c)) {
                video_shutdown();   /* hand the framebuffer back as found */
                return;             /* "exit": back to firmware setup */
            }
        }

        present(cursor_visible);
        time_wait_frame();
        frame++;
    }
}