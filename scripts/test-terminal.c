#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "text_terminal.h"

static void write_text(text_terminal *terminal, const char *text)
{
    term_write(terminal, text, strlen(text));
}

int main(void)
{
    text_terminal terminal;
    term_reset(&terminal, 80, 26);
    /* The TTY can split control sequences across successive _write calls. */
    write_text(&terminal, "\033[25;");
    write_text(&terminal, "1HHP:16\033[7");
    write_text(&terminal, "mHungry\033[0m");
    assert(terminal.cells[24][0].character == 'H');
    assert(terminal.cells[24][5].character == 'H');
    assert(terminal.cells[24][5].style == TERM_REVERSE);
    write_text(&terminal, "\033[25;6H\033[K");
    assert(terminal.cells[24][5].character == ' ');
    assert(terminal.cells[24][4].character == '6');

    write_text(&terminal, "\033[1;80HXY");
    assert(terminal.cells[0][79].character == 'X');
    assert(terminal.cells[1][0].character == 'Y');
    write_text(&terminal, "\033[?25l\033[2J\033[26;1HZ\r\nB");
    assert(terminal.cells[0][79].character == ' ');
    assert(terminal.cells[24][0].character == 'Z');
    assert(terminal.cells[25][0].character == 'B');
    assert(terminal.dirty_start[25] == 0 && terminal.dirty_end[25] == 80);

    term_reset(&terminal, 80, 24);
    write_text(&terminal, "\033[40;90H@\033[A\033[D+");
    assert(terminal.cells[23][79].character == '@');
    assert(terminal.cells[22][78].character == '+');

    term_reset(&terminal, 64, 26);
    write_text(&terminal, "\033[1;64H\033[7mX\033[0mY");
    assert(terminal.cells[0][63].character == 'X');
    assert(terminal.cells[1][0].character == 'Y');
    assert(terminal.cells[1][0].style == 0);
    terminal.dirty_start[4] = TERM_COLUMNS;
    terminal.dirty_end[4] = 0;
    term_damage_cell(&terminal, 64, 4);
    assert(terminal.dirty_end[4] == 0);
    term_damage_cell(&terminal, 63, 4);
    assert(terminal.dirty_start[4] == 63 && terminal.dirty_end[4] == 64);
    assert(terminal.cells[4][63].character == ' ');
    puts("PASS: split CSI, status text, erase, styled wrap, scroll and both viewports");
    return 0;
}
