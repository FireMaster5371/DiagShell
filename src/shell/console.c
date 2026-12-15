#include "console.h"
#include "font8x8.h"

/* Same palette as the previous project's terminal */
#define BG_COLOR        0x0010141AU
#define DEFAULT_COLOR   0x00CCCCCCU
#define CURSOR_COLOR    0x0033CC66U

/* Storage limits: 256 x 144 cells, enough for any supported screen */
#define MAX_COLS 256
#define MAX_ROWS 144

static char     g_char[MAX_ROWS][MAX_COLS];
static uint32_t g_color[MAX_ROWS][MAX_COLS];
static int      g_cols = 0;      /* Grid size, computed from the screen */
static int      g_rows = 0;
static int      g_x = 0;
static int      g_y = 0;

/* Glyph scale and layout, computed from the screen size.
 * Each font pixel becomes scale x scale screen pixels. */
static int g_scale = 1;
static int g_margin = 16;
static int g_cell_w = 8;
static int g_line_h = 9;

void console_clear(void) {
    int x, y;
    for (y = 0; y < g_rows; y++) {
        for (x = 0; x < g_cols; x++) {
            g_char[y][x] = ' ';
            g_color[y][x] = DEFAULT_COLOR;
        }
    }
    g_x = 0;
    g_y = 0;
}

/* Moves every line up by one and clears the last line */
static void console_scroll(void) {
    int x, y;
    for (y = 1; y < g_rows; y++) {
        for (x = 0; x < g_cols; x++) {
            g_char[y - 1][x] = g_char[y][x];
            g_color[y - 1][x] = g_color[y][x];
        }
    }
    for (x = 0; x < g_cols; x++) {
        g_char[g_rows - 1][x] = ' ';
        g_color[g_rows - 1][x] = DEFAULT_COLOR;
    }
    g_y = g_rows - 1;
}

static void console_newline(void) {
    g_x = 0;
    g_y++;
    if (g_y >= g_rows) console_scroll();
}

/* Picks the text size from the screen width, then sizes the grid to fill the screen */
void console_init(uint32_t screen_w, uint32_t screen_h) {
    int cols;
    int rows;

    if (screen_w >= 2560U) {
        g_scale = 3;
    } else if (screen_w >= 1024U) {
        g_scale = 2;
    } else {
        g_scale = 1;
    }

    g_cell_w = 8 * g_scale;
    g_line_h = 9 * g_scale;          /* 8 px glyph + 1 px spacing, scaled */
    g_margin = 8 * g_scale;

    cols = ((int)screen_w - 2 * g_margin) / g_cell_w;
    rows = ((int)screen_h - 2 * g_margin) / g_line_h;
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;
    if (cols > MAX_COLS) cols = MAX_COLS;
    if (rows > MAX_ROWS) rows = MAX_ROWS;

    g_cols = cols;
    g_rows = rows;
    console_clear();
}

void console_putc(char c, uint32_t color) {
    if (c == '\n') {
        console_newline();
        return;
    }
    if (c == '\b') {
        if (g_x > 0) {
            g_x--;
            g_char[g_y][g_x] = ' ';
        }
        return;
    }
    if (g_x >= g_cols) console_newline();

    g_char[g_y][g_x] = c;
    g_color[g_y][g_x] = color;
    g_x++;
}

void console_print(const char *s, uint32_t color) {
    if (!s) return;
    while (*s) console_putc(*s++, color);
}

void console_print_uint(uint64_t val, uint32_t color) {
    char buf[24];
    int i = 0;
    if (val == 0) {
        console_putc('0', color);
        return;
    }
    while (val > 0) {
        buf[i++] = (char)('0' + (val % 10));
        val /= 10;
    }
    while (i > 0) console_putc(buf[--i], color);
}

void console_print_hex(uint64_t val, uint32_t color) {
    const char *hex = "0123456789ABCDEF";
    int started = 0;
    int shift;
    console_print("0x", color);
    for (shift = 60; shift >= 0; shift -= 4) {
        uint8_t nib = (uint8_t)((val >> shift) & 0xFU);
        if (nib || started || shift == 0) {
            console_putc(hex[nib], color);
            started = 1;
        }
    }
}

/* Fills a rectangle, clipped to the target */
static void fill_rect(uint32_t *target, uint32_t w, uint32_t h,
                      int x0, int y0, int rw, int rh, uint32_t color) {
    int x, y;
    for (y = y0; y < y0 + rh; y++) {
        if (y < 0 || y >= (int)h) continue;
        for (x = x0; x < x0 + rw; x++) {
            if (x < 0 || x >= (int)w) continue;
            target[y * w + x] = color;
        }
    }
}

/* Draws one glyph at pixel position (px, py), each font pixel scaled */
static void draw_glyph(uint32_t *target, uint32_t w, uint32_t h,
                       int px, int py, char c, uint32_t color) {
    const uint8_t *glyph;
    int gx, gy;

    if (c < 32 || c > 126) return;
    glyph = g_font8x8[c - 32];

    for (gy = 0; gy < 8; gy++) {
        uint8_t bits = glyph[gy];
        for (gx = 0; gx < 8; gx++) {
            if (bits & (1U << gx)) {
                fill_rect(target, w, h,
                          px + gx * g_scale, py + gy * g_scale,
                          g_scale, g_scale, color);
            }
        }
    }
}

/* Draws the whole grid, then the blinking block cursor, into the target */
void console_render(uint32_t *target, uint32_t w, uint32_t h, int cursor_visible) {
    int x, y;
    uint32_t i;

    for (i = 0; i < w * h; i++) {
        target[i] = BG_COLOR;
    }
    for (y = 0; y < g_rows; y++) {
        for (x = 0; x < g_cols; x++) {
            draw_glyph(target, w, h,
                       g_margin + x * g_cell_w, g_margin + y * g_line_h,
                       g_char[y][x], g_color[y][x]);
        }
    }

    if (cursor_visible) {
        fill_rect(target, w, h,
                  g_margin + g_x * g_cell_w, g_margin + g_y * g_line_h,
                  8 * g_scale, 8 * g_scale, CURSOR_COLOR);
    }
}