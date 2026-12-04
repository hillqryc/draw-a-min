#include <time.h>
#include "ff.h"
#include "my_rtc.h"

// No hardware RTC is available in this project.
// Use a fixed timestamp for FatFs file creation.

time_t epochtime = 0;

void time_init(void)
{
    epochtime = 0;
}

time_t time(time_t *pxTime)
{
    if (pxTime != NULL) {
        *pxTime = epochtime;
    }

    return epochtime;
}

DWORD get_fattime(void)
{
    // FAT timestamp: January 1, 2026, 00:00:00
    DWORD year  = 2026 - 1980;
    DWORD month = 1;
    DWORD day   = 1;
    DWORD hour  = 0;
    DWORD min   = 0;
    DWORD sec   = 0;

    return (year << 25) |
           (month << 21) |
           (day << 16) |
           (hour << 11) |
           (min << 5) |
           (sec / 2);
}