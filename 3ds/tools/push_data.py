#!/usr/bin/env python3
"""push_data.py <ip> [--rom PATH] [--only ITEM] [--out DIR] [--devlink CMD]

ASSETS10: push the unpacked data folder of the PC to the console (sdmc:/3ds/PaperMario/data/) when it is stale or missing.

1. PC data folder (build3ds/out/data/, never committed): the item folders from the ROM and data/manifest.txt
   (rom <header FNV>, item <n> <format> per produced item). Items: pm_assetfmt.h PM_ASSET_*. Only the item folders this tool
   makes are listed. Today that is shape (nd_shape_conv, the build.sh:160 flags). Other items have no PC generator yet.
2. Console manifest: `devlink.py <ip> files get @/data/manifest.txt`. A refused get means no manifest (every item stale).
   A devlink exit 2 (no dev server) stops the run.
3. Stale test: 3ds/tools/pm_assetfmt_redo.c (the S7 rule of pm_assetfmt.h, the same C code as the game), run on the console manifest
   with the PC ROM FNV. Items with redo 1 are stale.
4. `files put` of each stale item folder into data/<item>/ (--dest), one line per item. Current items are skipped.
   The manifest goes last (only when an item was pushed or the console manifest text differs).
Exit 0 when every put is done, 1 on a put failure (the manifest is then not sent), 2 on a usage or PC-side error.
Output: one line per item (pushed | current | not produced), then one summary line.
"""
import argparse, filecmp, glob, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
sys.path.insert(0, HERE)
import rom_pack  # noqa: E402  (fnv1a, read_constants)

# pm_assetfmt.h PM_ASSET_* order and names (the item folder name on the console is the name)
ITEM_NAMES = ["shape", "arr", "texkey", "gfxtab", "ntab", "imgfx", "pso"]
CONSOLE_DATA = "data"
REMOTE_MANIFEST = "@/data/manifest.txt"  # files get: the app's read-only root (sdmc:/3ds/PaperMario)

# build.sh:160 flags for the host shape converter (the ARM result must match these bytes)
SHAPE_CFLAGS = ["-m32", "-O2", "-Wall", "-msse2", "-mfpmath=sse", "-ffp-contract=off", "-DF3DEX_GBI_2", "-D_LANGUAGE_C",
                "-DTARGET_3DS", "-DVERSION_US", "-D_MIPS_SZLONG=32"]


def run(cmd, **kw):
    return subprocess.run(cmd, **kw)


def rom_fnv(rom):
    """The ROM header FNV: the first ROM_HEAD_BYTES bytes (pm_os.c), the same hash the game checks."""
    head_bytes = rom_pack.read_constants(ROOT)[3]
    with open(rom, "rb") as f:
        return rom_pack.fnv1a(f.read(head_bytes))


def gen_shape(rom, out_dir, tools_dir):
    """Item shape: nd_shape_conv on the ROM. Returns the file count, or raises RuntimeError."""
    base = os.path.join(tools_dir, "asset_base")
    os.makedirs(os.path.join(base, "ver", "us"), exist_ok=True)
    staged = os.path.join(base, "ver", "us", "baserom.z64")
    if os.path.lexists(staged):
        os.remove(staged)
    try:
        os.symlink(os.path.abspath(rom), staged)
    except OSError:
        shutil.copyfile(rom, staged)
    exe = os.path.join(tools_dir, "nd_shape_conv")
    srcs = [os.path.join(ROOT, "3ds", "tools", "nd_shape_conv.c"), os.path.join(ROOT, "3ds", "src", "nd_seam.c"),
            os.path.join(ROOT, "3ds", "src", "nd_dlc.c")]
    inc = ["-I", os.path.join(ROOT, "include"), "-I", os.path.join(ROOT, "3ds", "include"),
           "-I", os.path.join(ROOT, "3ds", "stub_include")]
    r = run(["gcc"] + SHAPE_CFLAGS + inc + ["-o", exe] + srcs, cwd=ROOT)
    if r.returncode != 0:
        raise RuntimeError("gcc of nd_shape_conv failed (exit %d)" % r.returncode)
    os.makedirs(out_dir, exist_ok=True)
    r = run([exe, base, out_dir], cwd=ROOT)
    if r.returncode != 0:
        raise RuntimeError("nd_shape_conv failed (exit %d)" % r.returncode)
    return len([f for f in os.listdir(out_dir) if os.path.isfile(os.path.join(out_dir, f))])


GENERATORS = {"shape": gen_shape}


def make_pc_data(rom, out):
    """Writes out/<item>/ and out/manifest.txt. Returns (rom fnv, {item index: format}) of the items made."""
    tools = os.path.join(out, "_tools")
    os.makedirs(tools, exist_ok=True)
    fnv = rom_fnv(rom)
    made = {}
    for idx, name in enumerate(ITEM_NAMES):
        gen = GENERATORS.get(name)
        if gen is None:
            continue
        folder = os.path.join(out, name)
        if os.path.isdir(folder):
            shutil.rmtree(folder)
        n = gen(rom, folder, tools)
        print("made %s: %d files" % (name, n))
        made[idx] = 1
    lines = ["rom 0x%08x" % fnv] + ["item %d %d" % (i, f) for i, f in sorted(made.items())]
    with open(os.path.join(out, "manifest.txt"), "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    return fnv, made


def load_pc_data(out):
    """Reads out/manifest.txt (rom line and item lines) of an earlier make_pc_data run. Returns (fnv, {item: 1})."""
    fnv, made = None, {}
    with open(os.path.join(out, "manifest.txt")) as f:
        for line in f:
            p = line.split()
            if len(p) == 2 and p[0] == "rom":
                fnv = int(p[1], 16)
            elif len(p) == 3 and p[0] == "item":
                made[int(p[1])] = 1
    if fnv is None:
        raise RuntimeError("no rom line in %s" % os.path.join(out, "manifest.txt"))
    return fnv, made


def devlink(ip, devlink_cmd, args):
    return run(devlink_cmd + [ip] + args)


def console_manifest(ip, devlink_cmd, path):
    """Gets the console manifest into path. Returns True when it exists; exit 2 (no dev server) raises."""
    r = devlink(ip, devlink_cmd, ["files", "get", REMOTE_MANIFEST, "-o", path])
    if r.returncode == 2:
        raise RuntimeError("no dev server on %s (devlink exit 2)" % ip)
    if r.returncode != 0 or not os.path.isfile(path):
        if os.path.isfile(path):
            os.remove(path)
        return False
    return True


def redo_items(manifest_path, fnv):
    """The S7 rule (pm_assetfmt.h) through pm_assetfmt_redo. Returns {item index: 1 or 0}."""
    exe = os.path.join(ROOT, "build3ds", "out", "pm_assetfmt_redo")
    if not os.path.isfile(exe):
        os.makedirs(os.path.dirname(exe), exist_ok=True)
        r = run(["gcc", "-Wall", "-Wextra", "-Werror", "-I", os.path.join(ROOT, "3ds", "include"), "-o", exe,
                 os.path.join(HERE, "pm_assetfmt_redo.c")])
        if r.returncode != 0:
            raise RuntimeError("gcc of pm_assetfmt_redo failed")
    r = run([exe, manifest_path or "-", "%08x" % fnv], capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError("pm_assetfmt_redo failed (exit %d)" % r.returncode)
    res = {}
    for line in r.stdout.splitlines():
        p = line.split()
        if len(p) == 4 and p[0] == "item":
            res[int(p[1])] = int(p[3])
    return res


def put_item(ip, devlink_cmd, folder, dest):
    files = sorted(glob.glob(os.path.join(folder, "*")))
    files = [f for f in files if os.path.isfile(f)]
    total = 0
    for f in files:
        total += os.path.getsize(f)
        r = devlink(ip, devlink_cmd, ["files", "put", f, "--dest", dest])
        if r.returncode != 0:
            return False, len(files), total
    return True, len(files), total


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ip")
    ap.add_argument("--rom", default=os.path.join(ROOT, "ver", "us", "baserom.z64"))
    ap.add_argument("--only", default=None, help="push only this item (shape, ...)")
    ap.add_argument("--out", default=os.path.join(ROOT, "build3ds", "out", "data"))
    ap.add_argument("--no-make", action="store_true", help="use the item folders and manifest.txt already in --out (host test)")
    ap.add_argument("--devlink", default=sys.executable + " " + os.path.join(HERE, "devlink.py"),
                    help="the devlink command (a test stub)")
    a = ap.parse_args(argv)
    devlink_cmd = a.devlink.split()
    if a.only is not None and a.only not in ITEM_NAMES:
        print("push_data: unknown item %s" % a.only)
        return 2
    if not a.no_make and not os.path.isfile(a.rom):
        print("push_data: ROM not found: %s" % a.rom)
        return 2
    try:
        if a.no_make:
            fnv, made = load_pc_data(a.out)
        else:
            fnv, made = make_pc_data(a.rom, a.out)
        mpath = os.path.join(a.out, "console_manifest.txt")
        have = console_manifest(a.ip, devlink_cmd, mpath)
        redo = redo_items(mpath if have else None, fnv)
    except RuntimeError as e:
        print("push_data: %s" % e)
        return 2
    pushed, current, failed = [], [], False
    for idx, name in enumerate(ITEM_NAMES):
        if a.only is not None and name != a.only:
            continue
        if idx not in made:
            print("not produced %s" % name)
            continue
        if not redo.get(idx, 1):
            print("current %s" % name)
            current.append(name)
            continue
        ok, n, nbytes = put_item(a.ip, devlink_cmd, os.path.join(a.out, name), "%s/%s" % (CONSOLE_DATA, name))
        if not ok:
            print("failed %s (put exit nonzero)" % name)
            failed = True
            break
        print("pushed %s (%d files, %d bytes)" % (name, n, nbytes))
        pushed.append(name)
    if failed:
        print("push_data: 1 failed, manifest not sent: pushed %d, current %d" % (len(pushed), len(current)))
        return 1
    # the manifest goes last, only when something changed on the console
    same = have and filecmp.cmp(mpath, os.path.join(a.out, "manifest.txt"), shallow=False)
    if a.only is None and (pushed or not same):
        ok = devlink(a.ip, devlink_cmd, ["files", "put", os.path.join(a.out, "manifest.txt"), "--dest", CONSOLE_DATA]).returncode == 0
        print("manifest %s" % ("pushed" if ok else "failed"))
        if not ok:
            print("push_data: manifest put failed: pushed %d, current %d" % (len(pushed), len(current)))
            return 1
    else:
        print("manifest current")
    print("push_data: pushed %d, current %d" % (len(pushed), len(current)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
