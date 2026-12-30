// SPDX-License-Identifier: GPL-2.0-or-later
// The first and only program of lin1: a status screen for mainline Linux on amethyst. Reads, never writes to hardware except the
// button read command that the boot firmware uses too.
#define _GNU_SOURCE
#include <fcntl.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/klog.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "ShengSpmiKeys.h"
#define C(n) "\033[" #n "m"
static int cols = 76, rows = 80, phone; static struct sk_arbiter arb; static struct sk_keys keys; static int have_keys;
static char *slurp(const char *p, char *b, int n) { int f = open(p, O_RDONLY), r = f < 0 ? 0 : read(f, b, n - 1); if (f >= 0) close(f); b[r > 0 ? r : 0] = 0; return b; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static int buttons(void) { uint8_t v = 0; return have_keys && !sk_sample(&arb, &keys, &v) ? v : 0; }
static void open_keys(void) {
  if (!phone) return; int f = open("/dev/mem", O_RDWR | O_SYNC); if (f < 0) return;
  arb.core = mmap(0, 0x4000, PROT_READ, MAP_SHARED, f, 0x0C400000); arb.obs = mmap(0, 0x8000, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0x0C440000);
  have_keys = arb.core != MAP_FAILED && arb.obs != MAP_FAILED && !sk_open(&arb, &keys);
}
static void bar(double v, double max, int w) { int n = max > 0 ? (int)(v / max * w + .5) : 0; for (int i = 0; i < w; i++) fputs(i < n ? "#" : C(90) "." C(0), stdout); }
static const char *tux[] = { "        .--.       ", "       |o_o |      ", "       |:_/ |      ", "      //   \\ \\     ", "     (|     | )    ", "    /'\\_   _/`\\    ", "    \\___)=(___/    " };
static void head(const char *t) { printf("\033[H" C(1;33) " LINUX ON AMETHYST" C(0) C(90) "   no Android, no storage driver, RAM only" C(0) "\033[K\n" C(1;36) " %s" C(0) "\033[K\n\033[K\n", t); }
static void foot(void) { printf("\033[J\033[%d;1H" C(90) " %s" C(0) "\033[K", rows - 1, have_keys ? "VOL +/-: page    POWER: run the race again    POWER 3 s: restart" : "no buttons found: pages change by themselves"); fflush(stdout); }
static void line(const char *k, const char *v) { printf("  " C(1;32) "%-10s" C(0) "%s\033[K\n", k, v); }
static void status(void) {
  struct utsname u; uname(&u); struct sysinfo s; sysinfo(&s); char b[8192], l[256], m[128]; head("STATUS");
  for (int i = 0; i < 7; i++) printf(C(1;37) "%s" C(0) "\033[K\n", tux[i]); printf("\033[K\n");
  slurp("/proc/device-tree/model", m, sizeof m); line("Phone", m); snprintf(l, sizeof l, "%s %s", u.sysname, u.release); line("Kernel", l); line("Built", u.version); line("Machine", u.machine);
  int a = 0, big = 0; slurp("/proc/cpuinfo", b, sizeof b); for (char *p = b; (p = strstr(p, "CPU part")); p++) { a++; if (strstr(p, "0xd81") && strstr(p, "0xd81") < p + 20) big++; }
  if (big) snprintf(l, sizeof l, "%d online: %dx Cortex-A720, %dx Cortex-A520", a, big, a - big); else snprintf(l, sizeof l, "%d online", a); line("CPU", l);
  double t = (double)s.totalram * s.mem_unit / 1048576, f = (double)s.freeram * s.mem_unit / 1048576; snprintf(l, sizeof l, "%.0f MiB used of %.0f MiB", t - f, t); line("Memory", l);
  int fb = 0; slurp("/sys/class/graphics/fb0/virtual_size", m, sizeof m); (void)fb; for (char *p = m; *p; p++) if (*p == ',') *p = 'x'; else if (*p == '\n') *p = 0; line("Screen", m[0] ? m : "?");
  snprintf(l, sizeof l, "%ld min %02ld s", s.uptime / 60, s.uptime % 60); line("Uptime", l); snprintf(l, sizeof l, "1, you are looking at it (plus %d kernel threads)", s.procs - 1); line("Programs", l);
  printf("\033[K\n  " C(37) "Interrupts per CPU (proof that it is alive):" C(0) "\033[K\n"); slurp("/proc/interrupts", b, sizeof b); char *p = strstr(b, "arch_timer"); if (p) { while (p > b && p[-1] != '\n') p--; char *q = strchr(p, ':'); for (int i = 0; q && i < a && i < 8; i++) { unsigned long v = strtoul(q + 1, &q, 10); q--; printf("  CPU%d %10lu\033[K\n", i, v); } }
  foot();
}
static void klog_page(void) {
  static char b[1 << 18]; int n = klogctl(3, b, sizeof b - 1); if (n < 0) n = 0; b[n] = 0; head("KERNEL LOG (newest at the bottom)"); int room = rows - 6; char *l[200]; int c = 0; char *p = b + n; if (p > b && p[-1] == '\n') *--p = 0;
  while (p > b && c < room && c < 200) { char *q = p; while (q > b && q[-1] != '\n') q--; l[c++] = q; if (q > b) q[-1] = 0; p = q > b ? q - 1 : b; }
  while (c--) { char *s = l[c]; if (*s == '<') { s = strchr(s, '>'); s = s ? s + 1 : l[c]; } printf(" %.*s\033[K\n", cols - 2, s); } foot();
}
static double speed[8]; static int cpus, raced;
static void race(void) {
  cpus = sysconf(_SC_NPROCESSORS_ONLN); if (cpus > 8) cpus = 8; double *r = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); head("CPU RACE: every core counts for one second..."); foot();
  for (int i = 0; i < cpus; i++) if (!fork()) { cpu_set_t s; CPU_ZERO(&s); CPU_SET(i, &s); sched_setaffinity(0, sizeof s, &s); double t = now(), e = t + 1; unsigned long n = 0, x = 88172645463325252ul; do { for (int k = 0; k < 100000; k++) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; } n += 100000; __asm__ volatile("" : : "r"(x)); } while (now() < e); r[i] = n / (now() - t) / 1e6; _exit(0); }
  while (wait(0) > 0) {} for (int i = 0; i < cpus; i++) speed[i] = r[i]; munmap(r, 4096); raced = 1;
}
static void race_page(void) { if (!raced) race(); head("CPU RACE"); double m = 0, s = 0; for (int i = 0; i < cpus; i++) { if (speed[i] > m) m = speed[i]; s += speed[i]; } for (int i = 0; i < cpus; i++) { printf("  CPU%d ", i); bar(speed[i], m, 44); printf(" %7.0f M/s\033[K\n\033[K\n", speed[i]); } printf("  All together: " C(1;37) "%.0f" C(0) " million rounds per second\033[K\n\033[K\n  The clock is whatever the boot firmware left: there is no\033[K\n  frequency driver in here yet.\033[K\n", s); foot(); }
int main(void) {
  mount("proc", "/proc", "proc", 0, 0); mount("sysfs", "/sys", "sysfs", 0, 0); mount("dev", "/dev", "devtmpfs", 0, 0);
  int t = open("/dev/tty1", O_RDWR); if (t < 0) t = open("/dev/console", O_RDWR); if (t >= 0) { dup2(t, 0); dup2(t, 1); dup2(t, 2); }
  struct winsize w; if (!ioctl(1, TIOCGWINSZ, &w) && w.ws_col > 20) { cols = w.ws_col; rows = w.ws_row; }
  char m[128]; phone = !!strstr(slurp("/proc/device-tree/model", m, sizeof m), "amethyst"); static char big[1 << 14]; setvbuf(stdout, big, _IOFBF, sizeof big);
  int k = open("/dev/kmsg", O_WRONLY); if (k >= 0) dprintf(k, "lin1: init is running, screen %dx%d characters\n", cols, rows);
  sleep(4); klogctl(8, 0, 1); open_keys(); if (k >= 0) dprintf(k, "lin1: buttons %s\n", have_keys ? "found" : "not available"); printf("\033[?25l\033[2J");
  int page = 0, last = -1, prev = 0; double drawn = 0, power = 0, flip = now();
  for (;;) {
    int b = buttons(), fresh = b & ~prev; prev = b; if (fresh & SK_KEY_VOLUP) page = (page + 2) % 3; if (fresh & SK_KEY_VOLDOWN) page = (page + 1) % 3; if (fresh & SK_KEY_POWER) { power = now(); if (page == 2) raced = 0; }
    if (!have_keys && now() - flip > 8) { flip = now(); page = (page + 1) % 3; }
    if ((b & SK_KEY_POWER) && now() - power > 3) { printf("\033[2J\033[H\n  Restarting..."); fflush(stdout); sleep(1); reboot(RB_AUTOBOOT); }
    if (page != last) { printf("\033[2J"); last = page; drawn = 0; }
    if (now() - drawn > 1 || (page == 2 && !raced)) { drawn = now(); page == 0 ? status() : page == 1 ? klog_page() : race_page(); }
    usleep(30000);
  }
}
