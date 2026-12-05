#include "text_terminal.h"

#include <string.h>

enum { TEXT, ESCAPE, CSI, CSI_IGNORE };

static void dirty(text_terminal *t, unsigned y, unsigned first, unsigned end)
{
    if (first < t->dirty_start[y])
        t->dirty_start[y] = first;
    if (end > t->dirty_end[y])
        t->dirty_end[y] = end;
}

void term_damage_cell(text_terminal *t, unsigned x, unsigned y)
{
    if (x < t->columns && y < t->rows)
        dirty(t, y, x, x + 1);
}

void term_invalidate(text_terminal *t)
{
    for (unsigned row = 0; row < TERM_ROWS; ++row) {
        t->dirty_start[row] = 0;
        t->dirty_end[row] = t->columns;
    }
}

void term_reset(text_terminal *t, unsigned columns, unsigned rows)
{
    memset(t, 0, sizeof *t);
    t->rows = rows && rows <= TERM_ROWS ? rows : TERM_ROWS;
    t->columns = columns && columns <= TERM_COLUMNS ? columns : TERM_COLUMNS;
    for (unsigned row = 0; row < TERM_ROWS; ++row)
        for (unsigned col = 0; col < TERM_COLUMNS; ++col)
            t->cells[row][col].character = ' ';
    term_invalidate(t);
}

static void cell(text_terminal *t, unsigned row, unsigned col, uint8_t value, unsigned style)
{
    term_cell *old = &t->cells[row][col];
    if (old->character != value || old->style != style) {
        *old = (term_cell){value, style};
        dirty(t, row, col, col + 1);
    }
}

static void erase_line(text_terminal *t, unsigned row, unsigned first, unsigned end)
{
    for (unsigned col = first; col < end; ++col)
        cell(t, row, col, ' ', 0);
}

static void newline(text_terminal *t)
{
    t->x = 0;
    t->wrap = 0;
    if (t->y + 1 < t->rows) {
        ++t->y;
        return;
    }
    memmove(t->cells[0], t->cells[1], (t->rows - 1) * sizeof t->cells[0]);
    erase_line(t, t->rows - 1, 0, t->columns);
    for (unsigned row = 0; row < t->rows; ++row)
        dirty(t, row, 0, t->columns);
}

static unsigned limit(unsigned value, unsigned maximum)
{
    return value < maximum ? value : maximum;
}

static void attributes(text_terminal *t)
{
    for (unsigned i = 0; i <= t->param_count; ++i) {
        unsigned param = t->params[i];
        if (param >= 30 && param <= 37) {
            t->style = (t->style & ~TERM_FG_MASK) | ((TERM_FG_STANDARD + param - 30) << TERM_FG_SHIFT);
            continue;
        }
        if (param >= 90 && param <= 97) {
            t->style = (t->style & ~TERM_FG_MASK) | ((TERM_FG_BRIGHT + param - 90) << TERM_FG_SHIFT);
            continue;
        }
        switch (param) {
        case 0: t->style = 0; break;
        case 1: t->style |= TERM_BOLD; break;
        case 4: t->style |= TERM_UNDERLINE; break;
        case 7: t->style |= TERM_REVERSE; break;
        case 22: t->style &= ~TERM_BOLD; break;
        case 24: t->style &= ~TERM_UNDERLINE; break;
        case 27: t->style &= ~TERM_REVERSE; break;
        case 39: t->style &= ~TERM_FG_MASK; break;
        }
    }
}

static void finish_csi(text_terminal *t, unsigned c)
{
    unsigned p = t->params[0];
    unsigned step = p ? p : 1;
    /* Styling changes do not move the cursor or cancel a deferred wrap. */
    if (c != 'm')
        t->wrap = 0;
    switch (c) {
    case 'H': case 'f':
        t->y = limit(step - 1, t->rows - 1);
        t->x = limit(t->params[1] ? t->params[1] - 1 : 0, t->columns - 1);
        break;
    case 'A': t->y -= limit(step, t->y); break;
    case 'B': t->y = limit(t->y + step, t->rows - 1); break;
    case 'C': t->x = limit(t->x + step, t->columns - 1); break;
    case 'D': t->x -= limit(step, t->x); break;
    case 'K':
        if (p <= 2)
            erase_line(t, t->y, p == 0 ? t->x : 0, p == 1 ? t->x + 1 : t->columns);
        break;
    case 'J':
        if (p == 2) {
            for (unsigned row = 0; row < t->rows; ++row)
                erase_line(t, row, 0, t->columns);
        } else if (p == 0) {
            erase_line(t, t->y, t->x, t->columns);
            for (unsigned row = t->y + 1; row < t->rows; ++row)
                erase_line(t, row, 0, t->columns);
        }
        break;
    case 'm': attributes(t); break;
    }
}

void term_write(text_terminal *t, const char *bytes, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        unsigned c = (unsigned char)bytes[i];
        if (c == '\033') {
            t->state = ESCAPE;
            continue;
        }
        switch (t->state) {
        case ESCAPE:
            t->state = c == '[' ? CSI : TEXT;
            memset(t->params, 0, sizeof t->params);
            t->param_count = 0;
            break;
        case CSI:
            if (c >= '0' && c <= '9') {
                unsigned *p = &t->params[t->param_count];
                *p = limit(*p * 10 + c - '0', 999);
            } else if (c == ';' && t->param_count < 2) {
                ++t->param_count;
            } else if (c >= 0x40 && c <= 0x7e) {
                finish_csi(t, c);
                t->state = TEXT;
            } else {
                t->state = CSI_IGNORE;
            }
            break;
        case CSI_IGNORE:
            if (c >= 0x40 && c <= 0x7e)
                t->state = TEXT;
            break;
        default:
            if (c == '\r') {
                t->x = 0;
                t->wrap = 0;
            } else if (c == '\n') {
                newline(t);
            } else if (c == '\b') {
                t->x -= t->x != 0;
                t->wrap = 0;
            } else if (c == '\t') {
                t->x = limit((t->x + 8) & ~7u, t->columns - 1);
                t->wrap = 0;
            } else if (c >= 32 && c != 127) {
                if (t->wrap)
                    newline(t);
                cell(t, t->y, t->x, c > 126 ? '?' : c, t->style);
                if (t->x + 1 < t->columns)
                    ++t->x;
                else
                    t->wrap = 1;
            }
        }
    }
}
