/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Tiny driver for the Thermalright 3-digit cooler display (USB 0416:8001, model byte 3).
 * Usage: cooler-display [-c RRGGBB] [-b brightness%] [-t seconds per number] [-s cCgG] [-n]
 *   -s which numbers: c = CPU temp, C = CPU use, g = GPU temp, G = GPU use   -n = print only, no device
 * No network, writes no files, only opens the display and read-only system counters.
 * Wire format learned from github.com/Lexonight1/thermalright-trcc-linux (GPL-3.0). */
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define LEDS 30
static volatile sig_atomic_t stop;
static void on_sig(int s) { (void)s; stop = 1; }

static long read_num(const char *p) {
    char b[32]; int fd = open(p, O_RDONLY | O_CLOEXEC); if (fd < 0) return -1;
    ssize_t n = read(fd, b, sizeof b - 1); close(fd);
    if (n <= 0) return -1;
    b[n] = 0; return atol(b);
}

/* ---- CPU ---- */
static char cpu_path[96];
static void find_cpu(void) {
    for (int i = 0; i < 32; i++) {
        char p[96], b[32] = ""; snprintf(p, sizeof p, "/sys/class/hwmon/hwmon%d/name", i);
        FILE *f = fopen(p, "re"); if (!f) continue;
        if (fgets(b, sizeof b, f) && !strncmp(b, "k10temp", 7))
            snprintf(cpu_path, sizeof cpu_path, "/sys/class/hwmon/hwmon%d/temp1_input", i);
        fclose(f);
    }
}
static int cpu_temp(void) { long v = cpu_path[0] ? read_num(cpu_path) : -1; return v < 0 ? -1 : (int)(v / 1000); }
static int cpu_use(void) {
    static unsigned long long lt, li; unsigned long long v[8] = {0}, t = 0, idle, dt, di;
    FILE *f = fopen("/proc/stat", "re"); if (!f) return -1;
    int n = fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu", v, v+1, v+2, v+3, v+4, v+5, v+6, v+7);
    fclose(f); if (n != 8) return -1;
    for (int i = 0; i < 8; i++) t += v[i];
    idle = v[3] + v[4]; dt = t - lt; di = idle - li; lt = t; li = idle;
    return dt && di <= dt ? (int)(100 * (dt - di) / dt) : 0;
}

/* ---- GPU, through the NVIDIA driver's own library ---- */
static void *gpu;
static int (*g_temp)(void *, int, unsigned *), (*g_util)(void *, unsigned *);
static void find_gpu(void) {
    void *l = dlopen("libnvidia-ml.so.1", RTLD_LAZY); if (!l) return;
    int (*init)(void) = (int (*)(void))dlsym(l, "nvmlInit_v2");
    int (*get)(unsigned, void **) = (int (*)(unsigned, void **))dlsym(l, "nvmlDeviceGetHandleByIndex_v2");
    g_temp = (int (*)(void *, int, unsigned *))dlsym(l, "nvmlDeviceGetTemperature");
    g_util = (int (*)(void *, unsigned *))dlsym(l, "nvmlDeviceGetUtilizationRates");
    if (!init || !get || !g_temp || !g_util || init() || get(0, &gpu)) gpu = NULL;
}
static int gpu_temp(void) { unsigned v; return gpu && !g_temp(gpu, 0, &v) ? (int)v : -1; }
static int gpu_use(void) { unsigned v[2]; return gpu && !g_util(gpu, v) ? (int)v[0] : -1; }

/* ---- display ---- */
static int open_display(void) {
    DIR *d = opendir("/sys/class/hidraw"); struct dirent *e; int fd = -1; if (!d) return -1;
    while (fd < 0 && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[320], b[512]; snprintf(p, sizeof p, "/sys/class/hidraw/%s/device/uevent", e->d_name);
        int u = open(p, O_RDONLY | O_CLOEXEC); if (u < 0) continue;
        ssize_t n = read(u, b, sizeof b - 1); close(u); if (n <= 0) continue;
        b[n] = 0; if (!strstr(b, ":00000416:00008001")) continue;
        snprintf(p, sizeof p, "/dev/%s", e->d_name); fd = open(p, O_WRONLY | O_CLOEXEC);
    }
    closedir(d); return fd;
}
/* segments a..g as bits 0..6 */
static const unsigned char SEG[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
static void frame(char what, int v, unsigned char on[LEDS]) {
    memset(on, 0, LEDS); on[0] = on[1] = 1;
    int is_gpu = what == 'g' || what == 'G', is_temp = what == 'c' || what == 'g';
    on[is_gpu ? 4 : 2] = on[is_gpu ? 5 : 3] = 1;      /* CPU / GPU label */
    on[is_temp ? 6 : 8] = 1;                          /* degrees C / percent */
    if (v < 0) { on[15] = on[22] = on[29] = 1; return; }  /* no reading: --- */
    if (v > 999) v = 999;
    int d[3] = {v / 100, v / 10 % 10, v % 10};
    for (int i = 0; i < 3; i++) {
        if ((i == 0 && v < 100) || (i == 1 && v < 10)) continue;
        for (int s = 0; s < 7; s++) if (SEG[d[i]] >> s & 1) on[9 + i * 7 + s] = 1;
    }
}
static int send_frame(int fd, const unsigned char on[LEDS], const unsigned char rgb[3]) {
    unsigned char p[128] = {0xDA, 0xDB, 0xDC, 0xDD}, r[65];
    p[12] = 2; p[16] = LEDS * 3;
    for (int i = 0; i < LEDS; i++) if (on[i]) memcpy(p + 20 + i * 3, rgb, 3);
    for (int o = 0; o < 128; o += 64) {
        r[0] = 0; memcpy(r + 1, p + o, 64);
        if (write(fd, r, 65) != 65) return -1;
    }
    return 0;
}
static void show(char what, int v, const unsigned char *o) {
    printf("%c=%d\n", what, v);
    for (int row = 0; row < 3; row++) { for (int i = 0; i < 3; i++) { const unsigned char *s = o + 9 + i * 7;
        if (row == 0) printf(" %c  ", s[0] ? '_' : ' ');
        else if (row == 1) printf("%c%c%c ", s[5] ? '|' : ' ', s[6] ? '_' : ' ', s[1] ? '|' : ' ');
        else printf("%c%c%c ", s[4] ? '|' : ' ', s[3] ? '_' : ' ', s[2] ? '|' : ' '); } puts(""); }
}
static int value(char w) { return w == 'c' ? cpu_temp() : w == 'C' ? cpu_use() : w == 'g' ? gpu_temp() : gpu_use(); }

int main(int argc, char **argv) {
    unsigned col = 0xFFFFFF; int bright = 60, secs = 4, dry = 0, c, fd = -1; const char *seq = "cCgG";
    while ((c = getopt(argc, argv, "c:b:t:s:n")) != -1) switch (c) {
        case 'c': col = (unsigned)strtoul(optarg, NULL, 16); break;
        case 'b': bright = atoi(optarg); break;
        case 't': secs = atoi(optarg); break;
        case 's': seq = optarg; break;
        case 'n': dry = 1; break;
        default: return 2;
    }
    if (bright < 0) bright = 0;
    if (bright > 100) bright = 100;
    if (secs < 2) secs = 2;
    if (!*seq || strspn(seq, "cCgG") != strlen(seq)) { fputs("-s takes only c C g G\n", stderr); return 2; }
    unsigned char rgb[3], on[LEDS];                   /* 0.4 = the maker's own power limit */
    for (int i = 0; i < 3; i++) rgb[i] = (unsigned char)((col >> (16 - 8 * i) & 255) * 0.4 * bright / 100);
    find_cpu(); if (strpbrk(seq, "gG")) find_gpu();
    if (dry) { cpu_use(); sleep(1);
        for (const char *s = seq; *s; s++) { int v = value(*s); frame(*s, v, on); show(*s, v, on); }
        for (int v = 0; v < 1000; v += 123) { frame('c', v, on); show('c', v, on); }
        return 0; }
    struct sigaction sa = {.sa_handler = on_sig}; sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
    cpu_use();
    for (unsigned tick = 0; !stop; tick += 2) {       /* one update every 2 seconds */
        if (fd < 0) fd = open_display();
        if (fd >= 0) {
            char w = seq[tick / (unsigned)secs % strlen(seq)];
            frame(w, value(w), on);
            if (send_frame(fd, on, rgb)) { close(fd); fd = -1; }  /* unplugged or asleep: retry */
        }
        struct timespec ts = {2, 0}; nanosleep(&ts, NULL);
    }
    if (fd >= 0) { memset(on, 0, sizeof on); send_frame(fd, on, rgb); }  /* turn off when stopped */
    return 0;
}
