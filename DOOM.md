# DOOM without an operating system (amethyst)

DOOM as a UEFI program for the Redmi Note 14 Pro+ 5G (`amethyst`, SM7635). It runs from RAM. **Only `fastboot boot`, never flash.**

> If it has a piece, it can run DOOM.

**Works on the real phone** (30 December 2026, first boot). Frame times on the phone are not recorded yet.
Tested in QEMU (AArch64 UEFI, screen size of the phone, memory above 4 GB): title, menu, new game, walking, shooting, dying, quitting
and damaged game data.

| Button (phone sideways, buttons on top) | In the game | In the menu |
|---|---|---|
| Volume up | turn left | up |
| Volume down | turn right | down |
| both | run forward, opens doors by itself | back |
| Power | fire | OK / yes |
| all three for 4 s | menu | |

Codes: DM-01 no screen, DM-02 game data missing or damaged, DM-03 out of memory, DM-05 DOOM stopped with its own error text.
No sound, no touch. Saved games live in RAM and are gone after a restart.

Do not hold Power for more than about 7 seconds, the phone may force a restart.

## Build
```bash
cd Platforms/Xiaomi/amethystPkg/Applications/Doom
./get-sources.sh && ./test.sh && ./build.sh Doom.efi -DAMETHYST
```
This branch already starts `Doom.inf` instead of Bad Apple. Pad `freedoom1.wad` (0.13.0) with zeros to a multiple of 512 bytes, then:
```bash
export CLANGPDB_AARCH64_PREFIX=aarch64-linux-gnu-
export BADAPPLE_PAYLOAD_PATH=/path/to/padded.wad
export BADAPPLE_PAYLOAD_SIZE=$(stat -c%s "$BADAPPLE_PAYLOAD_PATH")
python3 build_uefi.py -d amethyst
fastboot boot Mu-amethyst-0.img
```
No game data and no boot image are included here.

## Licenses
DOOM engine: GPL-2.0-or-later (id Software, Chocolate Doom, doomgeneric by ozkl, commit e257a09). This port: GPL-2.0-or-later.
Game data: Freedoom, BSD-3-Clause (FREEDOOM-COPYRIGHT.txt). Button code: UniXNU/uefi-sheng, BSD-2-Clause-Patent.
