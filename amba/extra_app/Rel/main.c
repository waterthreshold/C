#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include "ntp_util.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <ifaddrs.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <stddef.h>

#define POT_HEADER           "CECREL"
#define POT_HEADER_LEN       6
#define POT_FOOTER           "RELEND"
#define POT_FOOTER_LEN       6
#define DEFAULT_POTFILE_PATH "/root/potmtd"
#define DEFAULT_NTP_IPADDR   "192.168.137.1"
#define MAX_POTSPACE         (8U * 1024U * 1024U)
#define POT_RESOLUTION_MIN   1U
#define POT_MAX_MINUTES      0U /* 0 = unlimited */
#define LOCK_FILE            "/tmp/potd.pid"
#define DEFAULT_TIMEZONE	0


#define POTD_VERSION		"v1.0"

struct __attribute__((packed)) blkbox_hdr {
    char ntp_server[128];
    uint64_t init_time;
	int	timezone;
    char ethif[32];
    uint8_t mac[6];
};

struct __attribute__((packed)) blkbox_state {
    uint32_t run_minute;
    uint32_t reboot_cnt;
};

static int lock_fd = -1;
static volatile sig_atomic_t keep_running = 1;

static int pot_func(const char *pot_mtd, int initialize_hdr);

static void handle_signal(int sig) {
    (void)sig;
	printf ("Receive Singanl %d\n",sig);
    keep_running = 0;
}

static void cleanup_lock(void) {
    if (lock_fd != -1) {
        flock(lock_fd, LOCK_UN);
        close(lock_fd);
        lock_fd = -1;
    }
    unlink(LOCK_FILE);
}
char *toRegion (int tz){
	switch (tz){
		case 8:
			return "Taiwan/Taipei";
			break;
		case 7:
			return "Thailand";
			break;
		default:
			return "Unknown";
			break;
	}
}

static int check_single_instance(const char *lockfile_path) {
    lock_fd = open(lockfile_path, O_RDWR | O_CREAT, 0640);
    if (lock_fd < 0) {
        perror("open lockfile");
        return -1;
    }

    if (flock(lock_fd, LOCK_EX | LOCK_NB) < 0) {
        if (errno == EWOULDBLOCK) {
            fprintf(stderr, "Error: Another potd instance is already running.\n");
        } else {
            perror("flock");
        }
        close(lock_fd);
        lock_fd = -1;
        return -1;
    }

    if (ftruncate(lock_fd, 0) < 0) {
        perror("ftruncate lockfile");
    }

    char pid_buf[32];
    int len = snprintf(pid_buf, sizeof(pid_buf), "%ld\n", (long)getpid());
    if (len > 0 && write(lock_fd, pid_buf, (size_t)len) != len) {
        perror("write pid");
    }

    return 0;
}

static int get_primary_mac(char *ifname_out, size_t ifname_sz, uint8_t mac_out[6]) {
    struct ifaddrs *ifaddr = NULL;
    if (getifaddrs(&ifaddr) == -1) {
        perror("getifaddrs");
        return -1;
    }

    int found = -1;
    for (struct ifaddrs *ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_PACKET) {
            continue;
        }
        if ((ifa->ifa_flags & IFF_LOOPBACK) || !(ifa->ifa_flags & IFF_UP)) {
            continue;
        }

        const struct sockaddr_ll *s = (const struct sockaddr_ll *)ifa->ifa_addr;
        if (s->sll_halen == 6) {
            if (ifname_out && ifname_sz > 0) {
                snprintf(ifname_out, ifname_sz, "%s", ifa->ifa_name);
            }
            memcpy(mac_out, s->sll_addr, 6);
            found = 0;
            break;
        }
    }

    freeifaddrs(ifaddr);
    return found;
}

static int validate_pot_header(int fd) {
    char magic[POT_HEADER_LEN];
    if (lseek(fd, 0, SEEK_SET) < 0) {
        perror("lseek");
        return -1;
    }
    ssize_t n = read(fd, magic, POT_HEADER_LEN);
    if (n != (ssize_t)POT_HEADER_LEN) {
        fprintf(stderr, "Failed to read POT header\n");
        return -1;
    }
    if (memcmp(magic, POT_HEADER, POT_HEADER_LEN) != 0) {
        fprintf(stderr, "Invalid POT header magic\n");
        return -1;
    }
    return 0;
}

static int writeu32_at_offset(const char *path, off_t offset, uint32_t pot_val) {
    int fd = open(path, O_RDWR);
    if (fd < 0) {
        perror("open for write");
        return -1;
    }

    if (lseek(fd, offset, SEEK_SET) < 0) {
        perror("lseek");
        close(fd);
        return -1;
    }

    ssize_t written = write(fd, &pot_val, sizeof(pot_val));
    if (written != (ssize_t)sizeof(pot_val)) {
        perror("write uint32");
        close(fd);
        return -1;
    }

    if (fsync(fd) < 0) {
        perror("fsync");
        close(fd);
        return -1;
    }

    close(fd);
    return 0;
}

static int kill_program ( ) {
	int fd = open(LOCK_FILE, O_RDONLY);
    if (fd < 0) {
        if (errno == ENOENT) {
            return 0;
        }
        perror("open lockfile for read");
        return -1;
    }
	char buf[32] = {0};
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    buf[n] = '\0';
	errno = 0;
    char *endptr = NULL;
    long val = strtol(buf, &endptr, 10);
    if (errno != 0 || endptr == buf || val <= 1) {
        fprintf(stderr, "Invalid PID in lockfile '%s': %s\n", LOCK_FILE, buf);
        return -1;
    }

    pid_t pid = (pid_t)val;
	/* Check if process exists */
	if (kill(pid, 0) != 0) {
        if (errno == ESRCH) {
            /* Process does not exist; remove stale lockfile */
            unlink(LOCK_FILE);
            return 0;
        }
        if (errno == EPERM) {
            fprintf(stderr, "Permission denied signaling PID %ld\n", (long)pid);
        } else {
            perror("kill(pid, 0)");
        }
        return -1;
    }

   
    if (kill(pid, SIGTERM) != 0) {
        perror("kill");
        return -1;
    }
	return 1;
}
/* Append a new start_time right after existing start_times, preserving footer if present. */
static int record_start_time(const char *path, uint64_t start_ts, uint32_t *out_reboot_cnt) {
    struct stat st_info;
    if (stat(path, &st_info) < 0) {
        perror("stat pot file");
        return -1;
    }
    if (st_info.st_size < (off_t)(POT_HEADER_LEN + sizeof(struct blkbox_hdr) + sizeof(struct blkbox_state)) ||
        st_info.st_size > (off_t)MAX_POTSPACE) {
        fprintf(stderr, "Invalid POT file size\n");
        return -1;
    }

    int fd = open(path, O_RDWR);
    if (fd < 0 || validate_pot_header(fd) != 0) {
        if (fd >= 0) close(fd);
        return -1;
    }

    off_t state_off = (off_t)(POT_HEADER_LEN + sizeof(struct blkbox_hdr));
    struct blkbox_state st;
    if (lseek(fd, state_off, SEEK_SET) < 0 ||
        read(fd, &st, sizeof(st)) != (ssize_t)sizeof(st)) {
        perror("read blkbox_state");
        close(fd);
        return -1;
    }

    off_t times_start = state_off + (off_t)sizeof(st);
    off_t old_times_end = times_start + (off_t)((size_t)st.reboot_cnt * sizeof(uint64_t));
    if (old_times_end > st_info.st_size) {
        fprintf(stderr, "Corrupt start_times table in POT file\n");
        close(fd);
        return -1;
    }

    size_t tail_len = (size_t)(st_info.st_size - old_times_end);
    uint8_t *tail_buf = NULL;
    if (tail_len > 0) {
        tail_buf = (uint8_t *)malloc(tail_len);
        if (!tail_buf) {
            perror("malloc tail_buf");
            close(fd);
            return -1;
        }
        if (lseek(fd, old_times_end, SEEK_SET) < 0 ||
            read(fd, tail_buf, tail_len) != (ssize_t)tail_len) {
            perror("read trailing bytes");
            free(tail_buf);
            close(fd);
            return -1;
        }
    }

    uint32_t new_cnt = st.reboot_cnt + 1;
    if (lseek(fd, old_times_end, SEEK_SET) < 0 ||
        write(fd, &start_ts, sizeof(start_ts)) != (ssize_t)sizeof(start_ts)) {
        perror("write start_time");
        free(tail_buf);
        close(fd);
        return -1;
    }

    if (tail_len > 0) {
        if (write(fd, tail_buf, tail_len) != (ssize_t)tail_len) {
            perror("rewrite trailing bytes");
            free(tail_buf);
            close(fd);
            return -1;
        }
        free(tail_buf);
    }

    off_t reboot_cnt_off = state_off + (off_t)offsetof(struct blkbox_state, reboot_cnt);
    if (lseek(fd, reboot_cnt_off, SEEK_SET) < 0 ||
        write(fd, &new_cnt, sizeof(new_cnt)) != (ssize_t)sizeof(new_cnt) ||
        fsync(fd) < 0) {
        perror("update reboot_cnt");
        close(fd);
        return -1;
    }

    close(fd);
    if (out_reboot_cnt) {
        *out_reboot_cnt = new_cnt;
    }
    return 0;
}

static int potctl_start(const char *pot_path) {
	
	if ( access (pot_path, F_OK) == 0 ) {
		printf ("%s was exist. if you want to restart the REL test please do \"potctl erase\" and \"potctl start\" again\n",pot_path);
		return -1;
	}
    int fd = open(pot_path, O_RDWR | O_CREAT, 0644);
	int ret = 0;
    if (fd < 0) {
        perror("open pot file error");
        return -1;
    }

    struct blkbox_hdr hdr;
    memset(&hdr, 0, sizeof(hdr));
    snprintf(hdr.ntp_server, sizeof(hdr.ntp_server), "%s", DEFAULT_NTP_IPADDR);
    hdr.init_time = get_time(hdr.ntp_server);
	
    if (hdr.init_time > 0) {
        set_time(hdr.init_time);
        sync_to_rtc(hdr.init_time);
    } else 
		ret = -1;
	hdr.timezone = DEFAULT_TIMEZONE;
    get_primary_mac(hdr.ethif, sizeof(hdr.ethif), hdr.mac);

    uint64_t first_start = (hdr.init_time > 0) ? hdr.init_time : (uint64_t)time(NULL);
    struct blkbox_state st = { .run_minute = 0, .reboot_cnt = 0 };

    if (write(fd, POT_HEADER, POT_HEADER_LEN) != (ssize_t)POT_HEADER_LEN ||
        write(fd, &hdr, sizeof(hdr)) != (ssize_t)sizeof(hdr) ||
        write(fd, &st, sizeof(st)) != (ssize_t)sizeof(st) ||
        write(fd, &first_start, sizeof(first_start)) != (ssize_t)sizeof(first_start) ||
        fsync(fd) < 0) {
        perror("write initial POT data");
        close(fd);
        return -1;
    }

    close(fd);
    printf("Initialized POT header at %s\n", pot_path);
	// if (ret < 0 ) 
		// exit(1);
	// else
		// return pot_func(pot_path, 1);
	return ret;
}

static int potctl_stop(const char *pot_path) {
    struct stat st_info;
    if (stat(pot_path, &st_info) < 0) {
        perror("stat pot file");
        return -1;
    }
	if ( kill_program() <= 0  ){
		return -1;
	}
    int fd = open(pot_path, O_RDWR);
    if (fd < 0 || validate_pot_header(fd) != 0) {
        if (fd >= 0) close(fd);
        return -1;
    }

    if (st_info.st_size >= (off_t)POT_FOOTER_LEN) {
        char tail[POT_FOOTER_LEN];
        if (lseek(fd, -((off_t)POT_FOOTER_LEN), SEEK_END) >= 0 &&
            read(fd, tail, POT_FOOTER_LEN) == (ssize_t)POT_FOOTER_LEN &&
            memcmp(tail, POT_FOOTER, POT_FOOTER_LEN) == 0) {
            printf("Footer already present in %s\n", pot_path);
            close(fd);
            return 0;
        }
    }

    if (lseek(fd, 0, SEEK_END) < 0 ||
        write(fd, POT_FOOTER, POT_FOOTER_LEN) != (ssize_t)POT_FOOTER_LEN ||
        fsync(fd) < 0) {
        perror("write POT footer");
        close(fd);
        return -1;
    }

    close(fd);
    printf("Appended footer to %s\n", pot_path);
    return 0;
}

static int potctl_info(const char *pot_path) {
    int fd = open(pot_path, O_RDONLY);
    if (fd < 0) {
        perror("open pot file");
        return -1;
    }
    if (validate_pot_header(fd) != 0) {
        close(fd);
        return -1;
    }

    struct blkbox_hdr hdr;
    struct blkbox_state st;
    if (read(fd, &hdr, sizeof(hdr)) != (ssize_t)sizeof(hdr) ||
        read(fd, &st, sizeof(st)) != (ssize_t)sizeof(st)) {
        perror("read POT payload");
        close(fd);
        return -1;
    }
	 
    printf("NTP Server : %s\n", hdr.ntp_server);
	if (hdr.init_time <= 0 ) 
		printf("Init Time  : %llu\n", (unsigned long long)hdr.init_time);
	else {
		time_t t = (time_t)hdr.init_time;
		struct tm tm;
		if (localtime_r(&t, &tm) == NULL) {
			printf("init time(error): %llu\n",  (unsigned long long)hdr.init_time);
		}
		char inittime_str [128] = {0};
		snprintf(inittime_str, sizeof(inittime_str), "%04d-%02d-%02d %02d:%02d:%02d",
               tm.tm_year + 1900,
               tm.tm_mon + 1,
               tm.tm_mday,
               tm.tm_hour,
               tm.tm_min,
               tm.tm_sec);
		printf("Init Time  : %s (%llu)\n",inittime_str , (unsigned long long)hdr.init_time);
	}
	printf("Time Zone  : UTC %d (%s)\n", hdr.timezone, toRegion( hdr.timezone));
    printf("Interface  : %s\n", hdr.ethif);
    printf("MAC        : %02x:%02x:%02x:%02x:%02x:%02x\n",
           hdr.mac[0], hdr.mac[1], hdr.mac[2], hdr.mac[3], hdr.mac[4], hdr.mac[5]);
    printf("Run Minute : %u\n", st.run_minute);
    printf("Reboot Cnt : %u\n", st.reboot_cnt);

    for (uint32_t i = 0; i < st.reboot_cnt; i++) {
        uint64_t ts = 0;
        if (read(fd, &ts, sizeof(ts)) != (ssize_t)sizeof(ts)) {
            perror("read start_time");
            close(fd);
            return -1;
        }
        time_t t = (time_t)ts;
        struct tm tm;
        if (localtime_r(&t, &tm) == NULL) {
            printf("start[%u]: %llu\n", i, (unsigned long long)ts);
            continue;
        }
        printf("start[%u]: %04d-%02d-%02d %02d:%02d:%02d\n",
               i,
               tm.tm_year + 1900,
               tm.tm_mon + 1,
               tm.tm_mday,
               tm.tm_hour,
               tm.tm_min,
               tm.tm_sec);
    }

    close(fd);
    return 0;
}

static int potctl_erase(const char *pot_path) {
    if (unlink(pot_path) < 0) {
        if (errno == ENOENT) {
            fprintf(stderr, "POT profile not found: %s\n", pot_path);
        } else {
            perror("unlink pot file");
        }
        return -1;
    }
    printf("Erased POT profile: %s\n", pot_path);
    return 0;
}

static void print_usage(const char *prog) {
    fprintf(stderr,
        "Usage:\n"
        "  %s start [path]                      Initialize POT header and state\n"
        "  %s stop  [path]                      Append footer (%s)\n"
        "  %s info  [path]                      Display POT header and runtime counters\n"
        "  %s erase [path]                      Remove POT profile\n"
        "  potval   [path]                      Print current run_minute\n"
        "  potd     [path]                      Run background POT daemon\n"
        "  setmac   <path> <eth_if> <mac>       Set ethernet interface and MAC\n"
        "  setNtpSrv <path> <ntp_server> <Timezone>        Set NTP server\n",
        prog, prog, POT_FOOTER, prog, prog);
}

static int potctl_func(int argc, char *argv[]) {
    if (argc < 1) {
        print_usage("potctl");
        return -1;
    }

    const char *subcmd = argv[0];
    const char *path = (argc >= 2) ? argv[1] : DEFAULT_POTFILE_PATH;

    if (strcmp(subcmd, "start") == 0) {
        return potctl_start(path);
    } else if (strcmp(subcmd, "stop") == 0) {
        return potctl_stop(path);
    } else if (strcmp(subcmd, "info") == 0) {
        return potctl_info(path);
    } else if (strcmp(subcmd, "erase") == 0) {
        return potctl_erase(path);
    } else {
        print_usage("potctl");
        return -1;
    }
}

static int potval_func(const char *mtdpath) {
    const char *path = mtdpath ? mtdpath : DEFAULT_POTFILE_PATH;
    if (access(path, F_OK) != 0) {
        perror(path);
        return -1;
    }

    int fd = open(path, O_RDONLY);
    if (fd < 0 || validate_pot_header(fd) != 0) {
        if (fd >= 0) close(fd);
        return -1;
    }

    off_t run_min_offset = (off_t)(POT_HEADER_LEN + sizeof(struct blkbox_hdr));
    if (lseek(fd, run_min_offset, SEEK_SET) < 0) {
        perror("lseek");
        close(fd);
        return -1;
    }

    uint32_t run_minute = 0;
    if (read(fd, &run_minute, sizeof(run_minute)) != (ssize_t)sizeof(run_minute)) {
        perror("read run_minute");
        close(fd);
        return -1;
    }
    close(fd);

    printf("%u\n", run_minute);
    return 0;
}

static int pot_func(const char *pot_mtd, int initialize_hdr) {
    const char *path = pot_mtd ? pot_mtd : DEFAULT_POTFILE_PATH;

    if (daemon(1, 1) < 0) {
        perror("daemon");
        return -1;
    }
	if (check_single_instance(LOCK_FILE) != 0) {
        return -1;
    }
    atexit(cleanup_lock);
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    
	printf ("potd Version: %s\n",POTD_VERSION);
    if (!initialize_hdr) {
        time_t now = time(NULL);
        if (now == (time_t)-1) {
            perror("time");
            return -1;
        }
        if (record_start_time(path, (uint64_t)now, NULL) != 0) {
            return -1;
        }
    } else {
			printf("pot initialize launch\n");
	}

    int fd = open(path, O_RDONLY);
    if (fd < 0 || validate_pot_header(fd) != 0) {
        if (fd >= 0) close(fd);
        return -1;
    }

    off_t run_min_offset = (off_t)(POT_HEADER_LEN + sizeof(struct blkbox_hdr));
    if (lseek(fd, run_min_offset, SEEK_SET) < 0) {
        perror("lseek");
        close(fd);
        return -1;
    }

    uint32_t run_minute = 0;
    if (read(fd, &run_minute, sizeof(run_minute)) != (ssize_t)sizeof(run_minute)) {
        perror("read initial run_minute");
        close(fd);
        return -1;
    }
    close(fd);

    while (keep_running) {
        struct timeval timo = { .tv_sec = POT_RESOLUTION_MIN * 60, .tv_usec = 0 };
        int rc = select(0, NULL, NULL, NULL, &timo);
        if (!keep_running) break;
        if (rc < 0 && errno != EINTR) {
            perror("select");
            return -1;
        }
        if (rc == 0) {
            run_minute++;
			#if POT_MAX_MINUTES > 0
            if (POT_MAX_MINUTES > 0 && run_minute >= POT_MAX_MINUTES) {
                break;
            }
			#endif
            if (writeu32_at_offset(path, run_min_offset, run_minute) != 0) {
                return -1;
            }
        }
    }

    return 0;
}

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

static int is_valid_hostname(const char *host) {
    if (!host || host[0] == '\0' || strlen(host) > 253) {
        return 0;
    }
    size_t label_len = 0;
    for (const char *p = host; *p != '\0'; p++) {
        if (*p == '.') {
            if (label_len == 0 || label_len > 63 || *(p - 1) == '-') return 0;
            label_len = 0;
        } else if (isalnum((unsigned char)*p)) {
            label_len++;
        } else if (*p == '-') {
            if (label_len == 0) return 0;
            label_len++;
        } else {
            return 0;
        }
        if (label_len > 63) return 0;
    }
    return (label_len > 0 && host[strlen(host) - 1] != '-') ? 1 : 0;
}

static int is_valid_ip_or_url(const char *input) {
    if (!input || input[0] == '\0') return 0;
    for (const char *c = input; *c != '\0'; c++) {
        if (isspace((unsigned char)*c)) return 0;
    }
    struct in_addr v4;
    struct in6_addr v6;
    if (inet_pton(AF_INET, input, &v4) == 1 || inet_pton(AF_INET6, input, &v6) == 1) {
        return 1;
    }
    char buf[256];
    if (strlen(input) >= sizeof(buf)) return 0;
    strcpy(buf, input);
    char *host = buf;
    char *scheme = strstr(host, "://");
    if (scheme) {
        *scheme = '\0';
        if (strcmp(host, "ntp") != 0 && strcmp(host, "http") != 0 && strcmp(host, "https") != 0) {
            return 0;
        }
        host = scheme + 3;
        if (*host == '\0') return 0;
    }
    char *sep = strpbrk(host, "/?#");
    if (sep) *sep = '\0';
    char *colon = strchr(host, ':');
    if (colon) *colon = '\0';
    return (inet_pton(AF_INET, host, &v4) == 1) || is_valid_hostname(host);
}

int setntpSrv_func(int argc, char *argv[]) {
    if (argc != 3 || !argv || !argv[0] || !argv[1] || !argv[2]) {
        fprintf(stderr, "Error: expected 3 arguments: <pot_path> <ntp_server> <Timezone>\n");
        return -1;
    }

    const char *pot_path = argv[0];
    const char *ntpsrv = argv[1];
	const int timezone = atoi(argv[2]);
    int ret = 0;
    int fd = -1;
	if ( timezone > 12 || timezone < -12)
	{
		fprintf (stderr, "TZ %d not in the range!\n", timezone);
		return -1;
	}
	
    if (!is_valid_ip_or_url(ntpsrv)) {
        fprintf(stderr, "Error: '%s' is not a valid IP address or URL/hostname\n", ntpsrv);
        return -1;
    }

    struct blkbox_hdr hdr;
    if (strlen(ntpsrv) >= sizeof(hdr.ntp_server)) {
        fprintf(stderr, "Error: NTP server length exceeds %zu bytes\n",
                sizeof(hdr.ntp_server) - 1);
        return -1;
    }

    fd = open(pot_path, O_RDWR);
    if (fd < 0) {
        perror("open pot file");
        return -1;
    }

    char magic[POT_HEADER_LEN];
    if (read(fd, magic, POT_HEADER_LEN) != (ssize_t)POT_HEADER_LEN ||
        memcmp(magic, POT_HEADER, POT_HEADER_LEN) != 0 ||
        read(fd, &hdr, sizeof(hdr)) != (ssize_t)sizeof(hdr)) {
        fprintf(stderr, "Error: failed reading POT header from %s\n", pot_path);
        goto f_close;
    }

    memset(hdr.ntp_server, 0, sizeof(hdr.ntp_server));
    snprintf(hdr.ntp_server, sizeof(hdr.ntp_server), "%s", ntpsrv);
	hdr.timezone = timezone;
	hdr.init_time = get_time(hdr.ntp_server);
   // if (hdr.init_time > 0) {
	hdr.init_time  += (hdr.timezone * 3600 );
	set_time(hdr.init_time );
	sync_to_rtc(hdr.init_time);
    //} else {
		// ret = -1;
		// printf ("Potd should not be launch\n");
	// }
    if (lseek(fd, (off_t)POT_HEADER_LEN, SEEK_SET) < 0 ||
        write(fd, &hdr, sizeof(hdr)) != (ssize_t)sizeof(hdr) ||
        fsync(fd) < 0) {
        perror("write blkbox_hdr");
        goto f_close;
    }

   
    printf("Updated NTP server to '%s' in %s\n", ntpsrv, pot_path);

f_close:
    if (fd >= 0) close(fd);
	// if (ret < 0 )
		return ret;
	// else {
		
		// return pot_func(pot_path,1);
	// }
}

static int is_exist_interface(const char *eth_if) {
    if (!eth_if || eth_if[0] == '\0') return 0;
    return (if_nametoindex(eth_if) != 0) ? 1 : 0;
}

static int is_valid_mac(const char *mac) {
    if (!mac || strlen(mac) != 17) return 0;
    for (int i = 0; i < 17; i++) {
        if (i % 3 == 2) {
            if (mac[i] != ':') return 0;
        } else if (!isxdigit((unsigned char)mac[i])) {
            return 0;
        }
    }
    return 1;
}

static int convert_mac2byte(const char *mac, uint8_t mac_byte[6]) {
    if (!is_valid_mac(mac) || !mac_byte) return -1;
    for (int i = 0; i < 6; i++) {
        char hex[3] = { mac[i * 3], mac[i * 3 + 1], '\0' };
        mac_byte[i] = (uint8_t)strtoul(hex, NULL, 16);
    }
    return 0;
}

int setmac_func(int argc, char *argv[]) {
    if (argc != 3 || !argv || !argv[0] || !argv[1] || !argv[2]) {
        fprintf(stderr, "Error: expected 3 arguments: <pot_path> <eth_if> <mac>\n");
        return -1;
    }

    const char *pot_path = argv[0];
    const char *eth_if = argv[1];
    const char *mac = argv[2];
    uint8_t mac_byte[6] = {0};
    int ret = -1;
    int fd = -1;

    if (!is_exist_interface(eth_if)) {
        fprintf(stderr, "Error: interface '%s' does not exist\n", eth_if);
        return -1;
    }
    if (!is_valid_mac(mac) || convert_mac2byte(mac, mac_byte) != 0) {
        fprintf(stderr, "Error: '%s' is not a valid MAC address\n", mac);
        return -1;
    }

    struct blkbox_hdr hdr;
    if (strlen(eth_if) >= sizeof(hdr.ethif)) {
        fprintf(stderr, "Error: interface name length exceeds %zu bytes\n",
                sizeof(hdr.ethif) - 1);
        return -1;
    }

    fd = open(pot_path, O_RDWR);
    if (fd < 0) {
        perror("open pot file");
        return -1;
    }

    char magic[POT_HEADER_LEN];
    if (read(fd, magic, POT_HEADER_LEN) != (ssize_t)POT_HEADER_LEN ||
        memcmp(magic, POT_HEADER, POT_HEADER_LEN) != 0 ||
        read(fd, &hdr, sizeof(hdr)) != (ssize_t)sizeof(hdr)) {
        fprintf(stderr, "Error: failed reading POT header from %s\n", pot_path);
        goto f_close;
    }

    memset(hdr.ethif, 0, sizeof(hdr.ethif));
    snprintf(hdr.ethif, sizeof(hdr.ethif), "%s", eth_if);
    memcpy(hdr.mac, mac_byte, sizeof(hdr.mac));

    if (lseek(fd, (off_t)POT_HEADER_LEN, SEEK_SET) < 0 ||
        write(fd, &hdr, sizeof(hdr)) != (ssize_t)sizeof(hdr) ||
        fsync(fd) < 0) {
        perror("write blkbox_hdr");
        goto f_close;
    }

    ret = 0;
    printf("Updated interface '%s' and MAC '%s' in %s\n", eth_if, mac, pot_path);

f_close:
    if (fd >= 0) close(fd);
    return ret;
}

int main(int argc, char *argv[]) {
    if (argc < 1 || !argv[0]) {
        return -1;
    }

    const char *prog = base_name(argv[0]);
    const char *arg1 = (argc >= 2) ? argv[1] : NULL;

    if (strcmp(prog, "potctl") == 0) {
        return potctl_func(argc - 1, argv + 1);
    } else if (strcmp(prog, "potval") == 0) {
        return potval_func(arg1);
    } else if (strcmp(prog, "potd") == 0) {
        return pot_func(arg1, 0);
    } else if (strcmp(prog, "setmac") == 0) {
        return setmac_func(argc - 1, argv + 1);
    } else if (strcmp(prog, "setNtpSrv") == 0) {
        return setntpSrv_func(argc - 1, argv + 1);
    }

    print_usage(prog);
    return 0;
}