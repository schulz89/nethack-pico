#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/watchdog.h"
#include "pico/stdlib.h"
#include "game_storage.h"
#include "handheld_session.h"
#include "picocalc_panel.h"
#include "text_terminal.h"

enum { MENU_CAPACITY = 32, VISIBLE_GAMES = 16, FIRST_GAME_ROW = 3 };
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
static bool naming, name_local;
static char new_name[GAME_NEW_NAME_MAX + 1];
static size_t name_length;
static const char *notice = "";

static int compare_playgrounds(const void *left, const void *right)
{
    const game_playground *a = left, *b = right;
    bool main_a = !strcmp(a->id, GAME_MAIN_ID);
    bool main_b = !strcmp(b->id, GAME_MAIN_ID);
    if (main_a != main_b)
        return main_a ? -1 : 1;
    return strcmp(a->id, b->id);
}

static void slot_name(int index, char name[16])
{
    bool has_main = game_count > 0 && !strcmp(entries[0].id, GAME_MAIN_ID);
    snprintf(name, 16, "Slot %u", (unsigned)(index + !has_main));
}

static void screen_line(unsigned row, const char *message, bool highlight)
{
    char output[112];
    const char *style = highlight ? "\033[7m" : "";
    /* Put picker controls at the bottom of both terminals, not two rows
       above the LCD footer just because the serial terminal has 24 rows. */
    unsigned lcd_row = !running && row >= 22 && row <= 24 ? row + TERM_ROWS - 24 : row;
    int length = snprintf(output, sizeof output, "\033[%u;1H\033[K%s%.80s\033[0m",
                          lcd_row, style, message);
    if (length > 0 && (size_t)length < sizeof output)
        panel_write(output, length);
    if (!running && row <= 24) {
        if (lcd_row != row)
            length = snprintf(output, sizeof output, "\033[%u;1H\033[K%s%.80s\033[0m",
                              row, style, message);
        if (length > 0 && (size_t)length < sizeof output)
            stdio_put_string(output, length, false, true);
    }
}

static void draw_entries(void)
{
    if (game_count <= 0) {
        screen_line(FIRST_GAME_ROW, game_count < 0 ? "Cannot read SD card." : "No NetHack data on SD.", false);
        screen_line(FIRST_GAME_ROW + 1, game_count < 0
                    ? "R: retry SD access"
                    : "Copy NHPROBE from the release to the SD root.", false);
    } else {
        for (int i = 0; i < VISIBLE_GAMES; ++i) {
            int index = i + first_visible;
            char label[56] = "";
            if (index < game_count) {
                const game_playground *entry = &entries[index];
                char name[16], detail[40];
                slot_name(index, name);
                const char *regular = entry->regular_name[0]
                                      ? entry->regular_name : "Regular save";
                if (entry->saves == (GAME_SAVE_NORMAL | GAME_SAVE_WIZARD))
                    snprintf(detail, sizeof detail, "%.26s / wizard", regular);
                else
                    snprintf(detail, sizeof detail, "%s",
                             entry->saves & GAME_SAVE_NORMAL ? regular :
                             entry->saves & GAME_SAVE_WIZARD ? "wizard (Wizard save)" : "New game");
                snprintf(label, sizeof label, "%c %-12s %s",
                         index == selected ? '>' : ' ', name, detail);
            }
            screen_line(FIRST_GAME_ROW + i, label, index == selected);
        }
    }
    if (naming) {
        char prompt[53];
        snprintf(prompt, sizeof prompt, "Character name: %s_", new_name);
        screen_line(20, prompt, true);
        screen_line(21, "Enter: accept (blank = Player)   Esc: cancel", false);
    } else if (erase_state == ERASE_CONFIRM) {
        char question[53], name[16];
        slot_name(selected, name);
        snprintf(question, sizeof question, "Erase %s save in %s?",
                 erase_profile == GAME_SAVE_NORMAL ? "regular" : "wizard",
                 name);
        screen_line(20, question, true);
        screen_line(21, "Y: erase permanently   Esc: cancel", false);
    } else if (erase_state == ERASE_PICK_PROFILE) {
        screen_line(20, "Which save should be erased?", true);
        screen_line(21, "N: regular   Z: wizard   Esc: cancel", false);
    } else {
        screen_line(20, notice, false);
        screen_line(21, "", false);
    }
    screen_line(22, "Up/Down: select  Enter: play  N: regular  Z: wizard", false);
    screen_line(23, "D: erase save    W: layout    R: refresh", false);
    screen_line(24, wide_font ? "Layout: Tamzen 6x12 (53 columns)"
                             : "Layout: full map (80 columns)", false);
    panel_flush();
}

static void refresh_menu(void)
{
    panel_set_cursor(false);
    panel_reset(wide_font ? TERM_LARGE_COLUMNS : TERM_COLUMNS, TERM_ROWS);
    stdio_puts_raw("\033[H\033[2J");
    screen_line(1, "  NetHack 3.6.7", true);
    screen_line(FIRST_GAME_ROW, "Checking SD card...", false);
    panel_flush();

    game_count = game_storage_list(entries, MENU_CAPACITY);
    selected = first_visible = 0;
    if (game_count > 0)
        qsort(entries, (size_t)game_count, sizeof entries[0], compare_playgrounds);
    for (int i = 0; i < game_count; ++i) {
        if (entries[i].saves || !strcmp(entries[i].id, GAME_MAIN_ID)) {
            selected = i;
            break;
        }
    }
    if (selected >= VISIBLE_GAMES)
        first_visible = selected - VISIBLE_GAMES + 1;

    draw_entries();
}

void handheld_startup(void)
{
    panel_init();
    refresh_menu();
}

void handheld_start_error(const char *file)
{
    static char message[53];
    snprintf(message, sizeof message, "Cannot prepare SD file: %s", file);
    notice = message;
    draw_entries();
}

static void launch_selected(bool local, bool wizard, const char *name)
{
    const char *mode = local ? (wizard ? "local-wizard" : "local-normal")
                             : (wizard ? "serial-wizard" : "serial-normal");
    pending_length = snprintf(pending, sizeof pending, "%s %s%s%s\n",
                              mode, entries[selected].id, *name ? " " : "", name);
    pending_offset = 0;
}

static void name_key(int key)
{
    if (key == '\033') {
        naming = false;
    } else if (key == '\n' || key == '\r') {
        naming = false;
        while (name_length && new_name[name_length - 1] == ' ')
            new_name[--name_length] = '\0';
        launch_selected(name_local, false, new_name);
        return;
    } else if (key == 8 || key == 127) {
        if (name_length)
            new_name[--name_length] = '\0';
    } else if (key > 0 && key < 127 && strchr(GAME_NAME_CHARACTERS, key) &&
               name_length < GAME_NEW_NAME_MAX && (key != ' ' || name_length)) {
        new_name[name_length++] = key;
        new_name[name_length] = '\0';
    }
    draw_entries();
}

static void launcher_key(int key, bool local)
{
    if (!local)
        serial_menu_seen = true;
    if (naming) {
        name_key(key);
        return;
    }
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
        if (!wizard && !(entry->saves & GAME_SAVE_NORMAL)) {
            naming = true;
            name_local = local;
            name_length = 0;
            new_name[0] = '\0';
            draw_entries();
        } else {
            launch_selected(local, wizard, "");
        }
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
    if (naming) {
        launcher_key(key, false);
        if (key == '\033')
            serial_escape = 1;
        return;
    }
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
    stdio_printf("PANEL spans=%" PRIu32 " pixels=%" PRIu32 " last_us=%" PRIu32
           " max_us=%" PRIu32 " cursor_updates=%" PRIu32 " animation_frames=%u"
           " key_reads=%" PRIu32 " key_errors=%" PRIu32
           " key_events=%" PRIu32 "\n",
           s.lcd_spans, s.lcd_pixels, s.lcd_last_flush_us, s.lcd_max_flush_us,
           s.lcd_cursor_updates, animation_frames,
           s.keyboard_reads, s.keyboard_errors, s.keyboard_events);
    if (!running)
        stdio_printf("PANEL launcher_readback=%s\n", panel_check_launcher_pixels() ? "ok" : "unconfirmed");
}
