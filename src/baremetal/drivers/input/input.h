#ifndef DRV_INPUT_H
#define DRV_INPUT_H

/* Reads one key from the keyboard. Only printable ASCII, '\r' and '\b' are
 * returned; other keys are skipped. Returns 1 if *out was filled, 0 if no
 * key is waiting. */
int drv_keyboard_read(char *out);

/* Returns 1 if a keyboard is available, 0 if not */
int drv_keyboard_present(void);

#endif