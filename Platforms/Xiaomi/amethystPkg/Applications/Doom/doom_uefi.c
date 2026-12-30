/* SPDX-License-Identifier: GPL-2.0-or-later
   DOOM as a UEFI program: screen, clock, buttons, memory and the embedded WAD. Never touches storage. */
#include "mini.h"
#include "doomgeneric.h"
#include "keymap.h"
#include "font5x7.h"
#include "doomstat.h"
#ifdef AMETHYST
#include "ShengSpmiKeys.h"
#endif
typedef struct { uint32_t a; uint16_t b, c; uint8_t d[8]; } GUID;
typedef struct { uint16_t scan, ch; } KEYSTROKE;
typedef struct TEXTIN { uint64_t (*Reset)(struct TEXTIN*, uint8_t); uint64_t (*Read)(struct TEXTIN*, KEYSTROKE*); void *Wait; } TEXTIN;
typedef struct TEXTOUT { void *Reset; uint64_t (*Out)(struct TEXTOUT*, const uint16_t*); } TEXTOUT;
typedef struct { uint64_t hdr[3]; void *fn[44]; } BS;
typedef struct { uint64_t hdr[3]; void *fn[14]; } RT;
typedef struct { GUID g; void *t; } CFG;
typedef struct { uint64_t hdr[3]; void *vendor; uint64_t rev; void *inh; TEXTIN *in; void *outh; TEXTOUT *out; void *errh, *err; RT *rt; BS *bs; uint64_t ncfg; CFG *cfg; } ST;
typedef struct { uint32_t ver, w, h, fmt, mask[4], stride; } MODEINFO;
typedef struct { uint32_t max, mode; MODEINFO *info; uint64_t isz, fb, fbsz; } MODE;
typedef struct { void *q, *s, *b; MODE *mode; } GOP;
enum { RAISE = 0, RESTORE = 1, POOL = 5, FREEPOOL = 6, HANDLEPROTO = 16, WATCHDOG = 29, LOCATE = 37, RESET = 10 };
#define CALL(tab, i, T) ((T)(tab)->fn[i])
static ST *st; static GOP *gop; static uint32_t W, H, S; static volatile uint32_t *fb; static int swap_rb;
const uint8_t *plat_wad; size_t plat_wad_size;
static uint64_t freq, t0; static uint32_t frames, late; static uint64_t t_first, t_last, worst, copy_sum; static int quiet;
static uint64_t ticks(void) { uint64_t v; __asm__ volatile("isb\n mrs %0, cntvct_el0" : "=r"(v)); return v; }
void *plat_alloc(size_t n) { void *p = 0; return CALL(st->bs, POOL, uint64_t(*)(int, uint64_t, void**))(4, n, &p) ? 0 : p; }
void plat_free(void *p) { CALL(st->bs, FREEPOOL, uint64_t(*)(void*))(p); }
void plat_print(const char *s) { if (quiet) return; uint16_t b[130]; int n = 0; for (; *s; s++) { if (*s == '\n') b[n++] = '\r'; b[n++] = (uint8_t)*s; if (n > 125) { b[n] = 0; st->out->Out(st->out, b); n = 0; } } b[n] = 0; if (n) st->out->Out(st->out, b); }
/* landscape pixel (x right, y down) -> the portrait screen, turned like Bad Apple */
static void px(uint32_t x, uint32_t y, uint32_t c) { if (x < H && y < W) fb[(uint64_t)x * S + (W - 1 - y)] = c; }
static void clear(void) { for (uint32_t y = 0; y < H; y++) for (uint32_t x = 0; x < W; x++) fb[(uint64_t)y * S + x] = 0; }
static void text(uint32_t x, uint32_t y, const char *s, uint32_t k, uint32_t c) { for (; *s; s++, x += 6 * k) { const uint8_t *g = font5x7_glyph((char)toupper(*s)); for (uint32_t i = 0; i < 5; i++) for (uint32_t j = 0; j < 7; j++) if (g[i] >> j & 1) for (uint32_t a = 0; a < k * k; a++) px(x + i * k + a % k, y + j * k + a / k, c); } }
static void center(uint32_t y, const char *s, uint32_t k) { uint32_t w = (uint32_t)strlen(s) * 6 * k; text(w < H ? (H - w) / 2 : 0, y, s, k, 0xffffff); }
#ifdef AMETHYST
static struct sk_arbiter arb; static struct sk_keys keys; static int direct;
#endif
/* which buttons are held right now */
static uint8_t buttons(void) {
  static uint32_t until[3]; uint8_t bits = 0; uint32_t now = DG_GetTicksMs();
#ifdef AMETHYST
  if (direct) { static uint8_t prev, stable; uint8_t v = 0; uint64_t t = CALL(st->bs, RAISE, uint64_t(*)(uint64_t))(16); int rc = sk_sample(&arb, &keys, &v); CALL(st->bs, RESTORE, void(*)(uint64_t))(t); KEYSTROKE k; while (st->in && !st->in->Read(st->in, &k)) {} if (rc) return stable; if (v == prev) stable = v; prev = v; return stable; }
#endif
  KEYSTROKE k; while (st->in && !st->in->Read(st->in, &k)) { if (k.scan == 1) until[2] = now + 180; else if (k.scan == 2) until[1] = now + 180; else if (k.ch == 13) until[0] = now + 180; }
  for (int i = 0; i < 3; i++) if (until[i] > now) bits |= (uint8_t)(1 << i);
  return bits;
}
static void wait_key(uint32_t ms) { uint32_t e = DG_GetTicksMs() + ms; while (buttons() && DG_GetTicksMs() < e) DG_SleepMs(20); while (!buttons() && DG_GetTicksMs() < e) DG_SleepMs(20); }
static _Noreturn void reboot(void) { CALL(st->rt, RESET, void(*)(int, uint64_t, uint64_t, void*))(0, 0, 0, 0); for (;;) __asm__ volatile("wfi"); }
_Noreturn void plat_exit(int code, const char *msg) {
  static int again; if (again++) reboot(); char b[128]; quiet = 0;
  uint64_t ms = (t_last - t_first) * 1000 / freq; uint32_t fps = ms ? (uint32_t)((uint64_t)frames * 10000 / ms) : 0;
  printf("DOOM_END code %d frames %u late %u fps %u.%u longest %u ms copy %u us\n%s\n", code, frames, late, fps / 10, fps % 10, (uint32_t)(worst * 1000 / freq), frames ? (uint32_t)(copy_sum * 1000000 / freq / frames) : 0, msg);
  if (fb) { uint32_t k = W >= 1000 ? 6 : 3, y = W / 6; clear();
    if (code) { center(y, "DM-05 DOOM STOPPED", k); char l[45]; uint32_t row = 2; for (const char *s = msg; *s && row < 9; row++) { int n = 0; while (*s && n < 44 && *s != '\n') l[n++] = *s++; if (*s == '\n') s++; l[n] = 0; center(y + row * 10 * k, l, k / 2 + 1); } }
    else { center(y, "BUT IT REFUSED.", k); snprintf(b, sizeof b, "FRAMES: %u  LATE: %u", frames, late); center(y + 14 * k, b, k); snprintf(b, sizeof b, "AVG FPS: %u.%u", fps / 10, fps % 10); center(y + 26 * k, b, k); snprintf(b, sizeof b, "LONGEST FRAME: %u MS", (uint32_t)(worst * 1000 / freq)); center(y + 38 * k, b, k); snprintf(b, sizeof b, "SCREEN COPY: %u US", frames ? (uint32_t)(copy_sum * 1000000 / freq / frames) : 0); center(y + 50 * k, b, k); }
    center(W - 14 * k, "ANY BUTTON RESTARTS", k / 2 + 1); }
  wait_key(code ? 60000 : 30000); reboot();
}
static _Noreturn void fail(const char *code, const char *why) { printf("%s %s\n", code, why); if (fb) { clear(); uint32_t k = W >= 1000 ? 8 : 4; center(W / 3, code, k * 2); center(W / 3 + 24 * k, why, k); } wait_key(20000); reboot(); }
/* ---- what doomgeneric asks for ---- */
uint32_t DG_GetTicksMs(void) { return (uint32_t)((ticks() - t0) * 1000 / freq); }
void DG_SleepMs(uint32_t ms) { uint64_t e = ticks() + ms * freq / 1000; while (ticks() < e) __asm__ volatile("yield"); }
void DG_SetWindowTitle(const char *t) { (void)t; }
extern boolean menuactive; extern int messageToPrint;
static struct keymap km;
static int context(void) { if (messageToPrint) return CTX_QUESTION; if (menuactive) return CTX_MENU; if (demoplayback || gamestate == GS_DEMOSCREEN) return CTX_TITLE; if (gamestate != GS_LEVEL) return CTX_BETWEEN; return players[consoleplayer].playerstate == PST_DEAD ? CTX_DEAD : CTX_PLAY; }
int DG_GetKey(int *pressed, unsigned char *key) { static uint32_t last; uint32_t now = DG_GetTicksMs(); if (now - last >= 8) { last = now; km_step(&km, buttons(), context(), now); } return km_get(&km, pressed, key); }
static uint32_t PW, PH, OX, OY; static uint32_t *line, *prev; static uint16_t *mapy; static int first = 1;
void DG_Init(void) { PW = W; PH = PW * 4 / 3; if (PH > H) { PH = H; PW = PH * 3 / 4; } OX = (W - PW) / 2; OY = (H - PH) / 2; line = malloc(PW * 4); prev = calloc(320 * 200, 4); mapy = malloc(PW * 2); if (!line || !prev || !mapy) fail("DM-03", "OUT OF MEMORY"); for (uint32_t x = 0; x < PW; x++) mapy[x] = (uint16_t)((PW - 1 - x) * 200 / PW); }
void DG_DrawFrame(void) {
  uint64_t a = ticks(); const uint32_t *src = DG_ScreenBuffer; quiet = 1;
  /* one DOOM column is a block of rows on the portrait screen: build it once, copy it only when it changed */
  for (uint32_t x = 0, y = 0; x < 320; x++) { uint32_t end = (x + 1) * PH / 320, diff = (uint32_t)first; for (uint32_t i = 0; i < 200; i++) { uint32_t c = src[i * 320 + x]; diff |= c ^ prev[x * 200 + i]; prev[x * 200 + i] = c; }
    if (!diff) { y = end; continue; }
    for (uint32_t i = 0; i < PW; i++) { uint32_t c = prev[x * 200 + mapy[i]]; line[i] = swap_rb ? (c & 0xff00) | (c >> 16 & 0xff) | (c & 0xff) << 16 : c & 0xffffff; }
    for (; y < end; y++) memcpy((void*)(fb + (uint64_t)(OY + y) * S + OX), line, PW * 4); }
  first = 0; uint64_t b = ticks(); copy_sum += b - a; if (frames) { uint64_t d = b - t_last; if (d > worst) worst = d; if (d > freq / 20) late++; } else { t_first = b; } t_last = b; frames++;
#ifdef TEST_LOG
  if (frames % 175 == 0) { quiet = 0; printf("T frame %u ms %u copy_us %u ctx %d state %d map %d health %d\n", frames, DG_GetTicksMs(), (uint32_t)(copy_sum * 1000000 / freq / frames), context(), gamestate, gamemap, players[0].health); quiet = 1; }
#endif
}
static int same(const GUID *a, const GUID *b) { return !memcmp(a, b, 16); }
static void find_wad(void *image) {
  static const GUID hoblist = { 0x7739f24c, 0x93d7, 0x11d4, { 0x9a, 0x3a, 0, 0x90, 0x27, 0x3f, 0xc1, 0x4d } }, payload = { 0xA8E7F3A4, 0xE28B, 0x4E66, { 0xA4, 0x6E, 0x99, 0x72, 0x78, 0x65, 0x72, 0x31 } };
  for (uint64_t i = 0; i < st->ncfg; i++) if (same(&st->cfg[i].g, &hoblist)) for (const uint8_t *h = st->cfg[i].t;; h += *(const uint16_t*)(h + 2)) { uint16_t type = *(const uint16_t*)h, len = *(const uint16_t*)(h + 2); if (type == 0xffff || len < 8) break; if (type == 4 && len >= 40 && same((const GUID*)(h + 8), &payload)) { plat_wad = (const uint8_t*)*(const uint64_t*)(h + 24); plat_wad_size = *(const uint64_t*)(h + 32); } }
#ifdef TEST_FS
  if (!plat_wad) { typedef struct F { uint64_t rev; uint64_t (*Open)(struct F*, struct F**, const uint16_t*, uint64_t, uint64_t); void *Close, *Del; uint64_t (*Read)(struct F*, uint64_t*, void*); } F; typedef struct V { uint64_t rev; uint64_t (*Vol)(struct V*, F**); } V;
    static const GUID gli = { 0x5B1B31A1, 0x9562, 0x11d2, { 0x8E, 0x3F, 0, 0xA0, 0xC9, 0x69, 0x72, 0x3B } }, gfs = { 0x964e5b22, 0x6459, 0x11d2, { 0x8e, 0x39, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b } }; void *li = 0; V *v = 0; F *r = 0, *f = 0; uint64_t (*hp)(void*, const GUID*, void*) = st->bs->fn[HANDLEPROTO];
    static const uint16_t nm[] = { 'd', 'o', 'o', 'm', '.', 'w', 'a', 'd', 0 }; hp(image, &gli, &li); hp(*(void**)((char*)li + 24), &gfs, &v); v->Vol(v, &r); if (!r->Open(r, &f, nm, 1, 0)) { uint64_t n = 40u << 20; void *p = plat_alloc(n); f->Read(f, &n, p); plat_wad = p; plat_wad_size = n; } }
#endif
#ifdef TEST_HOB   /* emulator: hand the data over the way the phone's firmware does */
  { static uint64_t hob[10]; hob[0] = 1 | 16ull << 16; hob[2] = 4 | 40ull << 16; memcpy(&hob[3], &payload, 16); hob[5] = (uint64_t)plat_wad; hob[6] = plat_wad_size; hob[7] = 0xffff | 8ull << 16; static CFG c[2]; c[1].g = hoblist; c[1].t = hob; CFG *o = st->cfg; uint64_t on = st->ncfg; static int once; if (!once++) { st->cfg = c; st->ncfg = 2; plat_wad = 0; plat_wad_size = 0; find_wad(image); st->cfg = o; st->ncfg = on; printf("TEST_HOB ok %p %u\n", (void*)plat_wad, (unsigned)plat_wad_size); } }
#endif
  (void)image; if (!plat_wad || plat_wad_size < 12) fail("DM-02", "NO GAME DATA");
  uint32_t n, d; memcpy(&n, plat_wad + 4, 4); memcpy(&d, plat_wad + 8, 4); if (memcmp(plat_wad, "IWAD", 4) || !n || n > 65536 || (uint64_t)d + n * 16ull > plat_wad_size) fail("DM-02", "BAD GAME DATA");
  for (uint32_t i = 0; i < n; i++) { uint32_t e[2]; memcpy(e, plat_wad + d + i * 16, 8); if ((uint64_t)e[0] + e[1] > plat_wad_size) fail("DM-02", "GAME DATA CUT OFF"); }
}
uint64_t EfiMain(void *image, ST *table) {
  static const GUID ggop = { 0x9042a9de, 0x23dc, 0x4a38, { 0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a } };
  st = table; __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(freq)); if (!freq) freq = 19200000; t0 = ticks();
  CALL(st->bs, WATCHDOG, uint64_t(*)(uint64_t, uint64_t, uint64_t, void*))(0, 0, 0, 0);
  if (CALL(st->bs, LOCATE, uint64_t(*)(const GUID*, void*, void*))(&ggop, 0, &gop) || !gop->mode->fb || gop->mode->info->fmt > 2) fail("DM-01", "NO SCREEN");
  W = gop->mode->info->w; H = gop->mode->info->h; S = gop->mode->info->stride; swap_rb = gop->mode->info->fmt == 0 || (gop->mode->info->fmt == 2 && gop->mode->info->mask[0] == 0xff); fb = (volatile uint32_t*)gop->mode->fb;
#ifdef TEST_FB   /* emulator: draw to plain memory with the phone's screen size, the test script reads it out */
  W = 1220; H = 2712; S = 1224; swap_rb = 0; fb = plat_alloc((uint64_t)S * H * 4); printf("TEST_FB %p\n", (void*)fb);
#endif
#ifdef AMETHYST
  arb.core = (volatile uint32_t*)0x0C400000ul; arb.obs = (volatile uint32_t*)0x0C440000ul; direct = sk_open(&arb, &keys) == 0;
#endif
  printf("DOOM_START %ux%u stride %u fmt %u\n", W, H, S, gop->mode->info->fmt);
  find_wad(image); clear();
  uint32_t k = W >= 1000 ? 7 : 3; center(W / 8, "DOOM BUT NO OS", k * 2);
  static const char *const help[] = { "VOL UP: TURN LEFT", "VOL DOWN: TURN RIGHT", "BOTH: WALK AND OPEN DOORS", "POWER: FIRE / OK", "ALL 3 FOR 4 S: MENU" };
  for (uint32_t i = 0; i < 5; i++) center(W * 3 / 8 + i * 12 * k, help[i], k);
  { uint32_t e = DG_GetTicksMs() + 6000; while (DG_GetTicksMs() < e && !(DG_GetTicksMs() > 1500 && buttons())) DG_SleepMs(20); } clear();
  static char *argv[] = { "doom", "-iwad", WAD_NAME, "-scaling", "1", 0 }; doomgeneric_Create(5, argv);
  for (;;) doomgeneric_Tick();
}
#if defined(_MSC_VER) || 1
__asm__(".globl __chkstk\n__chkstk:\n ret\n");
int _fltused;
#endif
