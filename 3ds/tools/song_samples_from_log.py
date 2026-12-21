#!/usr/bin/env python3
"""song_samples_from_log: the sample list of every song, from the songscan log (STREAM8).

The game (debug switch songscan, pm_dbg_game.c song_scan_tick) logs each song's sample list from the real
au_song_samples (pm_prefetch.c pm_song_samples_log):
  songsamp: song <N> samples <K>
  songsamp: song <N> off <ROM hex> bytes <B>
This tool reads those lines and writes 3ds/tests/resident/song_samples.tsv: one line per (song, sample):
  song  off (hex ROM offset)  bytes (decimal)  source
Duplicate (song, off) pairs are kept once. A song with no samples line is listed in the stderr report.

Usage: python3 3ds/tools/song_samples_from_log.py <log> [--out 3ds/tests/resident/song_samples.tsv]
The ROM is not read here: the offsets and sizes come from the game's own scan on the device/emulator.
"""
import argparse, re, sys

HDR = re.compile(r"songsamp: song (\d+) samples (\d+)")
ROW = re.compile(r"songsamp: song (\d+) off ([0-9a-fA-F]+) bytes (\d+)")
DONE = re.compile(r"songscan: done (\d+) songs")


def parse(lines):
    counts, rows, seen, done = {}, [], set(), None
    for ln in lines:
        m = HDR.search(ln)
        if m:
            counts[int(m.group(1))] = int(m.group(2))
            continue
        m = ROW.search(ln)
        if m:
            song, off, nb = int(m.group(1)), int(m.group(2), 16), int(m.group(3))
            if (song, off) in seen:
                continue
            seen.add((song, off))
            rows.append((song, off, nb))
            continue
        m = DONE.search(ln)
        if m:
            done = int(m.group(1))
    return counts, rows, done


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("--out", default="3ds/tests/resident/song_samples.tsv")
    a = ap.parse_args()
    with open(a.log, encoding="utf-8", errors="replace") as f:
        counts, rows, done = parse(f)
    if done is None:
        print("song_samples_from_log: no 'songscan: done' line: the scan did not finish", file=sys.stderr)
        return 1
    rows.sort()
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        f.write("song\toff\tbytes\tsource\n")
        for song, off, nb in rows:
            f.write("%d\t%08x\t%d\tau_song_samples (pm_prefetch.c pm_song_samples_log)\n" % (song, off, nb))
    missing = [s for s in range(done) if s not in counts]
    for s in missing:
        print("song_samples_from_log: song %d has no samples line (not started or not logged)" % s, file=sys.stderr)
    zero = [s for s, k in sorted(counts.items()) if k == 0]
    print("songs %d, with samples line %d, samples %d, songs with zero samples %d" % (done, len(counts), len(rows), len(zero)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
