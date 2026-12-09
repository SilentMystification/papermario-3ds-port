#!/usr/bin/env python3
"""LOCAL-ONLY: make the CIA banner tune (banner.wav) from a recording of the chapter song.

    make_jingle.py --raw build3ds/out/jingle_raw.raw --out build3ds/lane-<LANE>/disc_art/banner.wav

The raw file is Azahar's sound output (3ds/run_azahar.sh -A): s16le, stereo, 44100 Hz. The song is
SONG_CHAPTER_START (0x41, the chapter screen map kmr_22). The tune starts at the first block whose
peak passes --threshold, runs for --seconds (bannertool's usage text names no limit; 3 s is the
banner tune length used here), and fades out over the last --fade seconds. Output: 16-bit PCM WAV,
stereo, 44100 Hz. The recording and the output stay in the build folder and are never committed.
Standard library only.
"""
import argparse
import array
import sys
import wave


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--raw", required=True, help="s16le stereo 44100 Hz recording (run_azahar.sh -A)")
    ap.add_argument("--out", required=True, help="banner.wav to write")
    ap.add_argument("--rate", type=int, default=44100)
    ap.add_argument("--seconds", type=float, default=3.0)
    ap.add_argument("--fade", type=float, default=0.5)
    ap.add_argument("--threshold", type=float, default=0.02, help="block peak as a fraction of full scale")
    a = ap.parse_args()

    data = array.array("h")
    with open(a.raw, "rb") as f:
        data.frombytes(f.read())
    if sys.byteorder != "little":
        data.byteswap()
    frames = len(data) // 2
    if frames == 0:
        raise SystemExit(f"make_jingle: {a.raw}: no samples")

    block = max(1, a.rate // 100)  # 10 ms
    limit = a.threshold * 32768
    start = None
    for b in range(0, frames, block):
        seg = data[2 * b: 2 * min(frames, b + block)]
        if max(abs(v) for v in seg) > limit:
            start = b
            break
    if start is None:
        raise SystemExit(f"make_jingle: {a.raw}: no block above {a.threshold} of full scale")

    n = min(int(a.seconds * a.rate), frames - start)
    if n < int(a.seconds * a.rate):
        print(f"make_jingle: warning, only {n / a.rate:.2f} s after the onset", file=sys.stderr)
    fade_n = min(int(a.fade * a.rate), n)
    clip = array.array("h", data[2 * start: 2 * (start + n)])
    for i in range(fade_n):
        g = (fade_n - i) / fade_n  # linear fade over the last fade_n frames
        j = 2 * (n - fade_n + i)
        clip[j] = int(clip[j] * g)
        clip[j + 1] = int(clip[j + 1] * g)

    if sys.byteorder != "little":
        clip.byteswap()
    with wave.open(a.out, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(a.rate)
        w.writeframes(clip.tobytes())
    peak = max(abs(v) for v in clip)
    print(f"make_jingle: onset {start / a.rate:.3f} s in {a.raw}, wrote {n / a.rate:.3f} s "
          f"(fade {fade_n / a.rate:.2f} s, peak {peak / 32768:.3f}) -> {a.out}")


if __name__ == "__main__":
    main()
