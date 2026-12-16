# ws_FLICKER2 (Haiku): capture the native-against-walker draw compare at the three flicker sites
Worktree build3ds/wt/FLICKER2 from main, branch FLICKER2. PM_ROW=FLICKER2 PM_LANE=FLICKER2. Counters C1..C12: none.
Status: cause OPEN. The code read gives the facts below but no single path. This row makes 2 runs with the existing compare tool
(ndmcheck, pm_gpu.c:4101, :4585-4587, :4613-4640 NDM_CMP lines) and the negative-start log (negpan, nd_tex_set.c:494). You do not fix.
Code facts (FACT):
- nok_02 main.c:39-60: panner 0 on o312, o454-o462, o314 toggles U between 0 and 0x4000 every 12 frames. model.c:1448 shifts by 8:
  0x40 in 10.2 units = 16 texels. The tile size words go into the record (model.c:1455-1467, NDTX_TSZ, 12-bit fields nd_nr.h:18).
- pmRecVer is written only (include/model.h:67, PM_REC_BUMP). No reader. EnableModel without a bump is not a cause.
- Electro Blooper = BTL_TIK2_FORMATION_01 (tik2/area.c:29), stage tik_01 = BTL_TIK2_STAGE_00 (tik2/area.c:35).
  Its preBattle pans MODEL_misu V by -500 per frame without a bound (area_tik/tik_01.inc.c:27-31, TexturePanner.inc.c:8-22).
- The nok_02 push cube (entity.c:23) draws through the entity path, not a model record. Run 1 holds it in view only if the start
  position shows it (OPEN). The cube is out of this row's gate.
- A tile window with lrs < uls goes through tex_win_s25 (nd_tex_set.c:476-497). A window with lrs >= uls and uls >= 0x800 does not.
## Order
1. Add 2 scenarios to 3ds/tools/azt_scenarios.json (this page allows the edit) and 2 benches to 3ds/tools/bench_defs.json, copied from
   spot_mac01_ndmcheck (azt_scenarios.json:8340-8363) with needs_picture false, no `shots`, and these debug lines:
   - flk_nok02_ndm: `warp=nok_02:0 pos=250:0:11 story=ch0_toad_town prof=4 ndmcheck negpan loglevel=debug` (pos FACT: azt_scenarios.json:341).
   - flk_tik_btl_ndm: `warp=tik_01:0 battle=BTL_TIK2_FORMATION_01:BTL_TIK2_STAGE_00 battlef=30 prof=4 ndmcheck negpan loglevel=debug`.
   until `ndmcheck f\\d+ recs`, cap 25, deadline 20. Event: regex `ndmcheck f\\d+ recs \\d+ eq [1-9]` (something compared).
   One commit for both scenarios and both benches.
2. Build. `bench.py run flk_nok02_ndm,flk_tik_btl_ndm --row FLICKER2 --why "ndmcheck at the flicker sites"` (2 Azahar runs).
3. From each run log copy into build3ds/out/flicker2_<bench>.txt: every `ndmcheck f` line, every `ndmcheck diff` line, every
   `sbkw dim` line, every `negpan in` line, and the first 20 lines that hold `fallback` or `refused`.
## Gate
- Each run ends on its until line, and its event matches (eq above 0). A run with eq 0 or no until line is a tool fault: hand back the output.
## Stop and hand back
- Commit the scenario and bench edits only. Do not edit game code. Do not delete this page (the fix row deletes it).
- SendMessage the oracle named in your launch prompt (DIAGNOSE): the 2 file paths from step 3 and the commit hash. Then SubagentHandback.
