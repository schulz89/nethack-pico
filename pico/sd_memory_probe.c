#include <inttypes.h>
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "pico/stdlib.h"
#include "pico/stdio_uart.h"
#include "probe_stack.h"

#define TEST_BYTES (8 * 1024)
#define HEAP_WORKLOAD (64 * 1024)

/* Extra to the probe's own UART/USB, FatFs and SDK statics. Keep this in
 * BSS and touch both ends so the reservation cannot be optimized away. */
static volatile unsigned char game_static[154440];
static FATFS filesystem;

extern char __HeapLimit, __end__;

static int run_probe(char action, const char *name)
{
    FIL file;
    uint8_t block[512];
    UINT transferred = 0;
    FRESULT result = f_mount(&filesystem, "0:", 1);
    int ok = 0;
    if (result != FR_OK) {
        printf("FAIL mount FatFs=%u\n", (unsigned)result);
        return 0;
    }

    BYTE mode = action == 'w' ? FA_WRITE | FA_CREATE_NEW : FA_READ;
    result = f_open(&file, name, mode);
    if (result != FR_OK) {
        printf("FAIL open FatFs=%u\n", (unsigned)result);
        goto unmount;
    }

    if (action == 'r' && f_size(&file) != TEST_BYTES) {
        puts("FAIL file length");
        goto close_file;
    }

    uint32_t checksum = 2166136261u;
    for (unsigned offset = 0; offset < TEST_BYTES; offset += sizeof block) {
        if (action == 'w') {
            for (unsigned i = 0; i < sizeof block; ++i)
                block[i] = (uint8_t)((offset + i) ^ ((offset + i) >> 8));
            result = f_write(&file, block, sizeof block, &transferred);
        } else {
            result = f_read(&file, block, sizeof block, &transferred);
        }
        if (result != FR_OK || transferred != sizeof block) {
            printf("FAIL transfer FatFs=%u bytes=%u\n", (unsigned)result, transferred);
            goto close_file;
        }
        for (unsigned i = 0; i < sizeof block; ++i) {
            if (block[i] != (uint8_t)((offset + i) ^ ((offset + i) >> 8))) {
                printf("FAIL data at %u\n", offset + i);
                goto close_file;
            }
            checksum = (checksum ^ block[i]) * 16777619u;
        }
    }

    if (action == 'w' && (result = f_sync(&file)) != FR_OK) {
        printf("FAIL sync FatFs=%u\n", (unsigned)result);
        goto close_file;
    }
    ok = 1;

close_file:
    result = f_close(&file);
    if (result != FR_OK) {
        printf("FAIL close FatFs=%u\n", (unsigned)result);
        ok = 0;
    }
    if (ok)
        printf("OK %c %s bytes=%u checksum=%08" PRIx32 "\n",
               action, name, TEST_BYTES, checksum);

unmount:
    f_mount(NULL, "0:", 0);
    return ok;
}

static void handle_command(const char *line)
{
    if (strlen(line) != 10 || (line[0] != 'r' && line[0] != 'w') ||
        line[1] != ' ' || strspn(line + 2, "0123456789ABCDEF") != 8) {
        puts("FAIL expected w or r and an eight-digit uppercase hex ID");
        return;
    }
    char name[17];
    snprintf(name, sizeof name, "0:/%s.NHP", line + 2);

    game_static[0] = 1;
    game_static[sizeof game_static - 1] = 2;
    volatile uint8_t *workload = malloc(HEAP_WORKLOAD);
    if (!workload) {
        puts("FAIL 64 KiB workload allocation");
        return;
    }
    for (unsigned i = 0; i < HEAP_WORKLOAD; ++i)
        workload[i] = (uint8_t)i;

    probe_mark_stack();
    int ok = run_probe(line[0], name);
    size_t peak_stack = probe_stack_used();
    struct mallinfo heap = mallinfo();
    for (unsigned i = 0; i < HEAP_WORKLOAD; ++i) {
        if (workload[i] != (uint8_t)i) {
            puts("FAIL heap sentinel");
            ok = 0;
            break;
        }
    }
    free((void *)workload);

    printf("MEM extra_static=%zu heap_span=%zu arena=%d live=%d stack_used=%zu stack_reserved=%zu\n",
           sizeof game_static, (size_t)((uintptr_t)&__HeapLimit - (uintptr_t)&__end__),
           heap.arena, heap.uordblks, peak_stack,
           probe_stack_reserved());
    puts(ok ? "PASS" : "FAIL");
}

int main(void)
{
    stdio_init_all();
    stdio_filter_driver(&stdio_uart);
    puts("Pico H SD/memory probe ready");
    /* UART getchar does not provide host tty line editing. */
    char command[16];
    size_t length = 0;
    for (;;) {
        int c = getchar();
        if (c == '\r' || c == '\n') {
            if (length && length < sizeof command) {
                command[length] = '\0';
                handle_command(command);
            }
            length = 0;
        } else if (length < sizeof command) {
            command[length++] = (char)c;
        }
    }
}
