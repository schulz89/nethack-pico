#include "pico/stdlib.h"

#if PICO_RP2350
#include <time.h>

#include "ff.h"

/* No wall clock is provisioned. Use the same synthetic starting date as
 * Pico H, advancing from the SDK's monotonic timer. */
time_t time(time_t *result)
{
    time_t now = 1767225600 + time_us_64() / 1000000; /* 2026-01-01 UTC */
    if (result)
        *result = now;
    return now;
}

DWORD get_fattime(void)
{
    time_t now = time(NULL);
    struct tm date;
    gmtime_r(&now, &date);
    return ((DWORD) (date.tm_year - 80) << 25)
         | ((DWORD) (date.tm_mon + 1) << 21)
         | ((DWORD) date.tm_mday << 16)
         | ((DWORD) date.tm_hour << 11)
         | ((DWORD) date.tm_min << 5)
         | ((DWORD) date.tm_sec / 2);
}

void game_clock_init(void)
{
    /* The SDK starts the monotonic timer before main. */
}
#else
#include "hardware/rtc.h"
#include "rtc.h"

void game_clock_init(void)
{
    time_init();
    datetime_t clock;
    if (!rtc_get_datetime(&clock) || clock.year < 2026) {
        const datetime_t fallback = {.year = 2026, .month = 1, .day = 1, .dotw = 4};
        rtc_set_datetime(&fallback);
    }
}
#endif
