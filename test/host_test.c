#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../src/c/countdown.h"
static time_t at(int y,int mo,int d,int h,int mi){struct tm t;memset(&t,0,sizeof t);t.tm_year=y-1900;t.tm_mon=mo-1;t.tm_mday=d;t.tm_hour=h;t.tm_min=mi;t.tm_isdst=-1;return mktime(&t);}
static void show(const char*l,time_t n){Countdown c=countdown_compute(n);printf("%-28s kind=%d days=%d hrs=%d min=%d\n",l,c.kind,c.days,c.hours,c.minutes);}
int main(){
 show("2026-12-19 15:10 (today)",at(2026,12,19,15,10));
 show("2026-12-23 15:10",at(2026,12,23,15,10));
 show("2026-12-24 00:00",at(2026,12,24,0,0));
 show("2026-12-24 15:10",at(2026,12,24,15,10));
 show("2026-12-24 23:59",at(2026,12,24,23,59));
 show("2026-12-25 00:00",at(2026,12,25,0,0));
 show("2026-12-25 23:59",at(2026,12,25,23,59));
 show("2026-12-26 00:00",at(2026,12,26,0,0));
 show("2026-12-31 23:59",at(2026,12,31,23,59));
 show("2027-01-01 00:00",at(2027,1,1,0,0));
 show("2027-03-14 12:00 (DST)",at(2027,3,14,12,0));
 show("2027-11-08 12:00",at(2027,11,8,12,0));
 return 0;}
