#ifndef NH_HANDHELD_SESSION_H
#define NH_HANDHELD_SESSION_H

#include <stdbool.h>

void handheld_startup(void);
void handheld_start_error(const char *file);
void handheld_begin_game(bool local);
void handheld_game_ended(int status);
void handheld_print_stats(void);
int game_terminal_rows(void);
int game_terminal_columns(void);

#endif
