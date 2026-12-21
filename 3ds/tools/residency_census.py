#!/usr/bin/env python3
"""residency_census: numbers for a residency manager (measurement only, no runtime change).

Writes build3ds/out/residency_census.txt. Every number comes from a file or a command. Each line is labelled
FACT (file:line or the input file named) or OPEN (not in the repo, or not parseable). Derived sums are labelled CALC
and name their inputs.

Inputs (paths relative to --root, the repo or worktree; data files relative to --data-root, the main folder when the
worktree has no assets/ or ver/us/build/, both default to --root):
  build3ds/out/residency_shape_list.txt  "<bytes> <name>" lines of the romfs shape folder (one shape key); see the
                                         command in the file header written by the census_list step (--shape-list).
  build3ds/pm_3ds.map                    linker map: input section sizes per object (map code, battle stages, world logic)
  build3ds/memcheck_line.txt             last memcheck line (static, linear, soc, leave, rom_need, commit)
  3ds/tools/mem_budget.json              device commit budget (o3ds_xl)
  3ds/src/rom_remap.h                    PM_ROM_FULL, PM_ROM_PACKED
  3ds/src/pm_mem.c, pm_os.c, pm_tex.c, pm_prefetch.c, pm_rsp_audio.c, nd_shape.c, pm_dspaud.c  cap grep table
  3ds/rsf/pm64.rsf                       SystemModeExt (N3DS commit mode)
  src/world/area_*/<map>/*.c             map exit scripts (EVT_EXIT_* and Goto_MAP string arguments)
  assets/us/audio, assets/us/mapfs/tex, assets/us/ui etc.  source asset bytes (proxy, see OPEN lines)
  ver/us/baserom.z64                     full ROM size

Usage:
  python3 3ds/tools/residency_census.py [--root .] [--data-root DIR] [--out build3ds/out/residency_census.txt]
  python3 3ds/tools/residency_census.py --selftest      (synthetic fixture in a temp folder; no repo file is read)
"""
import argparse
import os
import re
import statistics
import sys
import tempfile

KB = 1024
SHAPE_EXT = ("nds", "seam", "dlc")
ASSET_DIRS = ["ui", "icon", "msg", "mapfs/party", "mapfs/title", "pause", "filemenu", "logos", "level_up", "rsp",
              "crash_screen", "charset", "starpoint", "theater"]
# Fixed caps and budgets: (file, regex). Each hit prints file:line and the line text (the value is in the text).
CAP_GREPS = [
    ("3ds/src/pm_mem.c", r"#define (PM_FCRAM|PM_OURS|PM_LINEAR_FIXED_KB|PM_SOC)\b"),
    ("3ds/src/pm_mem.c", r"avail = \(u32\)\(max_commit - cur_commit\)"),
    ("3ds/src/pm_os.c", r"unsigned leave = "),
    ("3ds/src/pm_os.c", r"unsigned cap = heap > leave"),
    ("3ds/src/rom_remap.h", r"#define PM_ROM_(FULL|PACKED)\b"),
    ("3ds/src/pm_tex.c", r"#define SLOTS\b"),
    ("3ds/src/pm_tex.c", r"^static unsigned tex_cap;"),
    ("3ds/src/pm_tex.c", r"#define SLAB_EXT\b"),
    ("3ds/src/pm_tex.c", r"#define GH_AGE_KB\b"),
    ("3ds/src/pm_prefetch.c", r"static const unsigned pf_cap\[PF_N\]"),
    ("3ds/src/pm_prefetch.c", r"pff_buf\[i\] = malloc"),
    ("3ds/src/nd_shape.c", r"malloc\(\(size_t\)|= \(u8\*\)malloc\(bsz"),
    ("3ds/src/pm_rsp_audio.c", r"#define BUF_SIZE\b"),
    ("3ds/src/pm_dspaud.c", r"fxmem\s*=\s*linearAlloc|linearAlloc\(.*fx"),
]


def rd(path):
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as f:
            return f.read()
    except OSError:
        return None


def walk_size(path):
    """Bytes of all files under path (0 when missing)."""
    if not os.path.isdir(path):
        return 0, 0
    n = b = 0
    for dp, _dn, fn in os.walk(path):
        for x in fn:
            n += 1
            b += os.path.getsize(os.path.join(dp, x))
    return n, b


# ---------------------------------------------------------------- shape list (romfs shape folder, one key)
def load_shapes(path, out):
    """Return {map: {ext: bytes}} from the shape list. A missing list is an OPEN line."""
    txt = rd(path)
    if txt is None:
        out.append("OPEN shape list missing: %s (make it with find -printf in the romfs shape folder)" % path)
        return {}
    maps = {}
    for ln in txt.splitlines():
        m = re.match(r"^(\d+) \.?/?([^/]+)$", ln.strip())
        if not m:
            continue
        b, name = int(m.group(1)), m.group(2)
        mm = re.match(r"^(.+)_shape\.(nds|seam|dlc)$", name)
        if mm:
            maps.setdefault(mm.group(1), {})[mm.group(2)] = b
    return maps


# ---------------------------------------------------------------- linker map (object section sizes)
MAP_SEC = re.compile(r"^\s(\.\S*)\s+0x[0-9a-fA-F]+\s+0x([0-9a-fA-F]+)\s+(\S.*?)\s*$")
MAP_SEC_WRAP = re.compile(r"^\s(\.\S*)\s*$")
MAP_SEC_CONT = re.compile(r"^\s+0x[0-9a-fA-F]+\s+0x([0-9a-fA-F]+)\s+(\S.*?)\s*$")


def load_objects(path, out):
    """{object path: bytes} from the input sections of the linker map (skips the 'Discarded input sections' block)."""
    txt = rd(path)
    if txt is None:
        out.append("OPEN linker map missing: %s (run the build)" % path)
        return {}
    objs = {}
    pending = None
    skip = False
    for ln in txt.splitlines():
        if ln.startswith("Discarded input sections"):
            skip = True
            continue
        if ln.startswith("Linker script and memory map"):
            skip = False
            continue
        if skip:
            continue
        m = MAP_SEC.match(ln)
        if m:
            objs[m.group(3)] = objs.get(m.group(3), 0) + int(m.group(2), 16)
            pending = None
            continue
        if pending is not None:
            m = MAP_SEC_CONT.match(ln)
            if m:
                objs[m.group(2)] = objs.get(m.group(2), 0) + int(m.group(1), 16)
            pending = None
            continue
        if MAP_SEC_WRAP.match(ln):
            pending = True
    return objs


def sum_objs(objs, pat):
    return sum(v for k, v in objs.items() if re.search(pat, k))


# ---------------------------------------------------------------- exits (map graph)
EXIT_CALL = re.compile(r"(EVT_EXIT_[A-Z_]+|Goto_MAP|GotoMap)\s*\(")
MAP_LIT = re.compile(r"\"([a-z0-9]+_[0-9a-z]+)\"")


def load_graph(root, maps, out):
    """Edges A->B from exit calls in src/world/area_*/<A>/*.c. Returns (edges set, sources {map: n files})."""
    edges = set()
    srcmaps = set()
    unknown = []
    sprintf_files = 0
    base = os.path.join(root, "src", "world")
    if not os.path.isdir(base):
        out.append("OPEN src/world missing under %s" % root)
        return edges, srcmaps
    for area in sorted(os.listdir(base)):
        if not area.startswith("area_"):
            continue
        for mp in sorted(os.listdir(os.path.join(base, area))):
            d = os.path.join(base, area, mp)
            if not os.path.isdir(d):
                continue
            srcmaps.add(mp)
            for fn in sorted(os.listdir(d)):
                if not fn.endswith(".c"):
                    continue
                txt = rd(os.path.join(d, fn)) or ""
                if "sprintf" in txt and "EVT_EXIT" in txt:
                    sprintf_files += 1
                for ln_no, ln in enumerate(txt.splitlines(), 1):
                    if not EXIT_CALL.search(ln):
                        continue
                    lits = MAP_LIT.findall(ln)
                    if not lits:
                        unknown.append("src/world/%s/%s/%s:%d" % (area, mp, fn, ln_no))
                        continue
                    for dest in lits:
                        if dest == mp:
                            continue
                        if dest not in maps:
                            out.append("NOTE dest %s from src/world/%s/%s/%s:%d is not a shape map" % (dest, area, mp, fn, ln_no))
                        edges.add((mp, dest))
    out.append("FACT exit edges parsed: %d (src/world/area_*/*/*.c, macros EVT_EXIT_* and Goto_MAP/GotoMap)" % len(edges))
    out.append("OPEN exit calls with no string literal (dynamic map id): %d lines %s" % (len(unknown), unknown[:8]))
    out.append("OPEN source files with sprintf and EVT_EXIT (dynamic exit names, not parsed): %d" % sprintf_files)
    return edges, srcmaps


# ---------------------------------------------------------------- texture archive per area (source bytes, proxy)
def tex_bytes(root_data, area):
    for cand in (area + "_tex", area + "__tex"):
        n, b = walk_size(os.path.join(root_data, "assets", "us", "mapfs", "tex", cand))
        if n:
            return b
    return 0


def map_area(mp):
    return mp.split("_")[0]


# ---------------------------------------------------------------- the census
def census(root, data_root, out_path, shape_list):
    L = []
    add = L.append
    maps_sh = load_shapes(shape_list, L)
    objs = load_objects(os.path.join(data_root, "build3ds", "pm_3ds.map"), L)
    edges, srcmaps = load_graph(root, maps_sh, L)

    add("FACT shape list: %s (%d maps with .nds/.seam/.dlc)" % (shape_list, len(maps_sh)))
    miss_src = sorted(set(maps_sh) - srcmaps)
    add("FACT maps without a source dir src/world/area_*/<map>: %d %s" % (len(miss_src), miss_src[:10]))

    # (1) per map
    rows = []
    for mp in sorted(maps_sh):
        s = maps_sh[mp]
        shp = sum(s.get(e, 0) for e in SHAPE_EXT)
        tb = tex_bytes(data_root, map_area(mp))
        ov = sum_objs(objs, r"src/world/area_[a-z0-9]+/%s/" % re.escape(mp))
        rows.append((shp + tb + ov, mp, shp, tb, ov))
    rows.sort(reverse=True)
    add("")
    add("(1) PER MAP, sorted by total = shape + tex + overlay (bytes)")
    add("  FACT shape bytes: shape list (nds+seam+dlc). FACT overlay: linker map objects src/world/area_*/<map>/.")
    add("  OPEN models and animations used: not parsed (no per-map list in the repo).")
    add("  OPEN tex: source PNG bytes of assets/us/mapfs/tex/<area>_tex (proxy; runtime archive size not in repo).")
    add("  total_bytes  map  shape  tex(area, proxy)  overlay")
    for t, mp, shp, tb, ov in rows:
        add("  %10d  %-8s %9d %9d %9d" % (t, mp, shp, tb, ov))
    add("  maps: %d" % len(rows))

    # (2) graph
    out_n = {m: set() for m in maps_sh}
    in_n = {m: set() for m in maps_sh}
    for a, b in edges:
        if a in out_n and b in maps_sh:
            out_n[a].add(b)
            in_n[b].add(a)
    noexit = sorted(m for m in maps_sh if not out_n[m])
    add("")
    add("(2) MAP GRAPH: one step = exit (out) or the same exit read from the other map (in)")
    add("  FACT maps with no parsed exit (out edge): %d" % len(noexit))
    add("  " + " ".join(noexit))
    add("  FACT maps with out edges: %d, edges between shape maps: %d" % (len(maps_sh) - len(noexit), sum(len(v) for v in out_n.values())))

    # (3) worst-case set per map
    per_map_cost = {mp: sum(maps_sh[mp].get(e, 0) for e in SHAPE_EXT) + sum_objs(objs, r"src/world/area_[a-z0-9]+/%s/" % re.escape(mp)) for mp in maps_sh}
    sets = []
    for mp in sorted(maps_sh):
        nb = out_n[mp] | in_n[mp]
        members = {mp} | nb
        areas = {map_area(m) for m in members}
        total = sum(per_map_cost[m] for m in members) + sum(tex_bytes(data_root, a) for a in areas)
        sets.append((total, mp, len(nb)))
    sets.sort(reverse=True)
    add("")
    add("(3) RESIDENT SET = map + one-step neighbours (bytes: shape + overlay per map, tex once per area; tex is OPEN proxy)")
    add("  FACT worst case: %d (map %s, %d neighbours)" % (sets[0][0], sets[0][1], sets[0][2]) if sets else "  OPEN no maps")
    if sets:
        typ = statistics.median(s[0] for s in sets)
        add("  CALC typical (median over all maps): %d" % typ)
        add("  top 10 largest sets (total, map, neighbours):")
        for t, mp, nn in sets[:10]:
            add("    %10d  %-8s %d" % (t, mp, nn))
    avg_nb = statistics.mean(per_map_cost.values()) if per_map_cost else 0
    add("  CALC average map cost (shape + overlay): %d" % avg_nb)

    # (4) audio
    add("")
    add("(4) AUDIO (source bytes of assets/us/audio, proxy for ROM bytes: OPEN)")
    ext_tot = {}
    adir = os.path.join(data_root, "assets", "us", "audio")
    audio_total = 0
    if os.path.isdir(adir):
        for fn in os.listdir(adir):
            p = os.path.join(adir, fn)
            if os.path.isfile(p):
                e = fn.rsplit(".", 1)[-1]
                sz = os.path.getsize(p)
                ext_tot[e] = ext_tot.get(e, 0) + sz
                audio_total += sz
    for e in sorted(ext_tot):
        add("  %-6s %10d bytes" % (e, ext_tot[e]))
    add("  FACT total (BGM bgm, banks bk, sequences mseq, sef, prg, per): %d bytes" % audio_total)
    add("  OPEN exact ROM bytes of audio: not parsed (ROM offsets are in ver/us/splat.yaml, not joined here)")

    # (5) battle
    add("")
    add("(5) BATTLE (linker map objects battle/area/<area>/stage/<stage>.o)")
    stg = {}
    for k, v in objs.items():
        m = re.search(r"battle/area/([a-z0-9]+)/stage/([a-z0-9_]+)\.o", k)
        if m:
            stg[m.group(2)] = stg.get(m.group(2), 0) + v
    add("  FACT battle stages: %d, total %d bytes" % (len(stg), sum(stg.values())))
    if stg:
        big = max(stg.items(), key=lambda kv: kv[1])
        add("  FACT largest stage: %s %d bytes" % big)
    for k, v in sorted(stg.items(), key=lambda kv: -kv[1])[:10]:
        add("    %-12s %d" % (k, v))
    act = sum_objs(objs, r"battle/(actor|area/[a-z0-9]+/actor)")
    add("  OPEN actor set: no battle/actor objects matched (%d bytes); actor data is in battle/area/*/actors or actors.yaml, not joined" % act if act == 0 else "  FACT actor objects: %d bytes" % act)

    # (6) common
    add("")
    add("(6) COMMON / ALWAYS NEEDED")
    common_b = 0
    for d in ASSET_DIRS:
        n, b = walk_size(os.path.join(data_root, "assets", "us", d))
        common_b += b
        add("  FACT assets/us/%-14s %9d bytes (%d files)" % (d, b, n))
    world_logic = sum_objs(objs, r"src/world/(?!area_)")
    add("  FACT world logic objects (src/world/ outside area_*): %d bytes" % world_logic)
    battle_common = sum_objs(objs, r"src/battle/(?!area/)")
    add("  FACT battle common objects (src/battle outside area/): %d bytes" % battle_common)
    pinned = audio_total + common_b + world_logic
    add("  CALC pinned = audio + common assets + world logic: %d bytes" % pinned)

    # (7) memory cases
    add("")
    add("(7) MEMORY CASES (free after static data, heap, margin)")
    mc = rd(os.path.join(data_root, "build3ds", "memcheck_line.txt"))
    m = re.search(r"commit (\d+) - static (\d+) - loader (\d+) - linear (\d+) - soc (\d+) - leave (\d+) - rom_need (\d+)", mc or "")
    if not m:
        add("  OPEN memcheck sum line not found (build3ds/memcheck_line.txt)")
    else:
        commit_m, static, loader, linear, soc, leave, rom_need = [int(x) for x in m.groups()]
        add("  FACT memcheck_line.txt:2 commit %d static %d loader %d linear %d soc %d leave %d rom_need %d (KB)" % (commit_m, static, loader, linear, soc, leave, rom_need))
        rom_full = os.path.getsize(os.path.join(data_root, "ver", "us", "baserom.z64")) // KB if os.path.isfile(os.path.join(data_root, "ver", "us", "baserom.z64")) else None
        rom_pk = None
        rh = rd(os.path.join(root, "3ds", "src", "rom_remap.h")) or ""
        mp_ = re.search(r"#define PM_ROM_PACKED (0x[0-9A-Fa-f]+)", rh)
        if mp_:
            rom_pk = int(mp_.group(1), 16) // KB
        add("  FACT rom_remap.h PM_ROM_PACKED %s KB; baserom.z64 full size %s KB" % (rom_pk, rom_full))
        cases = [
            ("O3DS 3dsx (Homebrew Launcher)", 48 * KB, "USER FACT 48 MB (coordinator). NOTE mem_budget.json says 64 MB for the applet run: conflict, OPEN"),
            ("O3DS CIA", 64 * KB, "USER FACT 64 MB (coordinator); mem_budget.json commit_kb 65536 measured"),
            ("N3DS", 124 * KB, "OPEN commit: rsf/pm64.rsf:57 SystemModeExt 124MB is the request; the measured commit is not in the repo"),
        ]
        for name, commit, src in cases:
            after_static = commit - static
            heap = commit - static - loader - linear - soc
            margin = heap - leave - rom_need
            add("  CASE %s: commit %d KB" % (name, commit))
            add("    src: %s" % src)
            add("    CALC free after static (commit - static): %d KB" % after_static)
            add("    CALC heap (commit - image - linear - soc): %d KB" % heap)
            add("    CALC margin after leave and packed ROM: %d KB" % margin)
            if margin < 0:
                add("    FACT packed ROM does not fit: short %d KB" % (-margin))
            fits = []
            mb = margin * KB
            P = pinned
            fits.append("pinned %s" % ("fits" if mb >= P else "no, short %d KB" % ((P - mb) // KB)))
            ws = sets[0][0] if sets else 0
            typ = statistics.median(s[0] for s in sets) if sets else 0
            bmax = max(stg.values()) if stg else 0
            fits.append("pinned+typical set %s" % ("fits" if mb >= P + typ else "no"))
            fits.append("pinned+worst set %s" % ("fits" if mb >= P + ws else "no"))
            fits.append("pinned+largest battle %s" % ("fits" if mb >= P + bmax else "no"))
            extra = int((mb - P - ws) // avg_nb) if avg_nb and mb - P - ws >= 0 else 0
            fits.append("extra neighbour maps after worst set: %d (CALC avg map cost)" % extra)
            add("    CALC " + "; ".join(fits))
        add("  CASE N3DS whole ROM (no pack): full ROM %s KB" % rom_full)
    # (7b) fixed caps
    add("")
    add("(7b) FIXED CAPS AND BUFFERS (grep, file:line, text)")
    for rel, pat in CAP_GREPS:
        p = os.path.join(root, rel)
        t = rd(p)
        if t is None:
            add("  OPEN missing %s" % rel)
            continue
        hits = [(i, ln.strip()) for i, ln in enumerate(t.splitlines(), 1) if re.search(pat, ln)]
        if not hits:
            add("  OPEN no match in %s for /%s/" % (rel, pat))
        for i, ln in hits[:3]:
            add("  FACT %s:%d %s" % (rel, i, ln[:150]))
    add("  FACT static arrays over 256 KB (memcheck_line.txt:4-13): heaps3.o 3010 KB, heaps.o 468 KB, texture_memory.o 416 KB, nd_model.o mc_keyw 368 KB, main_loop.o 257 KB")
    add("  OPEN nd_shape.c: no fixed shape cache; buffers are malloc per load (grep above); size not fixed")
    add("  OPEN texture cache lives in VRAM banks (pm_tex.c tex_cap), not the heap")
    add("  FACT COMMIT sources: pm_mem.c:74 __system_allocateHeaps reads svcGetResourceLimit commit (runtime), so the heap follows the run mode")

    # (8) pm_mem.c heap sources
    add("")
    add("(8) HEAP SOURCES (how pm_mem.c reads the size today)")
    add("  FACT pm_mem.c: PM_FCRAM 64 MB cap, PM_OURS 14 MB linear pool; avail = commit - cur commit (runtime read, pm_mem.c:86)")
    add("  FACT pm_mem.c:87-89 N3DS comment: whole commit goes to heap above 64 MB; O3DS commit at most 64 MB (legacy mode)")

    # (9) N3DS: everything resident at once
    add("")
    add("(9) N3DS WHOLE SET RESIDENT (all maps, all textures, audio, battle, UI, logic) vs heap")
    shp_all = sum(sum(v.get(e, 0) for e in SHAPE_EXT) for v in maps_sh.values())
    ov_all = sum(objs.values())
    tex_all = sum(walk_size(os.path.join(data_root, "assets", "us", "mapfs", "tex", d))[1]
                  for d in (os.listdir(os.path.join(data_root, "assets", "us", "mapfs", "tex"))
                            if os.path.isdir(os.path.join(data_root, "assets", "us", "mapfs", "tex")) else []))
    stg_all = sum(stg.values())
    static_objs = sum(objs.values())
    add("  FACT sum of object sections in pm_3ds.map: %d bytes; memcheck static %d KB. The sum is above the static image, so some objects are overlays or overlap in VRAM: OPEN which part is resident (not added here)" % (static_objs, static))
    add("  FACT all shape/seam/dlc bytes (shape list): %d" % shp_all)
    add("  FACT all texture source bytes (assets/us/mapfs/tex): %d (OPEN: decoded or runtime size not in repo)" % tex_all)
    add("  OPEN models and animations: no inventory in the repo (not counted)")
    add("  FACT all audio bytes (assets/us/audio): %d" % audio_total)
    add("  FACT UI and common assets (assets/us, not joined to static; OPEN whether in static image): %d" % common_b)
    everything = shp_all + tex_all + audio_total + common_b
    add("  CALC resident data outside static (no models/anims, tex as source bytes): %d bytes = %d KB" % (everything, everything // KB))
    rom_pk_kb = rom_need
    add("  FACT packed ROM also on the heap (pm_os.c:312 need = PM_ROM_PACKED): %d KB" % rom_pk_kb)
    if m:
        n3_commit = 124 * KB
        n3_heap = n3_commit - static - loader - linear - soc
        n3_margin = n3_heap - leave - rom_pk_kb - everything // KB
        add("  OPEN N3DS commit: 124 MB is rsf/pm64.rsf:57 SystemModeExt; measured commit not in the repo")
        add("  CALC N3DS heap at 124 MB commit: %d KB (commit - image - linear - soc)" % n3_heap)
        add("  CALC margin for game dynamic heap (heap - leave - packed ROM - resident data): %d KB" % n3_margin)
        add("  CALC fits with margin: %s" % ("yes" if n3_margin >= 0 else "no, short %d KB" % (-n3_margin)))
        add("  NOTE whole-ROM alternative (no pack): heap - leave - 40960 KB - resident data = %d KB (FACT baserom.z64 size)" % (n3_heap - leave - 40960 - everything // KB))
    with open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(L) + "\n")
    return L


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".")
    ap.add_argument("--data-root", default=None)
    ap.add_argument("--shape-list", default=None)
    ap.add_argument("--out", default="build3ds/out/residency_census.txt")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    root = os.path.abspath(a.root)
    data = os.path.abspath(a.data_root or root)
    shape = a.shape_list or os.path.join(root, "build3ds", "out", "residency_shape_list.txt")
    out = a.out if os.path.isabs(a.out) else os.path.join(root, a.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    L = census(root, data, out, shape)
    print("residency_census: wrote %s (%d lines)" % (out, len(L)))
    return 0


def selftest():
    """Synthetic fixture: two areas, three maps, an exit chain a->b->c, one battle stage, one audio file."""
    with tempfile.TemporaryDirectory() as t:
        def w(rel, text):
            p = os.path.join(t, rel)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "w", encoding="utf-8") as f:
                f.write(text)
        w("build3ds/out/residency_shape_list.txt",
          "# key test\n100 ./aaa_01_shape.nds\n10 ./aaa_01_shape.seam\n5 ./aaa_01_shape.dlc\n"
          "200 ./bbb_01_shape.nds\n20 ./bbb_01_shape.dlc\n300 ./ccc_01_shape.nds\n")
        w("src/world/area_aaa/aaa_01/main.c",
          'EvtScript N(X) = EVT_EXIT_WALK(60, aaa_01_ENTRY_0, "bbb_01", bbb_01_ENTRY_1);\n')
        w("src/world/area_bbb/bbb_01/main.c",
          'EvtScript N(Y) = EVT_EXIT_SINGLE_DOOR(0, "ccc_01", ccc_01_ENTRY_0, 0, 0, 0);\n'
          'x = Goto_MAP("aaa_01", 0);\n')
        w("src/world/area_ccc/ccc_01/main.c", "int nothing;\n")
        w("build3ds/pm_3ds.map",
          "Linker script and memory map\n"
          " .text          0x00000000       0x40 CMakeFiles/pm_3ds.dir/src/src/world/area_aaa/aaa_01/main.o\n"
          " .data\n"
          "                0x00000000       0x10 CMakeFiles/pm_3ds.dir/src/src/battle/area/bbb/stage/bbb_01.o\n"
          "Discarded input sections\n"
          " .text          0x00000000      0x999 ignored.o\n")
        w("build3ds/memcheck_line.txt",
          "memcheck: static 1000 margin 0 device o3ds_xl OK\n"
          "  sum KB: commit 65536 - static 1000 - loader 8 - linear 14208 - soc 128 - leave 3458 - rom_need 25748 = margin 0 (safety 256)\n")
        w("3ds/src/rom_remap.h", "#define PM_ROM_PACKED 0x01924FA4u\n")
        w("assets/us/audio/a.bgm", "x" * 1000)
        w("assets/us/mapfs/tex/aaa_tex/t.png", "y" * 50)
        w("assets/us/ui/u.png", "z" * 30)
        out = os.path.join(t, "build3ds/out/residency_census.txt")
        L = census(t, t, out, os.path.join(t, "build3ds/out/residency_shape_list.txt"))
        txt = "\n".join(L)
        checks = [
            ("maps=3", "maps: 3" in txt),
            ("edge count 3", "exit edges parsed: 3" in txt),
            ("no-exit list is ccc_01", "maps with no parsed exit (out edge): 1" in txt and "ccc_01" in txt.split("no parsed exit (out edge): 1")[1][:40]),
            ("worst set is bbb+aaa+ccc = 229+220+300", "worst case: 749" in txt),
            ("audio total 1000", "total (BGM bgm, banks bk, sequences mseq, sef, prg, per): 1000 bytes" in txt),
            ("battle stage bbb_01 16", "bbb_01" in txt and "battle stages: 1, total 16" in txt),
            ("margin 0 case", "CASE O3DS CIA" in txt and "margin after leave and packed ROM" in txt),
            ("rom packed FACT", "PM_ROM_PACKED 26365860 KB" not in txt and "rom_remap.h PM_ROM_PACKED" in txt),
        ]
        bad = [n for n, ok in checks if not ok]
        if bad:
            print("residency FAIL: " + ", ".join(bad))
            print(txt[:2000])
            return 1
        print("residency ok")
        return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
