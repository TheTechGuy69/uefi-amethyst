#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
import argparse
import json
import math
import struct
import subprocess
import wave
import zlib
from pathlib import Path

KEYFRAME_INTERVAL = 150


def probe_video(path: Path) -> dict:
    cmd = [
        "ffprobe", "-v", "error",
        "-select_streams", "v:0",
        "-show_entries", "stream=width,height,r_frame_rate,avg_frame_rate",
        "-show_entries", "format=duration",
        "-of", "json",
        str(path),
    ]
    res = subprocess.run(cmd, check=True, capture_output=True, text=True)
    info = json.loads(res.stdout)
    stream = info["streams"][0]
    num, den = map(int, stream["r_frame_rate"].split("/"))
    dur = float(info["format"]["duration"])
    return {
        "width": int(stream["width"]),
        "height": int(stream["height"]),
        "fps_num": num,
        "fps_den": den,
        "duration": dur,
    }


def packbits_encode(data: bytes) -> bytes:
    out = bytearray()
    n = len(data)
    i = 0
    while i < n:
        b0 = data[i]
        run_len = 1
        while i + run_len < n and run_len < 128 and data[i + run_len] == b0:
            run_len += 1
        if run_len >= 3:
            out.append(run_len - 1)
            out.append(b0)
            i += run_len
        else:
            lit_start = i
            lit_len = 0
            while i < n and lit_len < 128:
                if i + 2 < n and data[i] == data[i + 1] == data[i + 2]:
                    break
                i += 1
                lit_len += 1
            out.append(0x80 | (lit_len - 1))
            out.extend(data[lit_start:lit_start + lit_len])
    return bytes(out)


def generate_audio_with_countdown(video_path: Path, raw_wav: Path, pc_wav: Path):
    subprocess.run([
        "ffmpeg", "-y", "-v", "error",
        "-i", str(video_path),
        "-vn", "-acodec", "pcm_s16le", "-ar", "48000", "-ac", "2",
        str(raw_wav)
    ], check=True)

    with wave.open(str(raw_wav), "rb") as w:
        params = w.getparams()
        audio_frames = w.readframes(w.getnframes())

    sr = params.framerate
    nch = params.nchannels
    assert params.sampwidth == 2 and nch == 2

    pre = bytearray(sr * 3 * nch * 2)

    def add_beep(buf: bytearray, start_sample: int, freq: float, dur_s: float, amp: float = 0.25):
        count = int(sr * dur_s)
        fade = int(sr * 0.01)
        for s in range(count):
            pos = start_sample + s
            if pos * 4 + 4 > len(buf):
                break
            env = 1.0
            if s < fade:
                env = s / fade
            elif s > count - fade:
                env = (count - s) / fade
            val = int(32767 * amp * env * math.sin(2.0 * math.pi * freq * s / sr))
            idx = pos * 4
            l, r = struct.unpack_from("<hh", buf, idx)
            l = max(-32768, min(32767, l + val))
            r = max(-32768, min(32767, r + val))
            struct.pack_into("<hh", buf, idx, l, r)

    add_beep(pre, 0 * sr, 880.0, 0.15)
    add_beep(pre, 1 * sr, 880.0, 0.15)
    add_beep(pre, 2 * sr, 880.0, 0.15)

    audio_mut = bytearray(audio_frames)
    add_beep(audio_mut, 0, 1760.0, 0.15, amp=0.20)

    with wave.open(str(pc_wav), "wb") as w:
        w.setparams(params)
        w.writeframes(bytes(pre) + bytes(audio_mut))


def main():
    ap = argparse.ArgumentParser(description="Convert video to 1-bit BAP1 payload and countdown WAV.")
    ap.add_argument("-i", "--input", required=True, type=Path, help="Input video file")
    ap.add_argument("-o", "--outdir", default=Path("build_data"), type=Path, help="Output directory")
    args = ap.parse_args()

    args.outdir.mkdir(parents=True, exist_ok=True)
    info = probe_video(args.input)
    fps_num, fps_den = info["fps_num"], info["fps_den"]
    target_w, target_h = 480, 360
    frame_1bit_size = (target_w // 8) * target_h

    raw_frames_path = args.outdir / "raw_frames.bin"
    out_bin_path = args.outdir / "badapple.bin"

    proc = subprocess.Popen([
        "ffmpeg", "-v", "error",
        "-i", str(args.input),
        "-vf", f"scale={target_w}:{target_h}:force_original_aspect_ratio=decrease,pad={target_w}:{target_h}:(ow-iw)/2:(oh-ih)/2",
        "-sws_dither", "none",
        "-f", "rawvideo", "-pix_fmt", "monob",
        "-"
    ], stdout=subprocess.PIPE)

    prev_int = 0
    records = bytearray()
    frame_count = 0
    keyframes = 0

    with open(raw_frames_path, "wb") as raw_f:
        while True:
            cur_1bit = proc.stdout.read(frame_1bit_size)
            if not cur_1bit:
                break
            if len(cur_1bit) != frame_1bit_size:
                raise RuntimeError(f"Short frame read: {len(cur_1bit)} bytes")

            raw_f.write(cur_1bit)
            frame_crc = zlib.crc32(cur_1bit) & 0xFFFFFFFF
            cur_int = int.from_bytes(cur_1bit, "little")

            if frame_count % KEYFRAME_INTERVAL == 0:
                ftype = 0
                payload = packbits_encode(cur_1bit)
                keyframes += 1
            else:
                ftype = 1
                xored = (cur_int ^ prev_int).to_bytes(frame_1bit_size, "little")
                payload = packbits_encode(xored)
                if len(payload) > frame_1bit_size:
                    ftype = 0
                    payload = packbits_encode(cur_1bit)
                    keyframes += 1

            records.extend(struct.pack("<BBHI", ftype, 0, len(payload), frame_crc))
            records.extend(payload)
            prev_int = cur_int
            frame_count += 1

    rc = proc.wait()
    if rc != 0:
        raise RuntimeError(f"ffmpeg failed with code {rc}")

    # Pad records so total file size is a 512-byte multiple (required by SEC embedded payload check)
    rem = (32 + len(records)) % 512
    if rem != 0:
        records.extend(b"\x00" * (512 - rem))

    data_crc = zlib.crc32(records) & 0xFFFFFFFF
    header_wo_crc = struct.pack(
        "<IHHIIIII",
        0x31504142, target_w, target_h, fps_num, fps_den, frame_count, 0, data_crc,
    )
    header_crc = zlib.crc32(header_wo_crc) & 0xFFFFFFFF
    header = header_wo_crc + struct.pack("<I", header_crc)
    out_bin_path.write_bytes(header + records)

    raw_wav = args.outdir / "badapple_audio.wav"
    pc_wav = args.outdir / "badapple_pc.wav"
    generate_audio_with_countdown(args.input, raw_wav, pc_wav)

    comp_size = out_bin_path.stat().st_size
    print(f"Frames: {frame_count} (keyframes: {keyframes}), length: {frame_count * fps_den / fps_num:.3f}s")
    print(f"Compressed size (badapple.bin): {comp_size:,} bytes ({comp_size / (1024*1024):.2f} MiB)")


if __name__ == "__main__":
    main()
