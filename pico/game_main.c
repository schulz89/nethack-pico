#include <fcntl.h>
#include <inttypes.h>
#include <malloc.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#include "pico/rand.h"
#include "pico/stdio_uart.h"
#include "pico/stdlib.h"
#include "game_storage.h"
#include "handheld_session.h"
#include "probe_stack.h"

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
    printf("\nNH EXIT %d live_sample_peak=%d arena_sample_peak=%d "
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

static void start_game(bool local, bool wizard)
{
    setenv("TERM", "ansi", 1);
    setenv("USER", "player", 1);
    const char *options = "!color,!autopickup,!legacy";
    if (wizard)
        options = local ? "!color,!autopickup,!legacy,statuslines:3,gender:female,align:lawful"
                        : "!color,!autopickup,!legacy,gender:female,align:lawful";
    else if (local)
        options = "!color,!autopickup,!legacy,statuslines:3";
    setenv("NETHACKOPTIONS", options, 1);
    char *wizard_argv[] = {"nethack", "-D", "-uProbe", "-pValkyrie", "-rhuman", NULL};
    char *normal_argv[] = {"nethack", "-uPlayer", NULL};
    playing = true;
    handheld_begin_game(local);
    probe_mark_stack();
    exit(nh_main(wizard ? 5 : 2, wizard ? wizard_argv : normal_argv));
}

int main(void)
{
    stdio_init_all();
    stdio_filter_driver(&stdio_uart);
    handheld_startup();
    puts("Pico H NetHack SD console ready");

    /* Wall clock is relative to a fixed prototype epoch. No RTC setup. */
    struct timeval epoch = {.tv_sec = 1767225600};
    settimeofday(&epoch, NULL);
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
            start_game(false, true);
        } else if (selected && !strcmp(line, "play normal")) {
            start_game(false, false);
        } else if (sscanf(line, "%13s %8s %c", mode, folder, &extra) == 2 &&
                   (!strcmp(mode, "local") || !strcmp(mode, "local-normal") ||
                    !strcmp(mode, "serial") || !strcmp(mode, "serial-normal"))) {
            if (game_storage_select(folder) == 0)
                start_game(mode[0] == 'l', !strchr(mode, '-'));
            perror("ERR game root");
        } else {
            puts("ERR expected root ID, put NAME SIZE, panel, play [normal], or local ID");
        }
    }
}
