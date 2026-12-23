#ifndef NTPUTIL_H
#define NTPUTIL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Query an NTP/SNTP server and return Unix epoch seconds (0 on error). */
uint64_t get_time(char *server);

/* Set local system clock (CLOCK_REALTIME) using Unix epoch seconds. */
void set_time(uint64_t time_sec);

/* Sync given Unix epoch seconds (or current system time if epoch_sec == 0) to RTC. */
int sync_to_rtc(uint64_t epoch_sec);

#ifdef __cplusplus
}
#endif

#endif /* NTPUTIL_H */