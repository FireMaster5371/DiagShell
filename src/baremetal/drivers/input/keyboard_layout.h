#ifndef DRV_KEYBOARD_LAYOUT_H
#define DRV_KEYBOARD_LAYOUT_H

/* Converts a character read from a US layout into the character printed on
 * the same key of an AZERTY keyboard. Returns 0 if that key produces a
 * character we cannot display (accented letters, section sign, ...). */
char keyboard_layout_map(char us_char);

#endif