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
enum { ERASE_IDLE, ERASE_PICK_PROFILE, ERASE_CONFIRM };

static game_playground entries[MENU_CAPACITY];
static int game_count, selected, first_visible;
static bool running, local_game;
static bool wide_font = true;
static char pending[96], command[sizeof pending];
static size_t pending_offset, pending_length;
static size_t command_length;
static unsigned serial_escape;
static bool command_overflow, skip_lf;
static bool serial_menu_seen;
static absolute_time_t shortcut_enter_until;
static unsigned erase_state, erase_profile, animation_frames;
static const char *notice = "";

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
                const char *detail = entry->saves == (GAME_SAVE_NORMAL | GAME_SAVE_WIZARD)
                                     ? "Regular and wizard saves" :
                                     entry->saves & GAME_SAVE_NORMAL ? "Regular save" :
                                     entry->saves & GAME_SAVE_WIZARD ? "Wizard save" : "New game";
                snprintf(label, sizeof label, "%c %s    %s",
                         index == selected ? '>' : ' ', entry->id, detail);
            }
            screen_line(FIRST_GAME_ROW + i, label, index == selected);
        }
    }
    if (erase_state == ERASE_CONFIRM) {
        char question[53];
        snprintf(question, sizeof question, "Erase %s save in %s?",
                 erase_profile == GAME_SAVE_NORMAL ? "regular" : "wizard",
                 entries[selected].id);
        screen_line(23, question, true);
        screen_line(24, "Y: erase permanently   Esc: cancel", false);
    } else if (erase_state == ERASE_PICK_PROFILE) {
        screen_line(23, "Which save should be erased?", true);
        screen_line(24, "N: regular   Z: wizard   Esc: cancel", false);
    } else {
        screen_line(23, notice, false);
        screen_line(24, "", false);
    }
    panel_flush();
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
    screen_line(2, "  Up/Down: select   Enter: resume   N: regular", false);
    screen_line(3, "  Z: wizard   D: erase save   W: font   R: refresh", false);
    screen_line(4, wide_font ? "  Layout: Tamzen 6x12 (53 columns)"
                             : "  Layout: full map (80 columns)", false);
    draw_entries();
}

void handheld_startup(void)
{
    panel_init();
    refresh_menu();
}

static void launcher_key(int key, bool local)
{
    if (!local)
        serial_menu_seen = true;
    if (erase_state == ERASE_CONFIRM) {
        if (key == 'y' || key == 'Y') {
            int result = game_storage_erase_save(entries[selected].id, erase_profile);
            notice = result == 0 ? "Save erased." : "Could not erase that save.";
            erase_state = ERASE_IDLE;
            refresh_menu();
        } else if (key == '\033') {
            erase_state = ERASE_IDLE;
            draw_entries();
        }
        return;
    }
    if (erase_state == ERASE_PICK_PROFILE) {
        if (key == '\033')
            erase_state = ERASE_IDLE;
        else if (key == 'n' || key == 'N' || key == 'z' || key == 'Z') {
            erase_profile = key == 'n' || key == 'N' ? GAME_SAVE_NORMAL : GAME_SAVE_WIZARD;
            erase_state = ERASE_CONFIRM;
        }
        draw_entries();
        return;
    }
    notice = "";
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
    if (key == 'd' || key == 'D') {
        unsigned saves = entries[selected].saves;
        if (!saves) {
            notice = "No save to erase for this entry.";
        } else if (saves == (GAME_SAVE_NORMAL | GAME_SAVE_WIZARD)) {
            erase_state = ERASE_PICK_PROFILE;
        } else {
            erase_profile = saves;
            erase_state = ERASE_CONFIRM;
        }
        draw_entries();
        return;
    }
    int next = selected;
    switch (key) {
    case PANEL_KEY_UP: case 'k': if (next > 0) --next; break;
    case PANEL_KEY_DOWN: case 'j': if (next + 1 < game_count) ++next; break;
    case '\n': case '\r': case 'n': case 'N': case 'z': case 'Z': {
        const game_playground *entry = &entries[selected];
        bool wizard = key == 'z' || key == 'Z' ||
                      ((key == '\n' || key == '\r') && !(entry->saves & GAME_SAVE_NORMAL)
                        && (entry->saves & GAME_SAVE_WIZARD));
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
    /* Accept the old key-then-Enter habit without interpreting its Enter
       as a second action (or an answer in a game that just started). */
    bool trailing_enter = (key == '\r' || key == '\n') && !time_reached(shortcut_enter_until);
    shortcut_enter_until = nil_time;
    if (trailing_enter)
        return -1;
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
        if (erase_state != ERASE_IDLE)
            launcher_key(key, false);
        serial_escape = 1;
        return;
    }
    /* Do not capture lowercase r: it starts the serial root command.
       The documented uppercase R is an immediate refresh. */
    if (key > 0 && !command_length && !command_overflow && strchr("jknNzZdDyYRwW", key)) {
        launcher_key(key, false);
        shortcut_enter_until = make_timeout_time_ms(250);
        return;
    }
    if (key == '\n') {
        if (command_overflow) {
            puts("ERR command is too long");
            fflush(stdout);
        } else if (command_length == 0) {
            /* There is no cable-open event on the UART pins. The first
               empty input shows the picker rather than launching blind. */
            launcher_key(!serial_menu_seen && erase_state == ERASE_IDLE ? '?' : key, false);
        } else if (command_length == 1 && strchr("r?", command[0])) {
            launcher_key(command[0], false);
        } else if (erase_state == ERASE_IDLE) {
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

/* Upstream asks for a frame delay during projectile and beam animation.
   Flush before waiting; otherwise the LCD only sees the final input frame. */
void __wrap_tty_delay_output(void)
{
    fflush(stdout);
    panel_set_cursor(false);
    uint32_t before = panel_get_stats().lcd_spans;
    panel_flush();
    if (panel_get_stats().lcd_spans != before)
        ++animation_frames;
    sleep_ms(32);
    panel_set_cursor(true);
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
           " max_us=%" PRIu32 " cursor_updates=%" PRIu32 " animation_frames=%u"
           " key_reads=%" PRIu32 " key_errors=%" PRIu32
           " key_events=%" PRIu32 "\n",
           s.lcd_spans, s.lcd_pixels, s.lcd_last_flush_us, s.lcd_max_flush_us,
           s.lcd_cursor_updates, animation_frames,
           s.keyboard_reads, s.keyboard_errors, s.keyboard_events);
    if (!running)
        printf("PANEL launcher_readback=%s\n", panel_check_launcher_pixels() ? "ok" : "unconfirmed");
}
