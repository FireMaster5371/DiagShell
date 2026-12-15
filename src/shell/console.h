#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdint.h>

/* Text console: a character grid drawn into the render target.
 * The grid is sized to the screen by console_init(). */

void console_init(uint32_t screen_w, uint32_t screen_h);
void console_clear(void);
void console_putc(char c, uint32_t color);
void console_print(const char *s, uint32_t color);
void console_print_uint(uint64_t val, uint32_t color);
void console_print_hex(uint64_t val, uint32_t color);
void console_render(uint32_t *target, uint32_t w, uint32_t h, int cursor_visible);

#endif
