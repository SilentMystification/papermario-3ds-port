#!/usr/bin/env python3
"""rom_hot_join: the ROM byte ranges that stay in RAM (hot) and the ranges that stream (cold), from the ROM file itself.

STREAM3. Writes 3ds/tests/resident/rom_hot_ranges.tsv: one line per merged hot range, columns
  start (hex ROM address), bytes (decimal), class (hot), source (what reads it, with the code line).
Every byte count comes from the ROM file (sizes and offsets in the SBN, INIT, BK, SEF, PER, PRG and asset table headers).
Hot classes (FACT, code read of src/audio/core/engine.c au_engine_init and au_load_INIT, au_load_BK_to_bank, au_load_PER, au_load_PRG):
  audio_sbn      SBN header 0x40 and the file table (numEntries * 8)          engine.c au_load_INIT
  audio_init     INIT header 0x20, song list, mseq list (extraFileList), bank list (ALIGN16 sizes)   au_load_INIT
  audio_bk       each bank of the init list: BK header 0x40 and the CR data (ALIGN16 instruments, loop, predictor, envelope)  au_load_BK_to_bank
  audio_sef      the SEF file (extraFileList[0])                              engine.c:249
  audio_per      the PER file (extraFileList[1]), header 0x10 + mdata.size - 0x10   au_load_PER
  audio_prg      the PRG file (extraFileList[2]), header 0x10 + min(mdata.size - 0x10, PRG_MAX_COUNT * 8)   au_load_PRG
  asset_table    the map asset table (header bytes at +0x10, 28-byte entries), read by find_asset on every map load  pm_map.c find_asset
  asset_party    the 8 party_* asset entries (compLen bytes each)              name prefix party (OPEN: not read-proven as hot)
Not in the ROM (not counted): common logic (static code in the 3dsx image, census (6) world logic).
UI (UIJOIN1): logos (dir logos, splat.yaml:1494, inside ui_icon), charset glyphs and palettes (splat.yaml:1024-1025) are placed.
  msg, filemenu, pause, level_up, inspect_icon: ROM offsets in romfill_tab.c, but the bytes are outside the keep table
  (pm_rom_drop), so they are listed as not placed (rom.pak fill blob). title_bg/title_data come from the asset table.
Also checked: each merged range against the keep table (3ds/src/rom_remap.h): a hot byte in a dropped range is an error.

Usage: python3 3ds/tools/rom_hot_join.py [--rom ver/us/baserom.z64] [--keep 3ds/src/rom_remap.h] [--out 3ds/tests/resident/rom_hot_ranges.tsv]
"""
import argparse
import re
import struct
import sys

SBN = 0xF00000          # splat.yaml:14778 audio segment, engine.c SBN_ROM_OFFSET (US)
ASSET_TABLE = 0x1E40020  # pm_map.c:24 ASSET_TABLE
PRG_MAX_COUNT = 0x40    # audio.h:125
ASSET_ENTRY = 0x1C      # pm_map.c AssetEntry, 28 bytes
BKHDR = 0x40            # audio.h BKHeader size


def a16(v):
    return (v + 0xF) & 0xFFF0  # audio.h ALIGN16_


def keep_table(path):
    txt = open(path, encoding="utf-8", errors="replace").read()
    keep = [tuple(int(x, 16) for x in m) for m in re.findall(r"\{\s*(0x[0-9A-Fa-f]+),\s*(0x[0-9A-Fa-f]+),\s*(0x[0-9A-Fa-f]+)\s*\}", txt)]
    return keep


def build(rom):
    be32 = lambda o: struct.unpack(">I", rom[o:o + 4])[0]
    be16 = lambda o: struct.unpack(">H", rom[o:o + 2])[0]
    rng = []  # (start, bytes, cls, source)
    # SBN header and file table (engine.c au_load_INIT reads sizeof(sbnHeader) and numEntries * 8 at fileListOffset)
    assert rom[SBN:SBN + 4] == b"SBN ", "audio segment is not an SBN file"
    fl_off = be32(SBN + 0x10)
    n_ent = be32(SBN + 0x14)
    ini_off = be32(SBN + 0x24)
    rng.append((SBN, BKHDR, "audio_sbn", "engine.c au_load_INIT: sbnHeader"))
    rng.append((SBN + fl_off, n_ent * 8, "audio_sbn", "engine.c au_load_INIT: sbnFileList"))
    entries = []
    for i in range(n_ent):
        off, data = be32(SBN + fl_off + i * 8), be32(SBN + fl_off + i * 8 + 4)
        entries.append((SBN + (off & 0xFFFFFF), data & 0xFFFFFF, data >> 24))
    # INIT (au_load_INIT)
    ini = SBN + ini_off
    assert rom[ini:ini + 4] == b"INIT", "INIT block not found"
    rng.append((ini, 0x20, "audio_init", "engine.c au_load_INIT: initHeader"))
    bank_off, bank_sz = be16(ini + 8), be16(ini + 10)
    song_off, song_sz = be16(ini + 12), be16(ini + 14)
    mseq_off, mseq_sz = be16(ini + 16), be16(ini + 18)
    rng.append((ini + song_off, a16(song_sz), "audio_init", "engine.c au_load_INIT: songList"))
    rng.append((ini + mseq_off, a16(mseq_sz), "audio_init", "engine.c au_load_INIT: extraFileList (mseq)"))
    rng.append((ini + bank_off, a16(bank_sz), "audio_init", "engine.c au_load_INIT: bkFileList"))
    # extraFileList: u16 file indices, [0] SEF, [1] PER, [2] PRG (engine.c:249-258)
    extra = [be16(ini + mseq_off + 2 * k) for k in range(3)]
    # bank list: InitBankEntry {u16 fileIndex; u8 bankIndex; u8 bankSet}, 0xFFFF ends it (load_banks.c au_load_BK_headers)
    bk_total = 0
    bk_n = 0
    for k in range(80):
        e = ini + bank_off + 4 * k
        fidx = be16(e)
        if fidx == 0xFFFF:
            break
        off, size, fmt = entries[fidx]
        assert fmt == 0x30, "bank entry %d is not a BK file (format %02x)" % (fidx, fmt)  # enums.h AU_FMT_BK
        hdr = rom[off:off + BKHDR]
        form = struct.unpack(">H", hdr[0x0C:0x0E])[0]
        if form != 0x4352:  # 'CR'
            raise SystemExit("bank %d format %04x is not CR: the boot read size is OPEN" % (fidx, form))
        ins = struct.unpack(">H", hdr[0x32:0x34])[0]
        loop = struct.unpack(">H", hdr[0x36:0x38])[0]
        pred = struct.unpack(">H", hdr[0x3A:0x3C])[0]
        env = struct.unpack(">H", hdr[0x3E:0x40])[0]
        n = a16(ins) + a16(loop) + a16(pred) + a16(env) + BKHDR  # au_load_BK_to_bank BK_READ_PROCESS_CR
        n = min(n, size)
        rng.append((off, n, "audio_bk", "engine.c au_load_BK_to_bank: bank %d (CR)" % fidx))
        bk_total += n
        bk_n += 1
    # SEF, PER, PRG (engine.c:249-258)
    sef_off, sef_size, _ = entries[extra[0]]
    rng.append((sef_off, sef_size, "audio_sef", "engine.c au_engine_init: SEF file %d" % extra[0]))
    per_off, _, _ = entries[extra[1]]
    per_size = be32(per_off + 4)
    rng.append((per_off, 0x10 + (per_size - 0x10), "audio_per", "engine.c au_load_PER: PER file %d" % extra[1]))
    prg_off, _, _ = entries[extra[2]]
    prg_size = be32(prg_off + 4)
    rng.append((prg_off, 0x10 + min(prg_size - 0x10, PRG_MAX_COUNT * 8), "audio_prg", "engine.c au_load_PRG: PRG file %d" % extra[2]))
    # asset table (pm_map.c find_asset reads the whole table, header at +0x10)
    at_bytes = be32(ASSET_TABLE + 0x10)
    rng.append((ASSET_TABLE, at_bytes, "asset_table", "pm_map.c find_asset: map asset table (ASSET_TABLE)"))
    party_n = 0
    party_bytes = 0
    for i in range(at_bytes // ASSET_ENTRY):
        e = rom[ASSET_TABLE + i * ASSET_ENTRY:ASSET_TABLE + (i + 1) * ASSET_ENTRY]
        name = e[:0x10].split(b"\0")[0].decode("latin1")
        if not name.startswith("party_"):
            continue
        comp = be32(ASSET_TABLE + i * ASSET_ENTRY + 0x14)
        off = ASSET_TABLE + be32(ASSET_TABLE + i * ASSET_ENTRY + 0x10)
        rng.append((off, comp, "asset_party", "asset table entry %s (compLen)" % name))
        party_n += 1
        party_bytes += comp
    # title screen: two asset table entries (title_bg, title_data), read by the title state (state_title_screen.c)
    for i in range(at_bytes // ASSET_ENTRY):
        e = ASSET_TABLE + i * ASSET_ENTRY
        name = rom[e:e + 0x10].split(b"\0")[0].decode("latin1")
        if name in ("title_bg", "title_data"):
            rng.append((ASSET_TABLE + be32(e + 0x10), be32(e + 0x14), "ui_title", "asset table entry %s (compLen)" % name))
    # UI icons: the splat segment pm_icons (splat.yaml:1493), its end is the next segment (splat.yaml:1501)
    rng.append((0x1CC310, 0x2191B0 - 0x1CC310, "ui_icon", "splat.yaml:1493 pm_icons (end: splat.yaml:1501)"))
    # logos (splat.yaml:1494 dir logos, start 0x1FE1B0; logo_n64 28672 + logo_is 57344 + logo_nintendo 24576 = 0x1B000,
    # end title/bg_1 at 0x2191B0). Inside the ui_icon range above: merged, no new bytes.
    rng.append((0x1FE1B0, 0x2191B0 - 0x1FE1B0, "ui_logos", "splat.yaml:1494 dir logos (0x1FE1B0..0x2191B0)"))
    # charset (splat.yaml:1016-1025): pm_charset standard, 166 glyphs 16x16 ci4 (0xA6 * 128 = 0x5300) from 0x10F1B0.
    # rom_remap.h keep: 0x10F1B0 + 0x5100 kept; 0x1142B0..0x1144B0 is in pm_rom_drop ("charset(code)"), not placed.
    rng.append((0x10F1B0, 0x5100, "ui_charset", "splat.yaml:1024 pm_charset standard (glyphs 0x10F1B0..0x1142B0; keep rom_remap.h)"))
    # palettes (splat.yaml:1025 pm_charset_palettes standard, size 0x50 at 0x1144B0)
    rng.append((0x1144B0, 0x50, "ui_charset", "splat.yaml:1025 pm_charset_palettes standard (0x50)"))
    return rng, bk_n, bk_total, party_n, party_bytes


# UI assets from the romfill table (3ds/src/romfill_tab.c, generated from splat.yaml by romfill_gen.py: ROM offset, size).
# Their ROM bytes are not in the keep table (pm_rom_drop), so they cannot be a ROM-address hot range. The lite rom.pak
# holds them after the packed image (romfill_gen.py: the fill blob), and pm_romfill.c copies every row into its static
# array at boot. Listed as not placed, with the byte count from the table.
UNPLACED_UI = [
    ("msg", r"^ui_msg_"),
    ("filemenu (ui_images_filemenu_pause: ui_pause_, ui_files_)", r"^(ui_pause_|ui_files_)"),
    ("pause (pause_)", r"^pause_"),
    ("level_up", r"^level_up_"),
    ("inspect_icon", r"^inspect_icon"),
]


def romfill_rows(path):
    """(name, ROM offset, size) of each row of romfill_tab.c."""
    rows = []
    for ln in open(path, encoding="utf-8", errors="replace"):
        m = re.match(r'\s*\{\s*"([^"]+)",\s*(0x[0-9A-Fa-f]+)U?,\s*(\d+)U?,\s*(\d+),\s*(\d+)U?\s*\}', ln)
        if m:
            rows.append((m.group(1), int(m.group(2), 16), int(m.group(3))))
    return rows


def inside_keep(keep, s, n):
    cur, e = s, s + n
    while cur < e:
        hit = [k for k in keep if k[0] <= cur < k[0] + k[1]]
        if not hit:
            return False
        cur = min(e, hit[0][0] + hit[0][1])
    return True


def unplaced_lines(rows, keep):
    out = []
    for label, pat in UNPLACED_UI:
        sel = [r for r in rows if re.search(pat, r[0])]
        nb = sum(r[2] for r in sel)
        nout = sum(1 for r in sel if not inside_keep(keep, r[1], r[2]))
        out.append("# not placed: %s, %d rows, %d bytes (ROM 0x%08X..0x%08X); %d rows outside the keep table. "
                   "Bytes live in the rom.pak fill blob (romfill_tab.c), copied to static arrays at boot (pm_romfill.c)" % (
                       label, len(sel), nb, min(r[1] for r in sel), max(r[1] + r[2] for r in sel), nout))
    return out


def merge(rng):
    rng = sorted(r for r in rng if r[1] > 0)
    out = []
    for s, n, cls, src in rng:
        e = s + n
        # merge overlaps, and touching ranges of one class only (a class boundary keeps its own line)
        if out and (s < out[-1][1] or (s == out[-1][1] and cls == out[-1][2])):
            ps, pe, pc, psrc = out[-1]
            out[-1] = (ps, max(pe, e), pc, psrc if (src in psrc) else psrc + "; " + src)
        else:
            out.append((s, e, cls, src))
    return out


def map_ranges(rom):
    """Per map: the asset table entries <map>_shape and <map>_hit (compLen bytes at ASSET_TABLE + offset). Returns (map, start, len, kind)."""
    at_bytes = struct.unpack(">I", rom[ASSET_TABLE + 0x10:ASSET_TABLE + 0x14])[0]
    out = []
    for i in range(at_bytes // ASSET_ENTRY):
        e = ASSET_TABLE + i * ASSET_ENTRY
        name = rom[e:e + 0x10].split(b"\0")[0].decode("latin1")
        for kind in ("shape", "hit"):
            if name.endswith("_" + kind):
                out.append((name[:-len(kind) - 1], ASSET_TABLE + struct.unpack(">I", rom[e + 0x10:e + 0x14])[0],
                            struct.unpack(">I", rom[e + 0x14:e + 0x18])[0], kind))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", default="ver/us/baserom.z64")
    ap.add_argument("--keep", default="3ds/src/rom_remap.h")
    ap.add_argument("--out", default="3ds/tests/resident/rom_hot_ranges.tsv")
    ap.add_argument("--c", default="", help="also write the C table (3ds/src/rom_hot.h)")
    ap.add_argument("--map-out", default="3ds/tests/resident/rom_map_ranges.tsv", help="per-map shape and hit ranges")
    ap.add_argument("--romfill", default="3ds/src/romfill_tab.c", help="UI asset rows (ROM offset, size) for the not-placed list")
    a = ap.parse_args(argv)
    rom = open(a.rom, "rb").read()
    rng, bk_n, bk_total, party_n, party_bytes = build(rom)
    merged = merge(rng)
    keep = keep_table(a.keep)
    lines = ["# rom_hot_ranges.tsv (STREAM3, generated by 3ds/tools/rom_hot_join.py from the ROM file; do not edit)",
             "# start\tbytes\tclass\tsource"]
    total = 0
    per_cls = {}
    for s, e, cls, src in merged:
        n = e - s
        total += n
        per_cls[cls] = per_cls.get(cls, 0) + n
        lines.append("0x%08X\t%d\t%s\t%s" % (s, n, cls, src))
    # keep check: each hot byte must be in a keep range (ROM address)
    missing = 0
    for s, e, cls, src in merged:
        cur = s
        while cur < e:
            hit = [k for k in keep if k[0] <= cur < k[0] + k[1]]
            if not hit:
                missing += 1
                break
            cur = min(e, hit[0][0] + hit[0][1])
    lines.append("# total hot bytes %d (merged), per class: %s" % (total, ", ".join("%s %d" % kv for kv in sorted(per_cls.items()))))
    lines.append("# BK banks in the init list: %d, CR boot bytes %d; party entries %d, bytes %d" % (bk_n, bk_total, party_n, party_bytes))
    lines += unplaced_lines(romfill_rows(a.romfill), keep)
    lines.append("# ranges not in the keep table: %d (0 needed)" % missing)
    open(a.out, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
    mr = map_ranges(rom)
    mt = ["# rom_map_ranges.tsv (STREAM4, generated by 3ds/tools/rom_hot_join.py from the ROM asset table; do not edit)",
          "# map\tkind\tstart\tbytes"]
    mt += ["%s\t%s\t0x%08X\t%d" % (m, k, st, ln) for m, st, ln, k in mr]
    open(a.map_out, "w", encoding="utf-8", newline="\n").write("\n".join(mt) + "\n")
    if a.c:
        c = ["/* rom_hot.h: generated by 3ds/tools/rom_hot_join.py from the ROM (STREAM3). Do not edit.",
             " * The ROM ranges that stay in RAM (hot): merged, sorted by ROM address. Source per range: rom_hot_ranges.tsv. */",
             "#define PM_ROM_HOT_N %d" % len(merged),
             "static const unsigned pm_rom_hot[PM_ROM_HOT_N][2] = {"]
        for s, e, cls, src in merged:
            c.append("    { 0x%08Xu, 0x%Xu }, /* %s: %s */" % (s, e - s, cls, src.replace("*/", "")))
        c.append("};")
        open(a.c, "w", encoding="utf-8", newline="\n").write("\n".join(c) + "\n")
    print("rom_hot_join: %d merged ranges, hot %d bytes (%s); keep misses %d; wrote %s" % (
        len(merged), total, ", ".join("%s %d" % kv for kv in sorted(per_cls.items())), missing, a.out))
    return 0 if missing == 0 else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
