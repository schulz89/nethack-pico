/* Minimal fixed ANSI terminal, not a general termcap implementation. */
#include <stdarg.h>
#include "hack.h"
#include "wintty.h"
#ifdef LOCAL_PICOCALC
#include "handheld_session.h"
#include "game_storage.h"

size_t game_save_name_offset(void)
{
    _Static_assert(GAME_PLAYER_NAME_SIZE == PL_NSIZ, "Save name size mismatch");
    return sizeof(struct version_info) + sizeof(struct savefile_info);
}

/* A single game process owns the SD slot. Holding a second writable fd
 * just for Unix advisory locking makes FatFs reject the real write open.
 * Keep FatFs file protection and NetHack's per-game level lock intact. */
boolean __wrap_lock_file(const char *filename, int prefix, int retries)
{
    (void)filename;
    (void)prefix;
    (void)retries;
    return TRUE;
}

void __wrap_unlock_file(const char *filename)
{
    (void)filename;
}

void pico_default_options(void)
{
    char options[] = "color,autopickup,pickup_types:$,!legacy,!number_pad,"
                     "toptenwin,hilite_pet,hitpointbar,fixinv,safe_pet,sortpack,"
                     "tombstone,menucolors";
    char local_status[] = "statuslines:3";
    /* Debian's console inventory colors, using whole-string glob matching
       for the Pico build's pmatch backend instead of POSIX regex. */
    static char rules[][48] = {
        "\"* blessed *\"=green",
        "\"* holy *\"=green",
        "\"* uncursed *\"=yellow",
        "\"* cursed *\"=red",
        "\"* unholy *\"=red",
        "\"* cursed * (being worn)*\"=orange&underline",
    };
    config_error_init(FALSE, "PicoCalc defaults", FALSE);
    (void)parseoptions(options, TRUE, FALSE);
    if (game_terminal_rows() > 24)
        (void)parseoptions(local_status, TRUE, FALSE);
    for (size_t i = 0; i < sizeof rules / sizeof rules[0]; ++i)
        (void)add_menu_coloring(rules[i]);
    config_error_done();
}
#endif

char erase_char = '\177';
char intr_char = '\003';
char kill_char = '\025';
short ospeed; /* no terminal padding */

void getwindowsz(void) {}
void gettty(void) {}

void setftty(void)
{
    iflags.cbreak = TRUE;
    iflags.echo = FALSE;
    start_screen();
}

void settty(const char *message)
{
    end_screen();
    if (message)
        raw_print(message);
}

int dosuspend(void)
{
    pline("No shell or job control on this terminal.");
    return 0;
}

void error(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    putchar('\n');
    exit(EXIT_FAILURE);
}

int tgetent(char *buffer, const char *term)
{
    (void) buffer;
    return term && !strcmp(term, "ansi");
}

int tgetflag(const char *capability)
{
    return !strcmp(capability, "bs");
}

int tgetnum(const char *capability)
{
#ifdef LOCAL_PICOCALC
    if (!strcmp(capability, "Co"))
        return 8;
    if (!strcmp(capability, "co"))
        return game_terminal_columns();
    if (!strcmp(capability, "li"))
        return game_terminal_rows();
#else
    if (!strcmp(capability, "co"))
        return 80;
    if (!strcmp(capability, "li"))
        return 24;
#endif
    return -1;
}

char *tgetstr(const char *capability, char **area)
{
#ifdef LOCAL_PICOCALC
    /* init_hilite asks for AF without a termcap string buffer. */
    static char ansi_foreground[] = "\033[3%dm";
    if (!strcmp(capability, "AF"))
        return ansi_foreground;
#endif
    static const struct { const char *name, *sequence; } entries[] = {
        {"le", "\033[D"}, {"ho", "\033[H"}, {"nd", "\033[C"},
        {"ce", "\033[K"}, {"cd", "\033[J"}, {"cl", "\033[H\033[2J"},
        {"up", "\033[A"}, {"xd", "\033[B"}, {"cm", "\033[%d;%dH"},
        {"so", "\033[7m"}, {"se", "\033[0m"}, {"me", "\033[0m"},
        {"md", "\033[1m"}, {"mr", "\033[7m"},
        {"us", "\033[4m"}, {"ue", "\033[0m"},
    };
    for (size_t i = 0; i < sizeof entries / sizeof entries[0]; ++i) {
        if (!strcmp(capability, entries[i].name)) {
            if (!area || !*area)
                return NULL;
            char *result = *area;
            strcpy(result, entries[i].sequence);
            *area += strlen(result) + 1;
            return result;
        }
    }
    return NULL;
}

char *tgoto(const char *format, int x, int y)
{
    static char sequence[24];
    snprintf(sequence, sizeof sequence, format, y + 1, x + 1);
    return sequence;
}

void tputs(const char *sequence, int lines, int (*output)(int))
{
    (void) lines;
    /* Upstream tty_delay_output passes this terminfo padding directive
       during projectile animation. It is not display text. Neither our
       LCD nor the UART path requires terminal padding. */
    static const char padding[] = "$<50>";
    while (*sequence) {
        if (!strncmp(sequence, padding, sizeof padding - 1)) {
            sequence += sizeof padding - 1;
            continue;
        }
        output((unsigned char) *sequence++);
    }
}

char *tparm(const char *format, ...)
{
#ifdef LOCAL_PICOCALC
    static char sequence[12];
    va_list args;
    va_start(args, format);
    int color = va_arg(args, int);
    va_end(args);
    /* AF is the only parameterized color capability we advertise. */
    if (strcmp(format, "\033[3%dm") || color < 0 || color > 7)
        abort();
    snprintf(sequence, sizeof sequence, "\033[3%dm", color);
    return sequence;
#else
    (void) format;
    abort(); /* no parameterized color capabilities are advertised */
#endif
}

/* No Unix terminal-generated interrupt to mask on UART. */
void introff(void) {}
void intron(void) {}
