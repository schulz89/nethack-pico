/* termcap.c compiles an optional color path. The UART profile advertises
 * no color capabilities, so that path is never used. */
#ifndef PICO_PROBE_CURSES_H
#define PICO_PROBE_CURSES_H
char *tparm(const char *format, ...);
#endif
