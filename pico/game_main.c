#include <fcntl.h>
#include <inttypes.h>
#include <malloc.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "pico/rand.h"
#include "pico/stdio_uart.h"
#include "pico/stdlib.h"
#include "game_storage.h"
#include "handheld_session.h"
#include "probe_stack.h"

void game_clock_init(void);

extern int nh_main(int argc, char **argv);
extern char __HeapLimit, __end__;

static bool playing;
static int peak_live, peak_arena;

void game_sample_memory(void)
{
    if (!playing)
        return;
    struct mallinfo heap = mallinfo();
    if (heap.uordblks > peak_live)
        peak_live = heap.uordblks;
    if (heap.arena > peak_arena)
        peak_arena = heap.arena;
}

unsigned long sys_random_seed(void) { return get_rand_32(); }
pid_t _getpid(void) { return 1; }

__attribute__((noreturn)) void _exit(int status)
{
    game_sample_memory();
    game_storage_sync();
    fflush(stdout);
    stdio_printf("\nNH EXIT %d live_sample_peak=%d arena_sample_peak=%d "
           "heap_capacity=%lu stack_watermark=%lu stack_reserved=%lu\n",
           status, peak_live, peak_arena,
           (unsigned long)((uintptr_t)&__HeapLimit - (uintptr_t)&__end__),
           (unsigned long)probe_stack_used(), (unsigned long)probe_stack_reserved());
    handheld_print_stats();
    fflush(stdout);
    handheld_game_ended(status);
    __builtin_unreachable();
}

static void upload(const char *name, unsigned size)
{
    const char *allowed = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._-";
    if (!*name || strspn(name, allowed) != strlen(name) ||
        name[0] == '.' || strstr(name, "..") || size > 512 * 1024) {
        puts("ERR invalid asset");
        return;
    }
    int fd = open(name, O_WRONLY | O_CREAT | O_EXCL, 0660);
    if (fd < 0) {
        perror("ERR open");
        return;
    }

    uint8_t bytes[1024];
    uint32_t checksum = 2166136261u;
    for (unsigned left = size; left > 0;) {
        unsigned length = left > sizeof bytes ? sizeof bytes : left;
        puts("SEND");
        fflush(stdout);
        for (unsigned i = 0; i < length; ++i) {
            int c = getchar_timeout_us(10000000);
            if (c < 0) {
                puts("ERR upload timeout");
                goto incomplete;
            }
            bytes[i] = (uint8_t)c;
            checksum = (checksum ^ bytes[i]) * 16777619u;
        }
        if (write(fd, bytes, length) != (ssize_t)length) {
            perror("ERR write");
            goto incomplete;
        }
        left -= length;
    }
    if (close(fd) < 0) {
        perror("ERR close");
        return;
    }
    printf("STORED %08" PRIx32 "\n", checksum);
    return;

incomplete:
    close(fd);
    unlink(name);
}

static void start_game(bool local, bool wizard, bool random_character, const char *name)
{
    const char *failed_file;
    if (game_storage_prepare_play(&failed_file) < 0) {
        handheld_start_error(failed_file);
        return;
    }
    setenv("TERM", "ansi", 1);
    setenv("USER", "player", 1);
    /* Only pin character selection for the fixed Wizard profile. User
       preferences otherwise override the defaults in the TTY adapter. */
    if (wizard && !random_character)
        setenv("NETHACKOPTIONS", "gender:female,align:lawful", 1);
    char *random_argv[] = {"nethack", "-D", "-uProbe", "-@", NULL};
    char *wizard_argv[] = {"nethack", "-D", "-uProbe", "-pValkyrie", "-rhuman", NULL};
    char player_option[GAME_NEW_NAME_MAX + 3];
    snprintf(player_option, sizeof player_option, "-u%s", *name ? name : "Player");
    char *normal_argv[] = {"nethack", player_option, NULL};
    playing = true;
    handheld_begin_game(local);
    probe_mark_stack();
    if (random_character)
        exit(nh_main(4, random_argv));
    exit(nh_main(wizard ? 5 : 2, wizard ? wizard_argv : normal_argv));
}

int main(void)
{
    stdio_init_all();
    stdio_filter_driver(&stdio_uart);
    game_clock_init();
    handheld_startup();
    /* Announce readiness on UART without scrolling the picker footer. */
    stdio_puts_raw("\033[20;1H\033[K"
#if PICO_RP2350
                   "Pico 2"
#else
                   "Pico H"
#endif
                   " NetHack SD console ready");

    bool selected = false;
    char line[96];
    for (;;) {
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin))
            continue;
        line[strcspn(line, "\r\n")] = '\0';
        char folder[9], filename[33], mode[14];
        unsigned size;
        char extra;
        int mode_end;
        if (sscanf(line, "root %8s %c", folder, &extra) == 1) {
            selected = game_storage_select(folder) == 0;
            if (selected)
                puts("ROOT OK");
            else
                perror("ERR root");
        } else if (selected && sscanf(line, "put %32s %u %c", filename, &size, &extra) == 2) {
            upload(filename, size);
        } else if (!strcmp(line, "panel")) {
            handheld_print_stats();
        } else if (selected && !strcmp(line, "play")) {
            start_game(false, true, false, "");
        } else if (selected && !strcmp(line, "play normal")) {
            start_game(false, false, false, "");
        } else if (sscanf(line, "%13s %8s%n", mode, folder, &mode_end) == 2 &&
                   (!strcmp(mode, "local") || !strcmp(mode, "local-normal") ||
                    !strcmp(mode, "serial") || !strcmp(mode, "serial-normal") ||
                    !strcmp(mode, "local-wizard") || !strcmp(mode, "serial-wizard"))) {
            const char *profile = strchr(mode, '-');
            bool random_character = profile && !strcmp(profile, "-wizard");
            bool wizard = !profile || random_character;
            const char *suffix = line + mode_end;
            const char *name = suffix + strspn(suffix, " \t");
            if ((*suffix && suffix == name) || strlen(name) > GAME_NEW_NAME_MAX ||
                name[strspn(name, GAME_NAME_CHARACTERS)] || (wizard && *name)) {
                puts("ERR invalid character name");
                continue;
            }
            if (game_storage_select(folder) == 0)
                start_game(mode[0] == 'l', wizard, random_character, name);
            else {
                perror("ERR game root");
                handheld_start_error("playground");
            }
        } else {
            puts("ERR expected root ID, put NAME SIZE, panel, play [normal], or local ID");
        }
    }
}
