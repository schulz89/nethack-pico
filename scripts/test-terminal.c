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
    term_reset(&terminal, 26);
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

    term_reset(&terminal, 24);
    write_text(&terminal, "\033[40;90H@\033[A\033[D+");
    assert(terminal.cells[23][79].character == '@');
    assert(terminal.cells[22][78].character == '+');
    puts("PASS: split CSI, status text, erase, wrap, scroll and serial viewport");
    return 0;
}
