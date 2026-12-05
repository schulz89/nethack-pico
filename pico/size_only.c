/* Link-sizing stand-ins, not a platform backend. Calls stop instead of
 * pretending to succeed. Keep the strict linker log as the source of truth. */
#include <stdio.h>

#include "pico/stdlib.h"

__attribute__((noreturn)) void missing_platform_function(void)
{
    puts("NetHack size-only build: missing platform function");
    fflush(stdout);
    for (;;)
        tight_loop_contents();
}

/* These functions are never returned from. They have no declarations in
 * common with callers and are linked only in the size-only target. */
#define MISSING(name) \
    void name(void) __attribute__((noreturn, weak, alias("missing_platform_function")));

MISSING(chdir)
MISSING(chmod)
MISSING(creat)
MISSING(getcwd)
MISSING(getlogin)
MISSING(getpwnam)
MISSING(getpwuid)
MISSING(getuid)
MISSING(sleep)
MISSING(umask)
