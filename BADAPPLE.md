# Bad Apple on UEFI (amethyst)

Plays **Bad Apple!!** full-screen on the **Xiaomi Redmi Note 14 Pro+ 5G (`amethyst`, SM7635)** directly from a UEFI application in RAM — no Android, no operating system, CPU only.

> [!CAUTION]
> **Only for `amethyst`. Use `fastboot boot` ONLY — never flash, erase, or write to any partition.**

## Confirmed Result (Real Phone)

Tested on Redmi Note 14 Pro+ 5G (`amethyst`) via `fastboot boot badapple.img`:
- **Frames**: `6572 / 6572` shown
- **Late**: `0`
- **Average FPS**: `30`
- **Longest frame**: `42.1 ms`
- **How "late" is counted**: Before drawing frame `i`, the player checks whether the ARM generic timer has already passed the *next* frame's deadline (`t_{i+1}`). A frame can take `42.1 ms` (longer than one `33.3 ms` frame slot) without incrementing `late` as long as the following frame catches up before its own next deadline.

## Safety & Storage Audit

- Nothing is written to phone storage.
- Disk, partition, FAT filesystem, SD card (`SdccDxe`), UFS (`UFSDxe`), and USB storage (`UsbMassStorageDxe`, `UsbBusDxe`, `UsbKbDxe`) drivers are removed from `FVMAIN` (`DXE.inc` and `APRIORI.inc`).
- `VariableRuntimeDxe` runs with `PcdEmuVariableNvModeEnable = TRUE` (RAM-only).
- Source code and the compiled `BadApple.efi` were audited with `grep`/`strings` for storage-write, filesystem, block-I/O, NV-variable, and I2C/audio calls (zero matches).
- **No sound from the phone**: No speaker, amplifier, or audio DSP code is included. Play the generated WAV on your PC in sync with the 3-2-1 countdown.

## How It Works

1. **1-bit lossless stream (`BAP1`)**: `convert.py` converts the video to `480x360` 1-bit black/white frames, encodes keyframes every 150 frames plus XOR-deltas with PackBits RLE, and adds header + per-frame CRC32 checksums.
2. **Embedded payload**: `badapple.bin` (`~21.27 MiB`, 512-byte aligned) is placed immediately after the 3 MiB `UEFI_FD` by `BootShim` inside the reserved `Kernel` memory region (`0xA8000000–0xB8000000`), and `Sec` publishes its base and size via a HOB.
3. **Player (`BadApple.efi`)**: Disables the UEFI watchdog, reads GOP resolution/stride/pixel format at runtime, shows `BAD APPLE` + `3-2-1`, draws rotated 90° into a RAM backbuffer, copies only changed rows to the framebuffer, and paces frames with the ARM generic timer (`CNTVCT_EL0` / `CNTFRQ_EL0`).

## Error Codes

| Code | Meaning |
|---|---|
| `BA-01` | No GOP display protocol / framebuffer |
| `BA-02` | Missing, damaged, or checksum-mismatched payload |
| `BA-03` | Out of memory |
| `BA-04` | Unsupported GOP pixel format |
| `BA-05` | Frame decode error |

## Controls & Restart

- Press **Power** or **Volume Up/Down** during playback to stop and restart immediately.
- At the end screen, the phone restarts automatically after 20 seconds or on any button press.
- If it ever gets stuck, hold **Power** for ~30 seconds to force-restart.

## Building with Your Own Video

No video or audio files are included in this repository.

**Tools needed (Linux / WSL Ubuntu)**: `git`, `python3`, `python3-venv`, `ffmpeg`, `ffprobe`, `clang`, `lld`, `llvm-objcopy`, `gcc`, `make`, `nasm`, `mono-devel`, `uuid-dev`, `gcc-aarch64-linux-gnu`.

1. Convert your video and verify the C decoder:
   ```bash
   python3 Platforms/Xiaomi/amethystPkg/Applications/BadApple/tools/convert.py -i path/to/video.webm -o build_data
   gcc -fsanitize=address,undefined -O2 Platforms/Xiaomi/amethystPkg/Applications/BadApple/tools/test_codec.c Platforms/Xiaomi/amethystPkg/Applications/BadApple/badapple_codec.c -o test_codec
   ./test_codec build_data/badapple.bin build_data/raw_frames.bin
   ```
2. Build the boot image:
   ```bash
   python3 -m venv .venv && source .venv/bin/activate
   pip install -r pip-requirements.txt
   export CLANGPDB_AARCH64_PREFIX=aarch64-linux-gnu-
   export BADAPPLE_PAYLOAD_PATH="$(pwd)/build_data/badapple.bin"
   export BADAPPLE_PAYLOAD_SIZE=$(stat -c%s "$BADAPPLE_PAYLOAD_PATH")
   python3 build_uefi.py -d amethyst
   ```
3. Boot from RAM on `amethyst`:
   ```bash
   fastboot boot Mu-amethyst-0.img
   ```

## Test Scope

- **Tested on real phone**: Full playback (`6572/6572` frames, `0` late, `30` fps avg, `42.1 ms` max), display rotation, and `fastboot boot` RAM-only boot.
- **Tested on PC / QEMU**: Bit-exact C decoder + ASan/UBSan (`6572` frames + `58` corruption tests), `BA-02` error screen in QEMU (`ramfb`), full playback timing in QEMU (`219.040 s` vs `219.067 s`), and `boot.img` header diff vs baseline.

## Credits

- [uefi-amethyst](https://github.com/TheTechGuy69/uefi-amethyst) / [Project Silicium (Mu-Silicium)](https://github.com/Project-Silicium/Mu-Silicium)
- Bad Apple!! video and music belong to their respective owners.
