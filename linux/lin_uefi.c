/* SPDX-License-Identifier: BSD-2-Clause-Patent
   Starts a Linux kernel (with its EFI stub) from the memory behind the boot image. Reads no storage.
   Payload: "LIN1", version 1, kernel size, device tree size (all u32), 512-byte header, kernel, padding to 4096, device tree. */
#include <stddef.h>
#include <stdint.h>
#include "font5x7.h"
typedef struct { uint32_t a; uint16_t b, c; uint8_t d[8]; } GUID;
typedef struct { uint64_t hdr[3]; void *fn[44]; } BS;
typedef struct { uint64_t hdr[3]; void *fn[14]; } RT;
typedef struct { GUID g; void *t; } CFG;
typedef struct TEXTOUT { void *Reset; uint64_t (*Out)(struct TEXTOUT*, const uint16_t*); } TEXTOUT;
typedef struct { uint64_t hdr[3]; void *vendor; uint64_t rev; void *inh, *in, *outh; TEXTOUT *out; void *errh, *err; RT *rt; BS *bs; uint64_t ncfg; CFG *cfg; } ST;
typedef struct { uint32_t ver, w, h, fmt, mask[4], stride; } MODEINFO;
typedef struct { uint32_t max, mode; MODEINFO *info; uint64_t isz, fb, fbsz; } MODE;
typedef struct { void *q, *s, *b; MODE *mode; } GOP;
#define CALL(tab, i, T) ((T)(tab)->fn[i])
static ST *st; static GOP *gop;
void *memcpy(void *d, const void *s, size_t n) { uint8_t *a = d; const uint8_t *b = s; while (n >= 8) { *(uint64_t*)a = *(const uint64_t*)b; a += 8; b += 8; n -= 8; } while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { uint8_t *a = d; while (n--) *a++ = (uint8_t)c; return d; }
static int same(const GUID *a, const GUID *b) { const uint8_t *x = (const void*)a, *y = (const void*)b; for (int i = 0; i < 16; i++) if (x[i] != y[i]) return 0; return 1; }
static void print(const char *s) { uint16_t b[100]; int n = 0; while (*s && n < 97) { if (*s == '\n') b[n++] = '\r'; b[n++] = (uint8_t)*s++; } b[n] = 0; st->out->Out(st->out, b); }
static void text(uint32_t y, const char *s, uint32_t k) { if (!gop) return; MODEINFO *m = gop->mode->info; volatile uint32_t *fb = (volatile uint32_t*)gop->mode->fb; uint32_t n = 0; while (s[n]) n++; uint32_t x = n * 6 * k < m->w ? (m->w - n * 6 * k) / 2 : 0;
  for (; *s; s++, x += 6 * k) { char c = *s >= 'a' && *s <= 'z' ? *s - 32 : *s; const uint8_t *g = font5x7_glyph(c); for (uint32_t i = 0; i < 5; i++) for (uint32_t j = 0; j < 7; j++) if (g[i] >> j & 1) for (uint32_t a = 0; a < k * k; a++) { uint32_t px = x + i * k + a % k, py = y + j * k + a / k; if (px < m->w && py < m->h) fb[(uint64_t)py * m->stride + px] = 0xffffff; } } }
static void hex(char *o, uint64_t v) { for (int i = 0; i < 16; i++) { int d = v >> (60 - 4 * i) & 15; o[i] = d < 10 ? '0' + d : 'A' + d - 10; } o[16] = 0; }
static uint64_t fail(const char *code, const char *why, uint64_t status) { char h[17]; hex(h, status); print(code); print(" "); print(why); print(" "); print(h); print("\n"); if (gop) { MODEINFO *m = gop->mode->info; for (uint64_t i = 0; i < (uint64_t)m->stride * m->h; i++) ((volatile uint32_t*)gop->mode->fb)[i] = 0; uint32_t k = m->w >= 1000 ? 8 : 4; text(m->h / 3, code, 2 * k); text(m->h / 3 + 24 * k, why, k * 3 / 4); text(m->h / 3 + 40 * k, h, k * 3 / 4); text(m->h / 3 + 60 * k, "RESTART IN 30 S", k * 3 / 4); }
  CALL(st->bs, 28, uint64_t(*)(uint64_t))(30000000); CALL(st->rt, 10, void(*)(int, uint64_t, uint64_t, void*))(0, 0, 0, 0); for (;;) {} }
uint64_t EfiMain(void *image, ST *table) {
  static const GUID ggop = { 0x9042a9de, 0x23dc, 0x4a38, { 0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a } }, hoblist = { 0x7739f24c, 0x93d7, 0x11d4, { 0x9a, 0x3a, 0, 0x90, 0x27, 0x3f, 0xc1, 0x4d } }, payload = { 0xA8E7F3A4, 0xE28B, 0x4E66, { 0xA4, 0x6E, 0x99, 0x72, 0x78, 0x65, 0x72, 0x31 } };
  static GUID gfdt = { 0xb1b621d5, 0xf19c, 0x41a5, { 0x83, 0x0b, 0xd9, 0x15, 0x2c, 0x69, 0xaa, 0xe0 } };
  st = table; const uint8_t *p = 0; uint64_t n = 0;
  CALL(st->bs, 29, uint64_t(*)(uint64_t, uint64_t, uint64_t, void*))(0, 0, 0, 0);
  if (CALL(st->bs, 37, uint64_t(*)(const GUID*, void*, void*))(&ggop, 0, &gop) || !gop->mode->fb) gop = 0;
#ifdef TEST_FB   /* emulator: pretend to have the phone's screen */
  { uint64_t a = ~0ull; CALL(st->bs, 2, uint64_t(*)(int, int, uint64_t, uint64_t*))(0, 0, 1220 * 2712 / 1024 + 1, &a); gop->mode->fb = a; gop->mode->fbsz = 1220 * 2712 * 4; gop->mode->info->w = gop->mode->info->stride = 1220; gop->mode->info->h = 2712; gop->mode->info->fmt = 1; }
#endif
  for (uint64_t i = 0; i < st->ncfg; i++) if (same(&st->cfg[i].g, &hoblist)) for (const uint8_t *h = st->cfg[i].t;; h += *(const uint16_t*)(h + 2)) { uint16_t type = *(const uint16_t*)h, len = *(const uint16_t*)(h + 2); if (type == 0xffff || len < 8) break; if (type == 4 && len >= 40 && same((const GUID*)(h + 8), &payload)) { p = (const uint8_t*)*(const uint64_t*)(h + 24); n = *(const uint64_t*)(h + 32); } }
#ifdef TEST_FS
  if (!p) { typedef struct F { uint64_t rev; uint64_t (*Open)(struct F*, struct F**, const uint16_t*, uint64_t, uint64_t); void *Close, *Del; uint64_t (*Read)(struct F*, uint64_t*, void*); } F; typedef struct V { uint64_t rev; uint64_t (*Vol)(struct V*, F**); } V;
    static const GUID gli = { 0x5B1B31A1, 0x9562, 0x11d2, { 0x8E, 0x3F, 0, 0xA0, 0xC9, 0x69, 0x72, 0x3B } }, gfs = { 0x964e5b22, 0x6459, 0x11d2, { 0x8e, 0x39, 0, 0xa0, 0xc9, 0x69, 0x72, 0x3b } }; void *li = 0; V *v = 0; F *r = 0, *f = 0; uint64_t (*hp)(void*, const GUID*, void*) = st->bs->fn[16];
    static const uint16_t nm[] = { 'l', 'i', 'n', '.', 'b', 'i', 'n', 0 }; hp(image, &gli, &li); hp(*(void**)((char*)li + 24), &gfs, &v); v->Vol(v, &r); if (!r->Open(r, &f, nm, 1, 0)) { n = 40u << 20; void *q = 0; CALL(st->bs, 5, uint64_t(*)(int, uint64_t, void**))(4, n, &q); f->Read(f, &n, q); p = q; } }
#endif
  const uint32_t *h = (const uint32_t*)p; if (!p || n < 1024 || h[0] != 0x314e494c || h[1] != 1) return fail("LX-02", "NO LINUX IN THE IMAGE", n);
  uint64_t ks = h[2], ds = h[3], doff = (512 + ks + 4095) & ~4095ull; if (!ks || !ds || doff + ds > n) return fail("LX-02", "LINUX IS CUT OFF", n);
  /* the loader wants an aligned copy, and both must live outside the boot image */
  uint64_t kp = ~0ull, dp = ~0ull; uint64_t (*pages)(int, int, uint64_t, uint64_t*) = st->bs->fn[2]; uint64_t rc = pages(0, 2, (ks + 4095) >> 12, &kp); if (!rc) rc = pages(0, 9, (ds + 4095) >> 12, &dp); if (rc) return fail("LX-03", "OUT OF MEMORY", rc);
  memcpy((void*)kp, p + 512, ks); memcpy((void*)dp, p + doff, ds);
#ifndef NO_DTB
  rc = CALL(st->bs, 21, uint64_t(*)(GUID*, void*))(&gfdt, (void*)dp); if (rc) return fail("LX-04", "DEVICE TREE REFUSED", rc);
#else
  (void)gfdt;
#endif
  void *linux = 0; rc = CALL(st->bs, 22, uint64_t(*)(int, void*, void*, void*, uint64_t, void**))(0, image, 0, (void*)kp, ks, &linux); if (rc) return fail("LX-05", "FIRMWARE REFUSES LINUX", rc);
  if (gop) { MODEINFO *m = gop->mode->info; text(m->h / 2, "STARTING LINUX", m->w >= 1000 ? 8 : 4); } print("LINUX_START\n");
  rc = CALL(st->bs, 23, uint64_t(*)(void*, void*, void*))(linux, 0, 0); return fail("LX-06", "LINUX CAME BACK", rc);
}
