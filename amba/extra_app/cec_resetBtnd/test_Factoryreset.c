#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/input.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

#define KEY_FACTORYRESET 28        /* Reset button evdev code */
#define MAX_WAIT_TIME 30           /* Seconds */
#define TRIGGER_WAIT_TIME 3        /* Minimum hold duration in seconds */
#define TARGET_PATH "/root/btntest"

enum reset_btn_result {
    RESULT_UNKNOWN = -2,
    RESULT_FAILED = -1,
    RESULT_SUCCESS = 0,
    RESULT_TIMEOUT = 1
};

static volatile sig_atomic_t g_stop = 0;

static void handle_signal(int sig) {
    (void)sig;
    g_stop = 1;
}

static long long monotonic_sec(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return -1;
    }
    return (long long)ts.tv_sec;
}

static int parse_event_index(const char *arg, int *out_index) {
    char *end = NULL;
    errno = 0;
    long val = strtol(arg, &end, 10);
    if (errno != 0 || end == arg || *end != '\0' || val < 0 || val > INT_MAX) {
        return -1;
    }
    *out_index = (int)val;
    return 0;
}

static void write_result_file(enum reset_btn_result result) {
    FILE *fptr = fopen(TARGET_PATH, "w");
    if (!fptr) {
        perror("fopen TARGET_PATH");
        return;
    }
    if (fprintf(fptr, "%d\n", (int)result) < 0) {
        perror("fprintf TARGET_PATH");
    }
    if (fclose(fptr) != 0) {
        perror("fclose TARGET_PATH");
    }
}

int main(int argc, char *argv[]) {
    int index = 1;
    if (argc == 2) {
        if (parse_event_index(argv[1], &index) != 0) {
            fprintf(stderr, "Invalid event index: %s\n", argv[1]);
            return EXIT_FAILURE;
        }
    } else if (argc > 2) {
        fprintf(stderr, "Usage: %s [event_index]\n", argv[0]);
        return EXIT_FAILURE;
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    char device[128];
    snprintf(device, sizeof(device), "/dev/input/event%d", index);

    int fd = open(device, O_RDONLY | O_NONBLOCK);
    if (fd < 0) {
        perror("Open input device");
        write_result_file(RESULT_FAILED);
        return EXIT_FAILURE;
    }

    long long start_sec = monotonic_sec();
    if (start_sec < 0) {
        perror("clock_gettime");
        close(fd);
        write_result_file(RESULT_FAILED);
        return EXIT_FAILURE;
    }

    printf("Detect Reset Button start on %s!!\n", device);
    printf("Please press and hold button for %d secs (timeout: %d secs)\n",
           TRIGGER_WAIT_TIME, MAX_WAIT_TIME);

    bool pressed = false;
    long long press_sec = 0;
    enum reset_btn_result result = RESULT_UNKNOWN;

    while (!g_stop) {
        long long now = monotonic_sec();
        if (now < 0) {
            perror("clock_gettime");
            result = RESULT_FAILED;
            break;
        }
        if (now - start_sec >= MAX_WAIT_TIME) {
            result = RESULT_TIMEOUT;
            break;
        }

        long long remaining = MAX_WAIT_TIME - (now - start_sec);
        struct timeval timeout;
        timeout.tv_sec = (remaining > 1) ? 1 : (time_t)remaining;
        timeout.tv_usec = 0;

        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(fd, &fds);

        int ret = select(fd + 1, &fds, NULL, NULL, &timeout);
        if (ret < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("select");
            result = RESULT_FAILED;
            break;
        }
        if (ret == 0 || !FD_ISSET(fd, &fds)) {
            continue;
        }

        while (!g_stop) {
            struct input_event ev;
            ssize_t n = read(fd, &ev, sizeof(ev));
            if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;
                }
                if (errno == EINTR) {
                    continue;
                }
                perror("read");
                result = RESULT_FAILED;
                g_stop = 1;
                break;
            }
            if ((size_t)n < sizeof(ev)) {
                break;
            }

            if (ev.type != EV_KEY || ev.code != KEY_FACTORYRESET) {
                continue;
            }

            if (ev.value == 0) { /* Key pressed */
                if (!pressed) {
                    pressed = true;
                    press_sec = now;
                    printf("Factory Button Pressed...\n");
                }
            } else if (ev.value == 1) { /* Key released */
                if (pressed) {
                    long long held = now - press_sec;
                    pressed = false;
                    printf("Factory Button Released (held %llds)...\n", held);
                    if (held >= TRIGGER_WAIT_TIME) {
                        result = RESULT_SUCCESS;
                        printf("Pressed time >= %d secs; trigger custom event\n",
                               TRIGGER_WAIT_TIME);
                        g_stop = 1;
                        break;
                    }
                    printf("Please press button for %d secs again\n",
                           TRIGGER_WAIT_TIME);
                }
            }
        }
    }

    if (result == RESULT_UNKNOWN) {
        result = RESULT_FAILED;
    }

    switch (result) {
    case RESULT_FAILED:
        printf("Failure\n");
        break;
    case RESULT_SUCCESS:
        printf("Successful\n");
        break;
    case RESULT_TIMEOUT:
        printf("Timeout %d Seconds\n", MAX_WAIT_TIME);
        break;
    default:
        printf("Unknown Result!!\n");
        break;
    }

    write_result_file(result);
    close(fd);
    return (result == RESULT_SUCCESS) ? EXIT_SUCCESS : EXIT_FAILURE;
}