/*
 * beepd - i.MX6ULL GPIO 无源蜂鸣器方波驱动
 *
 * 板载 beep 是 gpio-leds 设备（/sys/class/leds/beep/brightness），
 * 无源蜂鸣器需要方波才能发声，恒定高电平只会“咔”一声。
 *
 * 用法：
 *   beepd 2700 200     2.7kHz 响 200ms
 *   beepd 2700 0       持续鸣响，直到收到 SIGTERM
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>

static volatile sig_atomic_t g_stop = 0;

static void on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

int main(int argc, char **argv)
{
    int freq = (argc > 1) ? atoi(argv[1]) : 2700;
    int ms   = (argc > 2) ? atoi(argv[2]) : 0;

    if (freq < 100)
        freq = 100;
    if (freq > 8000)
        freq = 8000;

    int fd = open("/sys/class/leds/beep/brightness", O_WRONLY);
    if (fd < 0) {
        perror("open beep");
        return 1;
    }

    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);

    long half_ns = 500000000L / freq;
    struct timespec half;
    half.tv_sec = 0;
    half.tv_nsec = half_ns;

    struct timespec start, now;
    clock_gettime(CLOCK_MONOTONIC, &start);

    int state = 0;
    while (!g_stop) {
        state = !state;
        if (write(fd, state ? "1" : "0", 1) != 1)
            break;
        nanosleep(&half, NULL);

        if (ms > 0) {
            clock_gettime(CLOCK_MONOTONIC, &now);
            long elapsed = (now.tv_sec - start.tv_sec) * 1000L
                         + (now.tv_nsec - start.tv_nsec) / 1000000L;
            if (elapsed >= ms)
                break;
        }
    }

    write(fd, "0", 1);
    close(fd);
    return 0;
}
