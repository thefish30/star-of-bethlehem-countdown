#pragma once
#include <time.h>

typedef enum { CD_DAYS = 0, CD_EVE = 1, CD_XMAS = 2 } CdKind;

typedef struct {
  CdKind kind;
  int days;     // whole days left (CD_DAYS)
  int hours;    // hours left (remainder after days for CD_DAYS; total for CD_EVE)
  int minutes;  // minutes left (CD_EVE only)
} Countdown;

// Exact elapsed time from `now` to the next Dec 25 00:00 local time.
// Dec 25 itself -> CD_XMAS. Dec 24 -> CD_EVE (under 24h). Otherwise days + hours.
// Dec 26-31 target next year's Dec 25. mktime with tm_isdst=-1 handles DST/years.
static inline Countdown countdown_compute(time_t now) {
  Countdown c = { CD_DAYS, 0, 0, 0 };
  struct tm *lt = localtime(&now);
  int year = lt->tm_year, mon = lt->tm_mon, mday = lt->tm_mday;
  if (mon == 11 && mday == 25) { c.kind = CD_XMAS; return c; }
  if (mon == 11 && mday > 25) year += 1;
  struct tm t;
  t.tm_year = year; t.tm_mon = 11; t.tm_mday = 25;
  t.tm_hour = 0; t.tm_min = 0; t.tm_sec = 0; t.tm_isdst = -1;
  long diff = (long)(mktime(&t) - now);
  if (diff <= 0) { c.kind = CD_XMAS; return c; }
  if (mon == 11 && mday == 24) {
    c.kind = CD_EVE;
    c.hours = (int)(diff / 3600);
    c.minutes = (int)((diff % 3600) / 60);
  } else {
    c.days = (int)(diff / 86400);
    c.hours = (int)((diff % 86400) / 3600);
  }
  return c;
}
