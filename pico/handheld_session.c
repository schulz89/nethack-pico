#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "game_storage.h"
#include "handheld_session.h"
#include "picocalc_panel.h"
#include "text_terminal.h"

enum { MENU_CAPACITY = 32, VISIBLE_GAMES = 18, FIRST_GAME_ROW = 5 };

static game_playground entries[MENU_CAPACITY];
static int game_count, selected, first_visible;
static bool running, local_game;
static bool wide_font = true;
static char pending[96], command[sizeof pending];
static size_t pending_offset, pending_length;
static size_t command_length;
static unsigned serial_escape;
static bool command_overflow, skip_lf;

static void screen_line(unsigned row, const char *message, bool highlight)
{
    char output[112];
    int length = snprintf(output, sizeof output, "\033[%u;1H\033[K%s%.80s\033[0m",
                          row, highlight ? "\033[7m" : "", message);
    if (length > 0 && (size_t)length < sizeof output) {
        panel_write(output, length);
        if (!running && row <= 24)
            stdio_put_string(output, length, false, true);
    }
}

static void draw_entries(void)
{
    if (game_count <= 0) {
        screen_line(FIRST_GAME_ROW, game_count < 0 ? "Cannot read SD card." : "No staged games on SD.", false);
        screen_line(FIRST_GAME_ROW + 1, "Use the serial tools to stage game data. R retries.", false);
    } else {
        for (int i = 0; i < VISIBLE_GAMES; ++i) {
            int index = i + first_visible;
            char label[56] = "";
            if (index < game_count) {
                const game_playground *entry = &entries[index];
                const char *detail = entry->saves & GAME_SAVE_NORMAL ? "Saved game" :
                                     entry->saves & GAME_SAVE_WIZARD ? "Wizard save" : "New game";
                snprintf(label, sizeof label, "%c %s    %s",
                         index == selected ? '>' : ' ', entry->id, detail);
            }
            screen_line(FIRST_GAME_ROW + i, label, index == selected);
        }
    }
    panel_flush();
    static const char prompt[] = "\033[24;1H\033[KSelect with arrows/Enter, or type a command. ";
    stdio_put_string(prompt, sizeof prompt - 1, false, true);
}

static void refresh_menu(void)
{
    game_count = game_storage_list(entries, MENU_CAPACITY);
    selected = first_visible = 0;
    for (int i = 0; i < game_count; ++i) {
        if (entries[i].saves) {
            selected = i;
            break;
        }
    }
    if (selected >= VISIBLE_GAMES)
        first_visible = selected - VISIBLE_GAMES + 1;

    panel_set_cursor(false);
    panel_reset(wide_font ? TERM_LARGE_COLUMNS : TERM_COLUMNS, TERM_ROWS);
    stdio_puts_raw("\033[H\033[2J");
    screen_line(1, "  NetHack 3.6.7", true);
    screen_line(3, "  Up/Down: select   Enter: play   N: regular game", false);
    screen_line(25, wide_font ? "  W: full map (80 cols)   R: refresh"
                              : "  W: Tamzen (53 cols)   R: refresh", false);
    draw_entries();
}

void handheld_startup(void)
{
    panel_init();
    refresh_menu();
}

static void launcher_key(int key, bool local)
{
    if (key == 'w' || key == 'W') {
        wide_font = !wide_font;
        refresh_menu();
        return;
    }
    if (key == 'r' || key == 'R' || key == '?') {
        refresh_menu();
        return;
    }
    if (game_count <= 0)
        return;
    int next = selected;
    switch (key) {
    case PANEL_KEY_UP: case 'k': if (next > 0) --next; break;
    case PANEL_KEY_DOWN: case 'j': if (next + 1 < game_count) ++next; break;
    case '\n': case '\r': case 'n': case 'N': {
        const game_playground *entry = &entries[selected];
        bool wizard = (key == '\n' || key == '\r') &&
                      !(entry->saves & GAME_SAVE_NORMAL) && (entry->saves & GAME_SAVE_WIZARD);
        const char *mode = local ? (wizard ? "local" : "local-normal")
                                 : (wizard ? "serial" : "serial-normal");
        pending_length = snprintf(pending, sizeof pending, "%s %s\n", mode, entry->id);
        pending_offset = 0;
        return;
    }
    default: return;
    }
    if (next == selected)
        return;
    selected = next;
    if (selected < first_visible)
        first_visible = selected;
    else if (selected >= first_visible + VISIBLE_GAMES)
        first_visible = selected - VISIBLE_GAMES + 1;
    draw_entries();
}

static int uart_key(void)
{
    int key = getchar_timeout_us(0);
    if (key < 0)
        return -1;
    if (skip_lf && key == '\n') {
        skip_lf = false;
        return -1;
    }
    skip_lf = key == '\r';
    return skip_lf ? '\n' : key;
}

static void serial_launcher_key(int key)
{
    if (serial_escape == 2) {
        if (key == 'A' || key == 'B')
            launcher_key(key == 'A' ? PANEL_KEY_UP : PANEL_KEY_DOWN, false);
        serial_escape = 0;
        return;
    }
    if (serial_escape == 1 && (key == '[' || key == 'O')) {
        serial_escape = 2;
        return;
    }
    serial_escape = 0;
    if (key == '\033') {
        serial_escape = 1;
        return;
    }
    if (key == '\n') {
        if (command_overflow) {
            puts("ERR command is too long");
            fflush(stdout);
        } else if (command_length == 0) {
            launcher_key(key, false);
        } else if (command_length == 1 && strchr("jknNrRwW?", command[0])) {
            launcher_key(command[0], false);
        } else {
            memcpy(pending, command, command_length);
            pending[command_length] = '\n';
            pending_length = command_length + 1;
            pending_offset = 0;
        }
        command_length = 0;
        command_overflow = false;
    } else if (key == 8 || key == 127) {
        if (command_length)
            --command_length;
    } else if (key >= 32 && key < 127) {
        if (command_length + 1 < sizeof command)
            command[command_length++] = key;
        else
            command_overflow = true;
    }
}

int game_console_input(void *buffer, size_t length)
{
    if (!length)
        return 0;
    panel_flush();
    for (;;) {
        if (pending_offset < pending_length) {
            size_t remaining = pending_length - pending_offset;
            size_t size = remaining < length ? remaining : length;
            memcpy(buffer, pending + pending_offset, size);
            pending_offset += size;
            return size;
        }
        int serial = uart_key();
        if (serial >= 0) {
            if (running) {
                *(unsigned char *)buffer = serial;
                return 1;
            }
            serial_launcher_key(serial);
            continue;
        }
        int key = panel_key();
        if (key >= 0) {
            if (!running) {
                launcher_key(key, true);
                continue;
            }
            switch (key) {
            case PANEL_KEY_UP: key = 'k'; break;
            case PANEL_KEY_DOWN: key = 'j'; break;
            case PANEL_KEY_LEFT: key = 'h'; break;
            case PANEL_KEY_RIGHT: key = 'l'; break;
            }
            if (key < 128) {
                *(unsigned char *)buffer = key;
                return 1;
            }
        }
        sleep_ms(1);
    }
}

void game_console_display(const void *buffer, size_t length)
{
    /* Provisioning output (e.g. SEND per block) is serial-only. */
    if (running)
        panel_write(buffer, length);
}

void handheld_begin_game(bool local)
{
    running = true;
    local_game = local;
    panel_reset(game_terminal_columns(), game_terminal_rows());
    panel_set_cursor(true);
}

int game_terminal_rows(void)
{
    return local_game ? TERM_ROWS : 24;
}

int game_terminal_columns(void)
{
    return local_game && wide_font ? TERM_LARGE_COLUMNS : TERM_COLUMNS;
}

void handheld_game_ended(int status)
{
    panel_set_cursor(false);
    if (running) {
        screen_line(game_terminal_rows() - 1, status ? "Game stopped." : "Game ended.", true);
        screen_line(game_terminal_rows(), "Enter: return to game selection", false);
        panel_flush();
    }
    /* USB interrupts remain alive for picotool. A local or UART Enter also
       reboots, discarding the engine's globals only after the save is closed. */
    for (;;) {
        int key = panel_key();
        int serial = getchar_timeout_us(0);
        if (key == '\n' || key == '\r' || serial == '\n' || serial == '\r') {
            watchdog_reboot(0, 0, 0);
            for (;;)
                tight_loop_contents();
        }
        sleep_ms(1);
    }
}

void handheld_print_stats(void)
{
    panel_stats s = panel_get_stats();
    printf("PANEL spans=%" PRIu32 " pixels=%" PRIu32 " last_us=%" PRIu32
           " max_us=%" PRIu32 " cursor_updates=%" PRIu32
           " key_reads=%" PRIu32 " key_errors=%" PRIu32
           " key_events=%" PRIu32 "\n",
           s.lcd_spans, s.lcd_pixels, s.lcd_last_flush_us, s.lcd_max_flush_us,
           s.lcd_cursor_updates,
           s.keyboard_reads, s.keyboard_errors, s.keyboard_events);
    if (!running)
        printf("PANEL launcher_readback=%s\n", panel_check_launcher_pixels() ? "ok" : "unconfirmed");
}
