#include "picocalc_panel.h"
#include "text_terminal.h"

#include <string.h>

#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"

#include "tom_thumb_font.h"
#include "tamzen_font.h"

enum {
    LCD_CLOCK = 10, LCD_MOSI = 11, LCD_MISO = 12, LCD_CS = 13, LCD_DC = 14, LCD_RESET = 15,
    LCD_WIDTH = 320, LCD_HEIGHT = 320, CELL_WIDTH = 4, CELL_HEIGHT = 12,
    KBD_SDA = 6, KBD_SCL = 7, KBD_ADDR = 0x1f, KBD_FIFO = 0x09,
    KBD_PRESSED = 1, KBD_HELD = 2, KBD_RELEASED = 3,
    KBD_READ_DELAY_US = 16000, KBD_IDLE_DELAY_US = 4000
};
_Static_assert(TERM_COLUMNS * CELL_WIDTH == LCD_WIDTH, "text must fit LCD width");
_Static_assert(TERM_ROWS * CELL_HEIGHT <= LCD_HEIGHT, "text must fit LCD height");

static text_terminal terminal;
static panel_stats stats;
static uint8_t scanline[LCD_WIDTH * 3];
static absolute_time_t keyboard_due;
static bool fifo_pending, ctrl;
static bool show_cursor, cursor_drawn;
static unsigned cursor_x, cursor_y;

static const uint8_t terminal_palette[17][3] = {
    {252,252,252}, /* Default foreground; the background stays black. */
    {0,0,0},       {192,48,48},   {44,168,64},    {180,120,36},
    {64,112,204},  {160,68,180},  {44,160,172},   {192,192,192},
    {104,104,104}, {252,108,52},  {104,252,128},  {252,228,84},
    {112,168,252}, {236,108,252}, {104,236,252},  {252,252,252},
};

static void lcd_cmd_in_window(uint8_t cmd, const uint8_t *data, size_t length)
{
    gpio_put(LCD_DC, 0);
    spi_write_blocking(spi1, &cmd, 1);
    gpio_put(LCD_DC, 1);
    if (length)
        spi_write_blocking(spi1, data, length);
}

static void lcd_window(unsigned x, unsigned y, unsigned width, unsigned height, uint8_t command)
{
    unsigned right = x + width - 1;
    unsigned bottom = y + height - 1;
    gpio_put(LCD_CS, 0);
    lcd_cmd_in_window(0x2a, (uint8_t[]){x >> 8, x, right >> 8, right}, 4);
    lcd_cmd_in_window(0x2b, (uint8_t[]){y >> 8, y, bottom >> 8, bottom}, 4);
    lcd_cmd_in_window(command, NULL, 0);
}

static void lcd_init(void)
{
    /* PicoCalc v2.0 display settings, from ClockworkPi's lcdspi example.
       RGB666 (three bytes on the wire) matches the stock initialization. */
    static const struct {
        uint8_t command, length, data[15];
    } init[] = {
        {0xe0, 15, {0x00,0x03,0x09,0x08,0x16,0x0a,0x3f,0x78,0x4c,0x09,0x0a,0x08,0x16,0x1a,0x0f}},
        {0xe1, 15, {0x00,0x16,0x19,0x03,0x0f,0x05,0x32,0x45,0x46,0x04,0x0e,0x0d,0x35,0x37,0x0f}},
        {0xc0, 2, {0x17,0x15}}, {0xc1, 1, {0x41}}, {0xc5, 3, {0x00,0x12,0x80}},
        {0x36, 1, {0x48}}, {0x3a, 1, {0x66}}, {0xb0, 1, {0x00}}, {0xb1, 1, {0xa0}},
        {0x21, 0, {0}}, {0xb4, 1, {0x02}}, {0xb6, 3, {0x02,0x02,0x3b}},
        {0xb7, 1, {0xc6}}, {0xe9, 1, {0x00}}, {0xf7, 4, {0xa9,0x51,0x2c,0x82}},
        {0x11, 0, {0}}, {0x29, 0, {0}}
    };
    spi_init(spi1, 25000000);
    gpio_set_function(LCD_CLOCK, GPIO_FUNC_SPI);
    gpio_set_function(LCD_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(LCD_MISO, GPIO_FUNC_SPI);
    for (unsigned pin = LCD_CS; pin <= LCD_RESET; ++pin) {
        gpio_init(pin);
        gpio_put(pin, 1);
        gpio_set_dir(pin, GPIO_OUT);
    }
    sleep_ms(10);
    gpio_put(LCD_RESET, 0);
    sleep_ms(10);
    gpio_put(LCD_RESET, 1);
    sleep_ms(200);
    for (unsigned i = 0; i < count_of(init); ++i) {
        gpio_put(LCD_CS, 0);
        lcd_cmd_in_window(init[i].command, init[i].data, init[i].length);
        gpio_put(LCD_CS, 1);
        if (init[i].command == 0x11 || init[i].command == 0x29)
            sleep_ms(120);
    }
    lcd_window(0, 0, LCD_WIDTH, LCD_HEIGHT, 0x2c);
    for (unsigned row = 0; row < LCD_HEIGHT; ++row)
        spi_write_blocking(spi1, scanline, sizeof scanline);
    gpio_put(LCD_CS, 1);
}

void panel_init(void)
{
    i2c_init(i2c1, 10000);
    gpio_set_function(KBD_SDA, GPIO_FUNC_I2C);
    gpio_set_function(KBD_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(KBD_SDA);
    gpio_pull_up(KBD_SCL);
    lcd_init();
    panel_reset(TERM_COLUMNS, TERM_ROWS);
}

void panel_reset(unsigned columns, unsigned rows)
{
    cursor_drawn = false;
    term_reset(&terminal, columns, rows);
}

void panel_set_cursor(bool enabled)
{
    show_cursor = enabled;
}

void panel_write(const char *bytes, size_t length)
{
    term_write(&terminal, bytes, length);
}

static void draw_span(unsigned row, unsigned first, unsigned end)
{
    bool large = terminal.columns == TERM_LARGE_COLUMNS;
    unsigned cell_width = large ? 6 : CELL_WIDTH;
    /* The 53-column grid leaves two pixels at the right. Repaint those
       when the last cell changes so switching modes can't leave scraps. */
    unsigned width = end == terminal.columns ? LCD_WIDTH - first * cell_width
                                            : (end - first) * cell_width;
    lcd_window(first * cell_width, row * CELL_HEIGHT, width, CELL_HEIGHT, 0x2c);
    for (unsigned y = 0; y < CELL_HEIGHT; ++y) {
        uint8_t *pixel = scanline;
        for (unsigned x = first; x < end; ++x) {
            const term_cell *c = &terminal.cells[row][x];
            unsigned index = c->character - ' ';
            unsigned bits = large ? tamzen_glyphs[index][y] : (ascii_glyphs[index] >> ((y / 2) * 4)) & 0xf;
            unsigned mask = (1u << cell_width) - 1;
            if (y >= CELL_HEIGHT - 2 && (c->style & TERM_UNDERLINE))
                bits = mask;
            bool cursor = cursor_drawn && x == cursor_x && row == cursor_y;
            if (c->style & TERM_REVERSE)
                bits ^= mask;
            unsigned color = (c->style & TERM_FG_MASK) >> TERM_FG_SHIFT;
            if (color >= TERM_FG_STANDARD && color < TERM_FG_BRIGHT && (c->style & TERM_BOLD))
                color += TERM_FG_BRIGHT - TERM_FG_STANDARD;
            for (unsigned p = 0; p < cell_width; ++p) {
                if (cursor && y >= CELL_HEIGHT - 2) {
                    *pixel++ = 0xfc;
                    *pixel++ = 0xd0;
                    *pixel++ = 0x20;
                    continue;
                }
                bool set = bits & (1u << p);
                *pixel++ = set ? terminal_palette[color][0] : 0;
                *pixel++ = set ? terminal_palette[color][1] : 0;
                *pixel++ = set ? terminal_palette[color][2] : 0;
            }
        }
        memset(pixel, 0, scanline + width * 3 - pixel);
        spi_write_blocking(spi1, scanline, width * 3);
    }
    gpio_put(LCD_CS, 1);
    ++stats.lcd_spans;
    stats.lcd_pixels += width * CELL_HEIGHT;
}

void panel_flush(void)
{
    if (cursor_drawn && (!show_cursor || cursor_x != terminal.x || cursor_y != terminal.y)) {
        term_damage_cell(&terminal, cursor_x, cursor_y);
        cursor_drawn = false;
    }
    if (show_cursor && !cursor_drawn) {
        cursor_x = terminal.x;
        cursor_y = terminal.y;
        cursor_drawn = true;
        ++stats.lcd_cursor_updates;
        term_damage_cell(&terminal, cursor_x, cursor_y);
    }
    uint32_t start = time_us_32();
    bool drew = false;
    for (unsigned row = 0; row < TERM_ROWS; ++row) {
        unsigned first = terminal.dirty_start[row];
        unsigned end = terminal.dirty_end[row];
        if (first < end) {
            draw_span(row, first, end);
            terminal.dirty_start[row] = TERM_COLUMNS;
            terminal.dirty_end[row] = 0;
            drew = true;
        }
    }
    if (drew) {
        stats.lcd_last_flush_us = time_us_32() - start;
        if (stats.lcd_last_flush_us > stats.lcd_max_flush_us)
            stats.lcd_max_flush_us = stats.lcd_last_flush_us;
    }
}

int panel_key(void)
{
    if (!time_reached(keyboard_due))
        return -1;
    uint8_t fifo = KBD_FIFO;
    if (!fifo_pending) {
        fifo_pending = i2c_write_timeout_us(i2c1, KBD_ADDR, &fifo, 1, false, 3500) == 1;
        if (!fifo_pending)
            ++stats.keyboard_errors;
        keyboard_due = make_timeout_time_us(fifo_pending ? KBD_READ_DELAY_US : 40000);
        return -1;
    }

    uint8_t message[2];
    fifo_pending = false;
    if (i2c_read_timeout_us(i2c1, KBD_ADDR, message, sizeof message, false, 4500) != 2) {
        ++stats.keyboard_errors;
        keyboard_due = make_timeout_time_us(40000);
        return -1;
    }
    ++stats.keyboard_reads;
    keyboard_due = make_timeout_time_us(message[0] ? 0 : KBD_IDLE_DELAY_US);
    unsigned state = message[0], key = message[1];
    /* Support both the current modifier code and the stock BIOS's hold
       notification, without treating a plain typed tilde as Ctrl. */
    if (key == 0xa5 || (key == 0x7e && (state == KBD_HELD || ctrl))) {
        ctrl = state != KBD_RELEASED && state != 0;
        return -1;
    }
    if (state != KBD_PRESSED || !key)
        return -1;
    ++stats.keyboard_events;
    if (ctrl && ((key >= 'a' && key <= 'z') || (key >= 'A' && key <= 'Z')))
        return key & 0x1f;
    switch (key) {
    case 0xb1: return '\033';
    case 0x08: case 0xd4: return 127;
    default: return key;
    }
}

panel_stats panel_get_stats(void)
{
    return stats;
}

static unsigned read_pixel(unsigned x, unsigned y)
{
    uint8_t bytes[4];
    spi_set_baudrate(spi1, 6000000);
    lcd_window(x, y, 1, 1, 0x2e);
    spi_read_blocking(spi1, 0xff, bytes, sizeof bytes);
    gpio_put(LCD_CS, 1);
    spi_set_baudrate(spi1, 25000000);
    /* The first byte is dummy; channel order doesn't matter for black/white. */
    return (bytes[1] & 0xfc) + (bytes[2] & 0xfc) + (bytes[3] & 0xfc);
}

bool panel_check_launcher_pixels(void)
{
    panel_flush();
    /* White space in the reversed title versus black beneath the text grid. */
    return read_pixel(0, 0) == 3 * 0xfc &&
           read_pixel(LCD_WIDTH - 1, LCD_HEIGHT - 1) == 0;
}
