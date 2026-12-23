#include "ntp_util.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/rtc.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define NTP_PORT "123"
#define NTP_EPOCH_OFFSET 2208988800ULL /* Seconds from 1900-01-01 to 1970-01-01 */
#define NTP_PACKET_SIZE 48
#define NTP_LI_VN_MODE_CLIENT 0x23    /* LI=0 (no warning), VN=4 (NTPv4), Mode=3 (client) */

#define RTC_DEVICE "/dev/rtc0"

/* Query an NTP/SNTP server and return Unix epoch seconds (0 on error). */
uint64_t get_time(char *server) {
    if (!server || *server == '\0') {
        fprintf(stderr, "Error: invalid NTP server\n");
        return 0;
    }

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;     /* Support IPv4 and IPv6 */
    hints.ai_socktype = SOCK_DGRAM;  /* UDP */

    struct addrinfo *res = NULL;
    int gai_err = getaddrinfo(server, NTP_PORT, &hints, &res);
    if (gai_err != 0 || !res) {
        fprintf(stderr, "Error resolving NTP server '%s': %s\n", server, gai_strerror(gai_err));
        return 0;
    }

    int sockfd = -1;
    for (struct addrinfo *rp = res; rp != NULL; rp = rp->ai_next) {
        sockfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (sockfd < 0) {
            continue;
        }

        struct timeval tv = { .tv_sec = 3, .tv_usec = 0 };
        setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

        uint8_t packet[NTP_PACKET_SIZE];
        memset(packet, 0, sizeof(packet));
        packet[0] = NTP_LI_VN_MODE_CLIENT;

        ssize_t sent = sendto(sockfd, packet, sizeof(packet), 0, rp->ai_addr, rp->ai_addrlen);
        if (sent != (ssize_t)sizeof(packet)) {
            close(sockfd);
            sockfd = -1;
            continue;
        }

        ssize_t recvd = recvfrom(sockfd, packet, sizeof(packet), 0, NULL, NULL);
        if (recvd < (ssize_t)sizeof(packet)) {
            close(sockfd);
            sockfd = -1;
            continue;
        }

        /* Transmit Timestamp occupies bytes 40..47 (seconds in bytes 40..43, big-endian) */
        uint32_t ntp_secs_be = 0;
        memcpy(&ntp_secs_be, &packet[40], sizeof(ntp_secs_be));
        uint64_t ntp_secs = ntohl(ntp_secs_be);

        close(sockfd);
        freeaddrinfo(res);

        if (ntp_secs < NTP_EPOCH_OFFSET) {
            fprintf(stderr, "Error: invalid NTP timestamp received from '%s'\n", server);
            return 0;
        }

        return ntp_secs - NTP_EPOCH_OFFSET;
    }

    fprintf(stderr, "Error: failed to query NTP server '%s': %s\n", server, strerror(errno));
    close(sockfd);
    freeaddrinfo(res);
    return 0;
}

/* Set local system clock (CLOCK_REALTIME) using Unix epoch seconds. */
void set_time(uint64_t time_sec) {
    struct timespec ts;
    ts.tv_sec = (time_t)time_sec;
    ts.tv_nsec = 0;

    if (clock_settime(CLOCK_REALTIME, &ts) != 0) {
        fprintf(stderr, "Error setting system time: %s\n", strerror(errno));
    }
}

/* Sync given Unix epoch seconds (or current system time if epoch_sec == 0) to RTC. */
int sync_to_rtc(uint64_t epoch_sec) {
    time_t target_time = (epoch_sec > 0) ? (time_t)epoch_sec : time(NULL);
    if (target_time == (time_t)-1) {
        fprintf(stderr, "Error getting current time: %s\n", strerror(errno));
        return -1;
    }

    struct tm utc_tm;
    if (gmtime_r(&target_time, &utc_tm) == NULL) {
        fprintf(stderr, "Error converting timestamp to UTC: %s\n", strerror(errno));
        return -1;
    }

    struct rtc_time rtc_tm;
    memset(&rtc_tm, 0, sizeof(rtc_tm));
    rtc_tm.tm_sec  = utc_tm.tm_sec;
    rtc_tm.tm_min  = utc_tm.tm_min;
    rtc_tm.tm_hour = utc_tm.tm_hour;
    rtc_tm.tm_mday = utc_tm.tm_mday;
    rtc_tm.tm_mon  = utc_tm.tm_mon;
    rtc_tm.tm_year = utc_tm.tm_year;
    rtc_tm.tm_wday = utc_tm.tm_wday;
    rtc_tm.tm_yday = utc_tm.tm_yday;
    rtc_tm.tm_isdst = 0; /* RTCs store UTC without DST */

    int fd = open(RTC_DEVICE, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "Error opening '%s': %s\n", RTC_DEVICE, strerror(errno));
        return -1;
    }

    if (ioctl(fd, RTC_SET_TIME, &rtc_tm) < 0) {
        fprintf(stderr, "Error setting RTC time on '%s': %s\n", RTC_DEVICE, strerror(errno));
        close(fd);
        return -1;
    }

    if (close(fd) < 0) {
        fprintf(stderr, "Error closing '%s': %s\n", RTC_DEVICE, strerror(errno));
        return -1;
    }

    return 0;
}