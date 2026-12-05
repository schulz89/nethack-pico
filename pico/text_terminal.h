#ifndef NH_TEXT_TERMINAL_H
#define NH_TEXT_TERMINAL_H

#include <stddef.h>
#include <stdint.h>

enum { TERM_COLUMNS = 80, TERM_LARGE_COLUMNS = 53, TERM_ROWS = 26 };
enum { TERM_REVERSE = 1, TERM_UNDERLINE = 2, TERM_BOLD = 4 };
enum { TERM_FG_SHIFT = 3, TERM_FG_MASK = 0xf8, TERM_FG_STANDARD = 1, TERM_FG_BRIGHT = 9 };

typedef struct {
    uint8_t character;
    uint8_t style;
} term_cell;

typedef struct {
    term_cell cells[TERM_ROWS][TERM_COLUMNS];
    uint8_t dirty_start[TERM_ROWS], dirty_end[TERM_ROWS];
    unsigned rows, columns, x, y;
    unsigned params[3], param_count, state, style;
    int wrap;
} text_terminal;

void term_reset(text_terminal *terminal, unsigned columns, unsigned rows);
void term_write(text_terminal *terminal, const char *bytes, size_t length);
void term_invalidate(text_terminal *terminal);
void term_damage_cell(text_terminal *terminal, unsigned x, unsigned y);

#endif
