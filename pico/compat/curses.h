/* The Pico terminfo profile uses ANSI Set ANSI Foreground order. */
#ifndef PICO_PROBE_CURSES_H
#define PICO_PROBE_CURSES_H
#define COLOR_BLACK 0
#define COLOR_RED 1
#define COLOR_GREEN 2
#define COLOR_YELLOW 3
#define COLOR_BLUE 4
#define COLOR_MAGENTA 5
#define COLOR_CYAN 6
#define COLOR_WHITE 7
char *tparm(const char *format, ...);
#endif
