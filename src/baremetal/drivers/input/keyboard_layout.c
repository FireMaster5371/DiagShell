/* =========================================================================
 * keyboard_layout.c - AZERTY layout. Maps the character of each physical
 * key (as a US layout reports it) to the character printed on that key on
 * an AZERTY keyboard. Only the keys that differ are listed; the rest are
 * identical. Later, a QWERTY layout is simply "return us_char".
 * ========================================================================= */

#include "keyboard_layout.h"

char keyboard_layout_map(char us_char) {
    switch (us_char) {
    /* Number row, unshifted */
    case '\'': return 0;     /* u-grave: not in the ASCII font */
    case '0':  return 0;     /* a-grave */
    case '1':  return '&';
    case '2':  return 0;     /* e-acute */
    case '3':  return '"';
    case '4':  return '\'';
    case '5':  return '(';
    case '6':  return '-';
    case '7':  return 0;     /* e-grave */
    case '8':  return '_';
    case '9':  return 0;     /* c-cedilla */

    /* Number row, shifted */
    case '!':  return '1';
    case '"':  return '%';
    case '#':  return '3';
    case '$':  return '4';
    case '%':  return '5';
    case '&':  return '7';
    case '(':  return '9';
    case ')':  return '0';
    case '*':  return '8';
    case '_':  return 0;     /* degree sign */
    case '`':  return 0;     /* squared two */
    case '@':  return '2';
    case '?':  return 0;     /* section sign */

    /* Punctuation */
    case ',':  return ';';
    case '-':  return ')';
    case '.':  return ':';
    case '/':  return '!';
    case ';':  return 'm';
    case ':':  return 'M';
    case '<':  return '.';
    case '>':  return '/';
    case '[':  return '^';
    case ']':  return '$';
    case '\\': return '*';
    case '^':  return '6';
    case '{':
    case '|':
    case '}':
    case '~':  return 0;

    /* Letters that move on AZERTY */
    case 'a':  return 'q';
    case 'A':  return 'Q';
    case 'q':  return 'a';
    case 'Q':  return 'A';
    case 'w':  return 'z';
    case 'W':  return 'Z';
    case 'z':  return 'w';
    case 'Z':  return 'W';
    case 'm':  return ',';
    case 'M':  return '?';

    default:   return us_char;
    }
}