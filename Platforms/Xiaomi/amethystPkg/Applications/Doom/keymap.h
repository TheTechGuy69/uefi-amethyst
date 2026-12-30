/* SPDX-License-Identifier: GPL-2.0-or-later
   Three phone buttons -> DOOM keys. Pure logic, no hardware, so it can be tested on a PC.
   Phone sideways, buttons on top: VOL+ is left, VOL- is right, POWER is outside right. */
#ifndef KEYMAP_H
#define KEYMAP_H
#include <stdint.h>
#include "doomkeys.h"
enum { B_POWER = 1, B_DOWN = 2, B_UP = 4, B_ALL = 7 };
enum { CTX_MENU, CTX_QUESTION, CTX_PLAY, CTX_DEAD, CTX_TITLE, CTX_BETWEEN };
#define MENU_HOLD_MS 4000u
#define USE_EVERY_MS 500u
#define USE_LEN_MS 90u
struct keymap { uint8_t last; uint8_t block; uint8_t armed; uint32_t all_since; uint32_t walk_since; uint8_t down[256]; uint8_t q[128][2]; unsigned h, t; };
static void km_put(struct keymap *k, uint8_t key, int press) { if (((k->t + 1) & 127) == (k->h & 127)) return; k->q[k->t][0] = key; k->q[k->t][1] = (uint8_t)press; k->t = (k->t + 1) & 127; }
static int km_get(struct keymap *k, int *press, unsigned char *key) { if (k->h == k->t) return 0; *key = k->q[k->h][0]; *press = k->q[k->h][1]; k->h = (k->h + 1) & 127; return 1; }
static void km_hold(struct keymap *k, uint8_t key, int want) { if (k->down[key] != want) { k->down[key] = (uint8_t)want; km_put(k, key, want); } }
static void km_tap(struct keymap *k, uint8_t key) { km_put(k, key, 1); km_put(k, key, 0); }
static void km_drop(struct keymap *k) { static const uint8_t all[] = { KEY_LEFTARROW, KEY_RIGHTARROW, KEY_UPARROW, KEY_FIRE, KEY_USE, KEY_RSHIFT }; for (unsigned i = 0; i < sizeof all; i++) km_hold(k, all[i], 0); }
static void km_step(struct keymap *k, uint8_t bits, int ctx, uint32_t now) {
  uint8_t fresh = bits & (uint8_t)~k->last, both = (bits & (B_UP | B_DOWN)) == (B_UP | B_DOWN);
  k->last = bits;
  if (!bits) k->block = 0;                         /* after opening the menu every button must be let go first */
  if (ctx == CTX_PLAY || ctx == CTX_DEAD) {
    if (k->block) { km_drop(k); return; }
    if ((bits & B_ALL) == B_ALL) { if (!k->armed) { k->armed = 1; k->all_since = now; } else if (now - k->all_since >= MENU_HOLD_MS) { k->armed = 0; k->block = 1; km_drop(k); km_tap(k, KEY_ESCAPE); return; } } else k->armed = 0;
    if (both && !k->down[KEY_UPARROW]) k->walk_since = now;
    km_hold(k, KEY_LEFTARROW, (bits & B_UP) && !both);
    km_hold(k, KEY_RIGHTARROW, (bits & B_DOWN) && !both);
    km_hold(k, KEY_UPARROW, both);
    km_hold(k, KEY_RSHIFT, both);                  /* always run */
    km_hold(k, KEY_FIRE, ctx == CTX_PLAY && (bits & B_POWER));
    km_hold(k, KEY_USE, (both && (now - k->walk_since) % USE_EVERY_MS < USE_LEN_MS) || (ctx == CTX_DEAD && (bits & B_POWER)));
    return;                                        /* doors open by walking against them */
  }
  k->armed = 0; km_drop(k);
  if (k->block) return;
  if (ctx == CTX_BETWEEN) { km_hold(k, KEY_FIRE, bits != 0); return; }
  if (ctx == CTX_TITLE) { if (fresh) { km_tap(k, KEY_ESCAPE); k->block = 1; } return; }
  if (both && fresh) { km_tap(k, KEY_ESCAPE); k->block = 1; return; }
  if (fresh & B_POWER) { km_tap(k, ctx == CTX_QUESTION ? 'y' : KEY_ENTER); k->block = 1; return; }
  if (fresh & B_UP) km_tap(k, KEY_UPARROW);
  if (fresh & B_DOWN) km_tap(k, KEY_DOWNARROW);
}
#endif
