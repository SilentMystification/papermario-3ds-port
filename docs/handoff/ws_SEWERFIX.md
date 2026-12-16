Model: Haiku (2 Azahar runs, one copied script, a text compare. No game code edit in part 1).
# SEWERFIX: the item beside Mario changes the sewer picture (tik_01). Part 1 names the state. Part 2 (the fix) follows.
## Facts
- Shot and drec frames are pm_frame_count (pm_gpu.c:2331, :734). The item spawns at game f81 (pm_warp.c:2050, scene frame0 51).
  f90 is the first shot after the spawn. So the diff starts at once (build3ds/wt/SEWERDIM3/build3ds/out/sewerdim_cmp3.txt).
- The item puts in the bridge state nd_ds: alpha compare THRESHOLD (item_entity.c:957), TLUT RGBA16 (:966), cycle, persp,
  detail, lod, filter, convert (:956-965), prim 0,0,0 alpha (sprite_shading.c:431). gfx_init_state resets only geometry,
  texture, rm, cc and dither (background_gfx.c:27-36). A model record copies prim, env, omode, combine from nd_ds
  (nd_msnap_in.c:15-16). The native draw reads them (pm_gpu.c:4309). The leaking state: OPEN. Part 1 names it.
## Part 1 (from 30ad9d6875, SEWERDIM3 tip, which has the sewer scenarios. PM_DEBUG_ADD: bench.py:1016. drec: pm_gpu.c:732-741)
1. `sh 3ds/tools/wt_new.sh SEWERFIX 30ad9d6875`. Build once. Write build3ds/out/drecins.py from the code below (not committed).
2. Self-test, no run: copy a drec.txt from any shot folder to X. Copy X to Y and change one `r` line of block 0.
   `drecins.py X X` prints PASS and `drecins.py X Y` prints FAIL. Else stop and hand back.
3. With PM_ROW=SEWERFIX PM_LANE=SEWERFIX PM_DEBUG_ADD=drec=90 run `python 3ds/tools/bench.py run sewer_noitem_det --row SEWERFIX
   --why "SEWERFIX drec f90 no item"`, then the same for sewer_item_det. Copy the drec.txt of each shot folder to
   build3ds/out/sf_noitem_drec.txt and build3ds/out/sf_item_drec.txt. Run drecins.py on the two > build3ds/out/sf_diag.txt.
```python
import sys, difflib
def blocks(p):  # one string per draw block, the seq left out (the item shifts it)
    out, cur = [], None
    for ln in open(p):
        ln = ln.rstrip("\n")
        if ln.startswith("draw "): f = ln.split(); cur = ["draw kind %s n %s" % (f[3], f[5])]
        elif ln == "end" and cur is not None: out.append("\n".join(cur)); cur = None
        elif cur is not None: cur.append(ln)
    return out
a, b = blocks(sys.argv[1]), blocks(sys.argv[2]); bad = 0
for op, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
    print("%s base %d-%d row %d-%d" % (op, i1, i2, j1, j2))
    if op == "equal": continue
    bad += op != "insert"
    for k in range(min(max(i2 - i1, j2 - j1), 2)):
        x = a[i1 + k].split("\n") if i1 + k < i2 else []; y = b[j1 + k].split("\n") if j1 + k < j2 else []
        print("\n".join(difflib.unified_diff(x, y, "base %d" % (i1 + k), "row %d" % (j1 + k), n=0, lineterm="")))
print("drecins %s base %d row %d bad %d" % ("FAIL" if bad else "PASS", len(a), len(b), bad)); sys.exit(1 if bad else 0)
```
## Stop and hand back (part 1): commit hash, self-test result, the last line and the first 60 lines of sf_diag.txt. Then the
oracle writes part 2. A = FAIL (a replace op: the item changes a world draw, the diff names the registers). B = PASS (inserts only).
## Gate of part 2 (1 build, 2 runs. Budget: 4 of 8 starts. Counter: none, a fault fix)
- `bench.py cmp sewer_noitem_det --row SEWERFIX --commit $(git merge-base HEAD main)`: 30 of 30 equal (no drec switch).
- sewer_item_det with PM_DEBUG_ADD=drec=90: drecins.py on sf_noitem_drec.txt and the new drec.txt prints PASS: the item adds
  blocks only, every world block stays byte-equal. Shots f90-f290 are no gate. Seeded fault: part 1 sf_item_drec.txt gives FAIL.
