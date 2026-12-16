Model: Haiku (exact edits below, one host test).
# FIREFX5: the kkj_27 candle flame model is refused and then not drawn at all
Start: main. Branch FIREFX5. PM_ROW=FIREFX5 PM_LANE=FIREFX5. Counters: none. Branch FIREFX3 is stale (probes only): the orchestrator deletes it.
Cause (code read, FACT):
- The candle custom gfx is the typed unit list ndnu_kkj_27_setup_gfx_candle_lights (nd_gfx_tab.c:75012), recorded by nd_rec_list (nd_rec.c:928).
  Its units: MISC nop, TEXTURE 0x2a000001, 7 x OMH, PRIM, ENV, COMB 0x2d10e5e0/0x230b1d52, OML 0x21001d03/0x0c184b50, GEOM 0x22fdffff, GEOM 0x22ffffff.
- nd_model.c:268-279 nd_r11_op returns 0 for ND_FS_TEXTURE (0x2a) and ND_FS_GEOM (0x22) (`default: return 0`).
  So nd_r11_ok fails and nd_model_state_in sets why 3 (nd_model.c:344-346). pm_gpu_model_native returns -1 (pm_gpu.c:4466-4471).
- nd_recs.c:254-271: after a refusal there is no geometry walk. The record draws nothing. This is the missing flame.
- nd_model.c:271 keeps only 4 OMH/OML ops (`*nmo < 4u`) and drops the rest without a refusal. The candle has 7 OMH + 1 OML.
- The walker already ran the pre range before the draw (nd_recs.c:70). The native draw reads the texture scale and the geometry from the
  walker (pm_gpu.c:4265 geom_base = sw_geo, pm_gbi_sticky). A GEOM op of the pre list goes into the composed mode list after the
  mode list ops (nd_recs.c:243-250), the walker order.
- The FIREFX4 host error (583 rgb, 1110 alpha cells) is the 9-bit wrap: pm_comb.c:151-168 clamps (A-B)*C+1 at 1. It makes the flame
  a little more opaque. It does not hide it. Out of this row.
Edits (exact):
1. nd_model.c:270-271
   before: `    case ND_FS_OMH: case ND_FS_OML: /* HC4b: ... */` and `        if (*nmo < 4u) { mo[2 * *nmo] = w0; mo[2 * *nmo + 1] = w1; (*nmo)++; } return 1;`
   after:  `    case ND_FS_OMH: case ND_FS_OML: case ND_FS_GEOM: /* HC4b: ...; FIREFX5: a pre list GEOM op goes into the composed list too */`
           `        if (*nmo >= 12u) return 0; mo[2 * *nmo] = w0; mo[2 * *nmo + 1] = w1; (*nmo)++; return 1;`
2. nd_model.c after :272 (the PRIM line) add: `    case ND_FS_TEXTURE: return 1; /* FIREFX5: the walker ran it (nd_recs.c:70); the draw reads ND_TSS */`
3. nd_model.c:321 `mo[8]` -> `mo[24]`. nd_recs.c:231 `uint32_t mo[8];` -> `uint32_t mo[24];`. nd_recs.c:230 `mcomp[2 * 24]` -> `mcomp[2 * 32]`
   (16 mode ops + shroud + 12 + END = 30 pairs).
Host test 3ds/tests/host.d/firefx5.sh with 3ds/tools/nd_r11_test.c. Copy FL and LIBS from 3ds/tests/host.d/geounit.sh:4-7.
- Build a range: `{ NDC_HDR(NDC_NAPI, 14, 0), (uint32_t)(uintptr_t)nd_call_run, <the 14 unit pairs of nd_gfx_tab.c:75012 after the first pair>, NDC_HDR(NDC_END, 0, 0), 0 }`.
- Call nd_r11_state((uint32_t)(uintptr_t)range, &nr, cw, &hcb, mo, &nmo) with mo[24].
- Expect: return 1, nmo 10, hcb 1, cw[1] 0x230b1d52, mo[16] 0x22fdffff, mo[18] 0x22ffffff. Print `firefx5 r11 ok nmo 10`.
- Seeded fault: `sed '/FIREFX5: the walker ran it/d' 3ds/src/nd_model.c > /tmp/nd_model_f5.c`, link that copy: return must be 0, else print
  "firefx5 seeded fault not seen" and exit 1.
Gate (exact, 1 build, 1 Azahar run): build, nd_host PASS, c0gate.
- `bench.py cmp spot_mac01_det --row FIREFX5 --commit $(git merge-base HEAD main)`: byte-equal (GUESS: no mac_01 pre list has TEXTURE or GEOM).
  A DIFF: stop and hand back the cmp path (a model that was invisible now draws).
May edit: nd_model.c (nd_r11_op, nd_r11_ok), nd_recs.c:230-231, the two new test files.
Stop: commit "FIREFX5: custom gfx pre lists with TEXTURE and GEOM draw natively". Hand back: SubagentHandback with the commit hash,
the host line, the cmp line. The user checks the kkj_27 candles on the console (verify_list).
