#!/usr/bin/env python3
"""LOCAL-ONLY: make the CIA banner tune (banner.wav) from a recording of the chapter song.

    make_jingle.py --raw build3ds/out/jingle_raw.raw --out build3ds/lane-<LANE>/disc_art/banner.wav
    make_jingle.py --wav build3ds/out/song.wav --out build3ds/lane-<LANE>/disc_art/banner.wav

--wav: the tune is the 16-bit PCM wav as given (any rate and channel count, converted to stereo 44100 Hz). No onset search and
no cut: the whole file is the tune. The last --fade seconds are faded out. bannertool's usage text and its binary name no
audio length limit (FACT, bannertool v1.2.0 in pm3ds-build:1); the 3DS banner length limit is OPEN (no source in the repo),
so the full length is kept.

The raw file is Azahar's sound output (3ds/run_azahar.sh -A): s16le, stereo, 44100 Hz. The song is
SONG_CHAPTER_START (0x41, the chapter screen map kmr_22). The tune starts at the first 10 ms block whose
peak passes --threshold. The first phrase ends at the first silence (block RMS under --threshold) that
lasts at least --gap seconds after the onset. The tune is cut there, or at --limit seconds when the
phrase is longer (bannertool's usage text names no limit; 3 s is the value used here). --factor
resamples the recording in time before the search: out = in * factor frames (linear). The last --fade
seconds of the tune are faded out. Output: 16-bit PCM WAV, stereo, 44100 Hz. The recording and the
output stay in the build folder and are never committed. Standard library only.
"""
import argparse
import array
import math
import sys
import wave


def resample(data, frames, factor):
    """Linear time resample of interleaved stereo s16 data by factor (out frames = round(frames * factor))."""
    if factor == 1.0:
        return data, frames
    out_frames = max(1, round(frames * factor))
    out = array.array("h", bytes(4 * out_frames))
    for i in range(out_frames):
        p = min(i / factor, frames - 1)  # output frame i holds input time i / factor, so out time = in time * factor
        k = int(p)
        t = p - k
        k1 = min(k + 1, frames - 1)
        for c in (0, 1):
            a0 = data[2 * k + c]
            a1 = data[2 * k1 + c]
            out[2 * i + c] = int(round(a0 + (a1 - a0) * t))
    return out, out_frames


def load_wav(path, rate):
    """A 16-bit PCM wav as interleaved stereo s16 at rate Hz. Mono is copied to both channels; more than two channels keep the first two."""
    with wave.open(path, "rb") as w:
        if w.getsampwidth() != 2:
            raise SystemExit(f"make_jingle: {path}: 16-bit PCM needed, got {8 * w.getsampwidth()} bit")
        ch = w.getnchannels()
        src_rate = w.getframerate()
        raw = w.readframes(w.getnframes())
    data = array.array("h")
    data.frombytes(raw)
    if sys.byteorder != "little":
        data.byteswap()
    frames = len(data) // ch
    if ch == 1:
        st = array.array("h", bytes(4 * frames))
        st[0::2] = data
        st[1::2] = data
    else:
        st = array.array("h", bytes(4 * frames))
        st[0::2] = data[0::ch]
        st[1::2] = data[1::ch]
    if rate < src_rate:  # lower rate: average each output frame's input span (box low-pass), so high tones do not alias
        f = rate / src_rate
        out_frames = max(1, round(frames * f))
        out = array.array("h", bytes(4 * out_frames))
        for i in range(out_frames):
            a = int(i / f)
            b = max(a + 1, min(int((i + 1) / f), frames))
            n = b - a
            for c in (0, 1):
                out[2 * i + c] = sum(st[2 * a + c:2 * b:2]) // n
        st, frames = out, out_frames
    elif src_rate != rate:
        st, frames = resample(st, frames, rate / src_rate)
    return st, frames


def write_wav(path, clip, rate):
    if sys.byteorder != "little":
        clip.byteswap()
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(clip.tobytes())


def main_wav(a):
    clip, n = load_wav(a.wav, a.rate)
    if n <= 0:
        raise SystemExit(f"make_jingle: {a.wav}: no samples")
    if n > int(a.limit * a.rate):  # the banner audio stays at the size HOME accepted (3 s); a longer file removed the banner
        n = int(a.limit * a.rate)
        del clip[2 * n:]
    fade_n = min(int(a.fade * a.rate), n)
    for i in range(fade_n):
        g = (fade_n - i) / fade_n
        j = 2 * (n - fade_n + i)
        clip[j] = int(clip[j] * g)
        clip[j + 1] = int(clip[j + 1] * g)
    write_wav(a.out, clip, a.rate)
    peak = max(abs(v) for v in clip)
    print(f"make_jingle: wrote {n / a.rate:.3f} s from {a.wav} (fade {fade_n / a.rate:.2f} s, peak {peak / 32768:.3f}) -> {a.out}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--raw", help="s16le stereo 44100 Hz recording (run_azahar.sh -A)")
    ap.add_argument("--wav", help="16-bit PCM wav used as the tune as given (no onset search, no cut)")
    ap.add_argument("--out", required=True, help="banner.wav to write")
    ap.add_argument("--rate", type=int, default=44100)
    ap.add_argument("--factor", type=float, default=6.263 / 6.26,
                    help="time factor applied to the recording (out = in * factor); default T / captured phrase, "
                         "T = 6.263 s from bgm_len.py on 76_310.bgm, captured phrase 6.26 s (7.960 to 14.220 s)")
    ap.add_argument("--limit", type=float, default=3.0, help="longest tune in seconds (bannertool limit, see the docstring)")
    ap.add_argument("--gap", type=float, default=0.3, help="silence in seconds that ends the first phrase")
    ap.add_argument("--fade", type=float, default=0.3)
    ap.add_argument("--threshold", type=float, default=0.02, help="block peak / RMS as a fraction of full scale")
    a = ap.parse_args()
    if a.wav:
        return main_wav(a)
    if not a.raw:
        raise SystemExit("make_jingle: --raw or --wav needed")

    data = array.array("h")
    with open(a.raw, "rb") as f:
        data.frombytes(f.read())
    if sys.byteorder != "little":
        data.byteswap()
    in_frames = len(data) // 2
    if in_frames == 0:
        raise SystemExit(f"make_jingle: {a.raw}: no samples")
    data, frames = resample(data, in_frames, a.factor)

    block = max(1, a.rate // 100)  # 10 ms
    limit = a.threshold * 32768
    onset_b = None
    for b in range(0, frames, block):
        seg = data[2 * b: 2 * min(frames, b + block)]
        if max(abs(v) for v in seg) > limit:
            onset_b = b
            break
    if onset_b is None:
        raise SystemExit(f"make_jingle: {a.raw}: no block above {a.threshold} of full scale")
    onset = onset_b

    # first phrase end: the first run of quiet blocks (RMS under threshold) of at least --gap seconds
    gap_blocks = max(1, math.ceil(a.gap * a.rate / block))
    end = frames
    run = 0
    for b in range(onset_b, frames, block):
        seg = data[2 * b: 2 * min(frames, b + block)]
        n = len(seg)
        rms = math.sqrt(sum(v * v for v in seg) / n) if n else 0.0
        if rms < limit:
            run += 1
            if run >= gap_blocks:
                end = b - (run - 1) * block
                break
        else:
            run = 0
    phrase_end_found = end < frames

    cap = int(a.limit * a.rate)
    n = min(end - onset, cap)
    if n <= 0:
        raise SystemExit(f"make_jingle: {a.raw}: empty tune")
    capped = (end - onset) > cap
    fade_n = min(int(a.fade * a.rate), n)
    clip = array.array("h", data[2 * onset: 2 * (onset + n)])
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
    print(f"make_jingle: factor {a.factor} (input {in_frames / a.rate:.3f} s, resampled {frames / a.rate:.3f} s)")
    print(f"make_jingle: onset {onset / a.rate:.3f} s, phrase end {end / a.rate:.3f} s"
          f"{'' if phrase_end_found else ' (no gap found, end of recording)'}, limit {a.limit:.2f} s"
          f"{' (cut at limit)' if capped else ''}")
    print(f"make_jingle: wrote {n / a.rate:.3f} s (fade {fade_n / a.rate:.2f} s, peak {peak / 32768:.3f}) -> {a.out}")


if __name__ == "__main__":
    main()
