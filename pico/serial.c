#include <stdio.h>
#include <stdlib.h>

#include "pico/stdlib.h"
#ifdef USB_RESET_BOOTSTRAP
#include "pico/stdio_uart.h"
#endif

#ifdef WITH_NETHACK
int nh_main(int argc, char **argv);

#endif

int main(void)
{
    stdio_init_all();
#ifdef USB_RESET_BOOTSTRAP
    /* Keep USB enumerated for picotool; use only UART for probe traffic. */
    stdio_filter_driver(&stdio_uart);
    puts("\r\nPico H USB-reset bootstrap ready (UART 115200 8N1). Press Enter.");
#else
    puts("\r\nPicoCalc UART probe (115200 8N1). Press Enter.");
#endif
    int character;
    do {
        character = getchar();
    } while (character != '\r' && character != '\n');

#ifdef WITH_NETHACK
    setenv("TERM", "ansi", 1);
    setenv("USER", "player", 1);
    char program[] = "nethack";
    char *argv[] = {program, NULL};
    return nh_main(1, argv);
#else
    puts("UART input/output OK. Echoing input:");
    for (;;)
        putchar(getchar());
#endif
}
