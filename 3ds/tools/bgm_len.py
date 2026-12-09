#!/usr/bin/env python3
"""LOCAL-ONLY: true length of the first phrase of a BGM file, from its command stream.

    bgm_len.py assets/us/audio/76_310.bgm [--variation 0] [--bpm 156]

Reads the same format as src/audio/bgm_player.c (BGMHeader in src/audio.h, au_bgm_player_read_composition,
au_bgm_load_phrase, au_bgm_player_update_playing): header 'BGM ' size name, timingPreset at 0x10 (ticks per
beat from BgmTicksRates in src/audio/sfx_player.c), compositions[4] (u16, words, file relative) at 0x14. A
composition is a list of PLAY_PHRASE commands (nibble 1, phrase offset in words from the composition start).
A phrase is 16 track entries (u32: read position in the high half, bytes from the phrase start; 0 = unused;
bit 0x100 = off). A track stream: 0x00 end, 0x01..0x77 delay in ticks, 0x78..0x7F two-byte delay, 0x80..0xD3
note (velocity byte, length byte or two), 0xE0..0xFF command with SeqCmdArgCounts[op - 0xE0] argument bytes.
Time in seconds per tick = 60 / (bpm * ticks_per_beat). Tempo changes come from E0 MasterTempo (u16 bpm).
Phrase length = the latest track end. Branch (FC) and Detour (FE) are reported, not followed.
Standard library only.
"""
import argparse
import struct
import sys

SEQ_CMD_ARG_COUNTS = [
    2, 1, 1, 1, 4, 3, 2, 0,
    2, 1, 1, 1, 1, 1, 1, 2,
    3, 1, 1, 0, 2, 1, 3, 1,
    0, 0, 0, 0, 3, 3, 3, 3,
]  # sfx_player.c SeqCmdArgCounts, index op - 0xE0
BGM_TICKS_RATES = [48, 24, 32, 40, 48, 56, 64, 48]  # sfx_player.c BgmTicksRates, index timingPreset
TRACKS = 16


def be16(b, o):
    return struct.unpack_from(">H", b, o)[0]


def be32(b, o):
    return struct.unpack_from(">I", b, o)[0]


def walk_track(b, start, notes):
    """Return (tick list of tempo changes, end tick, flags) for one track stream."""
    pos = start
    tick = 0
    tempos = []  # (tick, bpm)
    flags = []
    while True:
        op = b[pos]
        pos += 1
        if op == 0:
            return tempos, tick, flags
        if op < 0x80:
            if op >= 0x78:
                tick += ((op & 7) << 8) + b[pos] + 0x78
                pos += 1
            else:
                tick += op
        elif op < 0xD4:
            pos += 1  # velocity
            ln = b[pos]
            pos += 1
            if ln >= 0xC0:
                pos += 1
            notes[0] += 1
        elif op < 0xE0:
            flags.append(f"op {op:#x} at {pos - 1:#x}")
            return tempos, tick, flags
        else:
            n = SEQ_CMD_ARG_COUNTS[op - 0xE0]
            if op == 0xE0:
                tempos.append((tick, be16(b, pos)))
            if op in (0xFC, 0xFE):
                flags.append(f"branch/detour op {op:#x} at {pos - 1:#x}")
                return tempos, tick, flags
            if op == 0xE4:
                flags.append(f"tempo fade op {op:#x} at {pos - 1:#x}")
            pos += n


def phrase_length(b, phrase, bpm0, tpb):
    tempos_all = []
    ends = []
    flags = []
    notes = [0]
    for i in range(TRACKS):
        info = be32(b, phrase + 4 * i)
        off = info >> 16
        if off == 0 or (info & 0x100):
            continue
        tempos, end, fl = walk_track(b, phrase + off, notes)
        tempos_all += tempos
        ends.append(end)
        flags += [f"track {i}: {f}" for f in fl]
    if not ends:
        return 0.0, flags, notes[0]
    tempos_all.sort()
    sec_per_tick = lambda bpm: 60.0 / (bpm * tpb)
    # integrate the tempo timeline up to the last track end (tick)
    last = max(ends)
    t = 0.0
    cur_tick = 0
    bpm = bpm0
    for tk, nb in tempos_all:
        if tk > last:
            break
        t += (tk - cur_tick) * sec_per_tick(bpm)
        cur_tick = tk
        bpm = nb
    t += (last - cur_tick) * sec_per_tick(bpm)
    return t, flags, notes[0]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("bgm")
    ap.add_argument("--variation", type=int, default=0)
    ap.add_argument("--bpm", type=float, default=156.0, help="BGM_DEFAULT_BPM when no E0 comes first")
    a = ap.parse_args()
    b = open(a.bgm, "rb").read()
    if b[0:4] != b"BGM ":
        raise SystemExit("bgm_len: not a BGM file")
    size = be32(b, 4)
    preset = b[0x10]
    tpb = BGM_TICKS_RATES[preset]
    comp_off = be16(b, 0x14 + 2 * a.variation) << 2
    comp = comp_off
    print(f"bgm_len: file {len(b)} bytes, header size {size}, timingPreset {preset} -> {tpb} ticks per beat")
    print(f"bgm_len: composition {a.variation} at {comp:#x}")
    phrases = []
    p = comp
    while True:
        cmd = be32(b, p)
        if cmd >> 28 != 1:
            break
        phrases.append(comp + ((cmd & 0xFFFF) << 2))
        p += 4
    print(f"bgm_len: composition phrase plays {len(phrases)}")
    first = phrases[0]
    total = 0.0
    for k, ph in enumerate(phrases):
        L, flags, nnotes = phrase_length(b, ph, a.bpm, tpb)
        if k == 0:
            total = L
        print(f"bgm_len: phrase {k} at {ph:#x}: length {L:.3f} s, notes {nnotes}"
              + (f", flags {flags}" if flags else ""))
    print(f"bgm_len: first phrase T = {total:.3f} s (bpm {a.bpm} until the first E0)")


if __name__ == "__main__":
    sys.exit(main())
