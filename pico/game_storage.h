#ifndef NH_GAME_STORAGE_H
#define NH_GAME_STORAGE_H

#include <stddef.h>

/* Directory supplied by the release SD package. */
#define GAME_MAIN_ID "4E484143"

enum { GAME_SAVE_NORMAL = 1, GAME_SAVE_WIZARD = 2 };
typedef struct {
    char id[9];
    unsigned saves;
} game_playground;

/* A fresh, single-user FatFs playground on the mainboard SD card. */
int game_storage_select(const char *name);
int game_storage_prepare_play(const char **failed_file);
int game_storage_list(game_playground *entries, size_t capacity);
int game_storage_erase_save(const char *id, unsigned profile);
void game_storage_sync(void);
void game_sample_memory(void);
int game_console_input(void *buffer, size_t length);
void game_console_display(const void *buffer, size_t length);

#endif
