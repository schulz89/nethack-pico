#ifndef NH_PICOCALC_PANEL_H
#define NH_PICOCALC_PANEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    PANEL_KEY_UP = 0xb5,
    PANEL_KEY_DOWN = 0xb6,
    PANEL_KEY_LEFT = 0xb4,
    PANEL_KEY_RIGHT = 0xb7
};

typedef struct {
    uint32_t lcd_spans;
    uint32_t lcd_pixels;
    uint32_t lcd_last_flush_us;
    uint32_t lcd_max_flush_us;
    uint32_t lcd_cursor_updates;
    uint32_t keyboard_reads;
    uint32_t keyboard_errors;
    uint32_t keyboard_events;
} panel_stats;

void panel_init(void);
void panel_reset(unsigned columns, unsigned rows);
void panel_set_cursor(bool enabled);
void panel_write(const char *bytes, size_t length);
void panel_flush(void);
int panel_key(void);
panel_stats panel_get_stats(void);
bool panel_check_launcher_pixels(void);

#endif
