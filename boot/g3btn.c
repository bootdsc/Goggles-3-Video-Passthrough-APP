// g3btn — button daemon for the Goggles 3 (BACK = the button next to the joystick).
//   double-tap BACK (2nd press released < 2 s)  -> pass-through on/off  (writes /data/local/tmp/vst/ctl,
//                                                  vst_ui.so in the UI applies it)
// (tap + hold for Wi-Fi was removed 2026-12-10: a kernel panic followed ~8 s after it turned
//  Wi-Fi on. Wi-Fi now comes on from boot.d/30-wifi.sh.)
// The 2nd press must start within GAP_MS of the 1st release. Started from the boot service
// (/data/local/tmp/g3/boot.d). Log: /data/local/tmp/g3/g3btn.log (small, capped).
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define G3   "/data/local/tmp/g3"
#define LOG  G3 "/g3btn.log"
#define VCTL "/data/local/tmp/vst/ctl"
#define WIFI_ON  "sh /data/local/tmp/g3/wifi.sh on"
#define WIFI_OFF "sh /data/local/tmp/g3/wifi.sh off"
#define GAP_MS  450
#define HOLD_MS 2000

static void logf_(const char *fmt, ...) {
    struct stat st;
    FILE *f = fopen(LOG, (stat(LOG, &st) == 0 && st.st_size > 64 * 1024) ? "w" : "a");
    if (!f) return;
    time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm);
    fprintf(f, "%02d:%02d:%02d ", tm.tm_hour, tm.tm_min, tm.tm_sec);
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}

static long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }

static int read_flag(const char *p) { FILE *f = fopen(p, "r"); if (!f) return -1; int c = fgetc(f); fclose(f); return c == '1'; }
static void write_flag(const char *p, int v) { FILE *f = fopen(p, "w"); if (!f) return; fprintf(f, "%d\n", v ? 1 : 0); fclose(f); }

static int open_gpio_keys(void) {
    char path[64], name[64];
    for (int i = 0; i < 16; i++) {
        snprintf(path, sizeof path, "/sys/class/input/event%d/device/name", i);
        FILE *f = fopen(path, "r"); if (!f) continue;
        name[0] = 0; if (fgets(name, sizeof name, f)) name[strcspn(name, "\n")] = 0; fclose(f);
        if (!strcmp(name, "gpio_keys")) { snprintf(path, sizeof path, "/dev/input/event%d", i); return open(path, O_RDONLY); }
    }
    return -1;
}

static void toggle_passthrough(void) {
    int on = read_flag(VCTL) == 1;
    write_flag(VCTL, !on);
    logf_("double-tap: pass-through %s", on ? "OFF" : "ON");
}

static void toggle_wifi(void) {
    int on = read_flag(G3 "/wifi_on") == 1;
    logf_("tap+hold: Wi-Fi control %s", on ? "OFF" : "ON");
    if (fork() == 0) { setsid(); execl("/system/bin/sh", "sh", "-c", on ? WIFI_OFF : WIFI_ON, (char *)NULL); _exit(127); }
}

int main(void) {
    int fd = -1;
    for (int i = 0; i < 60 && (fd = open_gpio_keys()) < 0; i++) sleep(1);
    if (fd < 0) { logf_("gpio_keys not found, exiting"); return 1; }
    logf_("start pid %d", getpid());
    long last_up = 0;      // time of the previous release (first tap), 0 = none pending
    long down_at = 0;      // time of the current press, 0 = not pressed
    int second = 0;        // current press is the 2nd of a pair
    int fired = 0;         // hold already fired for this press
    for (;;) {
        struct pollfd pf = { .fd = fd, .events = POLLIN };
        poll(&pf, 1, 50);
        if (pf.revents & POLLIN) {
            struct input_event ev;
            if (read(fd, &ev, sizeof ev) == (ssize_t)sizeof ev && ev.type == EV_KEY && ev.code == KEY_BACK) {
                long t = now_ms();
                if (ev.value == 1) {                       // press
                    second = last_up && (t - last_up) <= GAP_MS;
                    down_at = t; fired = 0;
                } else if (ev.value == 0) {                // release
                    if (second && !fired && t - down_at < HOLD_MS) { toggle_passthrough(); last_up = 0; }
                    else if (!second) last_up = t;         // first tap of a possible pair
                    else last_up = 0;
                    down_at = 0; second = 0;
                }
            }
        }
        (void)toggle_wifi; (void)fired;
        if (last_up && !down_at && now_ms() - last_up > GAP_MS) last_up = 0;   // single tap: stock UI handles it
    }
}
