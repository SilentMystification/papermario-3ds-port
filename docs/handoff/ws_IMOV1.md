# ws_IMOV1: copied matrices get an interp leaf, item entities first (user: falling key isk_07, tossed items on their arc)
Row IMOV1. Haiku. Start main. Counter: none of C1..C12. Oracle: INTERP coach (your spawner).
## Cause (FACT, code read, main 57654272d3)
- The walker finds the L matrix by the loaded address: nd_xf_load (3ds/src/nd_mtx_set.c) -> nd_mtx_replace -> pm_interp_find(src) (3ds/src/nd_mtx.c:47-51).
- A leaf key is the guMtxF2L destination (3ds/src/pm_gu.c:39). A struct copy `matrixStack[pos] = m` makes no leaf for matrixStack[pos].
- appendGfx_item_entity: guMtxF2L into the stack local mtxTransform (src/item_entity.c:931), copy (:933), load of the copy (:935). L shows the step value. Same in render_item_entities (:1126-1128).
Order: step 1 + step 2, commit `IMOV1 0`. Step 3, commit `IMOV1 1`. Gate. The gate commit deletes this page.
## Step 1: 3ds/src/pm_interp.c, after pm_interp_record. The unpack equals nd_mtx.c:31-39 elem: a static copy gives L = K bit for bit.
```c
/* IMOV1: dst = *src for an Mtx that the walker loads. The copy records a leaf for dst with the unpacked src. */
void pm_interp_copy(void* dst, const void* src) {
    memcpy(dst, src, sizeof(Mtx));
    if (!recording) return;
    const u32* w = (const u32*)src;
    float mf[4][4];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            const int i = r * 2 + (c >> 1); const unsigned sh = (c & 1) ? 0u : 16u;
            const s16 ip = (s16)((w[i] >> sh) & 0xffffu); const u16 fp = (u16)((w[i + 8] >> sh) & 0xffffu);
            mf[r][c] = (float)(s32)(((u32)(s32)ip << 16) | fp) * (1.f / 65536.f);
        }
    pm_interp_record(mf, dst);
}
```
include/pm_interp_fi.h, after the FI_CLOSE define: `extern void pm_interp_copy(void* dst, const void* src); /* IMOV1: Mtx copy with interp leaf */`
## Step 2: new 3ds/tools/pm_interp_copy_test.c, new 3ds/tests/host.d/icopy.sh (copy of iocc.sh, names icopy, add `-msse2 -mfpmath=sse` to F)
- Stubs: pm_interp_occ_test.c:20-26. pack() = body of pm_gu.c:40-50. unp() = the loop of step 1. A0, A1, ST: 3 different non-trivial matrices.
- Frame 0: pm_interp_start, pm_interp_open(1, 0), src = pack(A0), pm_interp_copy(&d0, &src), stc = pack(ST), pm_interp_copy(&s0, &stc), pm_interp_close, pm_interp_lerp(0.5f), pm_interp_stop.
- Frame 1: the same with pack(A1) and other dests d1, s1, then pm_interp_lerp(0.5f). Bit-exact checks, each failure adds 1 to bad: d1 bytes = src bytes;
  pm_interp_find(&d1) = 0.5f * unp(pack(A0)) + 0.5f * unp(pack(A1)) per element; pm_interp_find(&s1) = unp(pack(ST)); pm_interp_find(&d0) = 0. Then pm_interp_stop.
- `--fault` XORs 1 into expected element [0][0] of d1. Print `icopy frames 2 bad <b>`, exit 1 when bad > 0. icopy.sh: seed run first (as iocc.sh:7-9).
## Step 3 edit shape (2 sites). Before (src/item_entity.c:933): `gDisplayContext->matrixStack[gMatrixListPos] = mtxTransform;`
After: `pm_interp_copy(&gDisplayContext->matrixStack[gMatrixListPos], &mtxTransform);` (:1127 the same with sp18)
## Gate (1 build, base runs free, 1 Azahar run)
- `PM_ROW=IMOV1 PM_LANE=IMOV1 sh 3ds/build.sh`. `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh` (timeout 600000): `ND HOST TESTS PASS`, `icopy seed ok`,
  `icopy frames 2 bad 0`. `python3 3ds/tools/c0gate.py <lane elf>`: calls 0 interp 0 state 0.
- `bench.py base spot_mac01_fps60_det --commit $(git merge-base HEAD main)`, `bench.py run spot_mac01_fps60_det --row IMOV1 --why "IMOV1 K shots"`,
  `bench.py cmp spot_mac01_fps60_det --row IMOV1 --commit $(git merge-base HEAD main)`: 12/12 byte-equal (shots show K, the change moves only L).
Fix rules and stop: fix compile errors and mechanical faults of the 2 test files yourself. Any other failed check: SubagentHandback `QUESTION <output path>`. The coach resumes you.
Done: SubagentHandback `GATED IMOV1 <tip>` with the icopy, c0gate and cmp lines. Do not merge.
