# ws_ORDER4: remaining walker reads (tile origin nd_bo, applied-snap path)

STATUS: decided. Option B for nd_bo and option Y for the applied path (orchestrator, round 1). Page kept until a restart condition holds.

## Decisions
- Item 1, nd_bo (tile origin): option B. The record has td.x0, not the texture-cache offset (ox, oy, gox, goy, ggx, ggy, m1.x0 at nd_tex_set.c:133-158, 379-397, 476-478). The origin needs draw-time cache state. Record is not extended. The model path reads the walker (nd_msnap.c gvc, tile_x0..tile_fy).
- Item 2, applied path (nd_apw_gvc, nd_snap.c:147): option Y. NdSnapChk (nd_snap.h) has no lt, lt_n, lk, vp or plan words. The walker reads stay.
- Restart condition: the console recleak counts (PMDL("recleak"), nd_msnap.c) show diff > 0 for a field. Then add that field to the record (NdMSnap or NdSnapChk) and make the reader use it. A field with a zero count stays a walker read.

## Counter (PMDL("recleak"))
- Log lines `recleak f<frame> n <calls> diff <calls with a differing field> | lt ltn lk vp m5 plan vtx bo <per-field counts>` per 300 frames. Model path: record against walker. bo: drift of nd_bo since the last model draw.
- Log lines `apwleak f<frame> ...` per 300 frames. Applied path: drift of each walker field since the last applied draw (nd_msnap_apwleak, called from nd_apw_gvc).
- Console run: CONSOLEQ with PMDL("recleak"). The orchestrator reads the counts.

## Per-read table (file:line)
Model path, nd_msnap_gvc (nd_msnap.c, ORDER3 body):
- w0, w1, env, oml, primz, use_t1, fogf, tex_on, comb5, plan_active, plan_vtx, plan_vtxname, vp[0..3], shs, sht, lt, lt_n, lk: RECORD (ms_cur).
- dual_on: RECORD (d_dual, nd_msnap_in.c:15, STATELEAK E4).
- tile_x0, tile_y0, tile_fx, tile_fy: LEAK, nd_msnap.c gvc line `c->tile_x0 = nd_bo.x0`. Written at nd_tex_set.c:124-478 and nd_direct.c:108-111. Option B.

Applied path, nd_apw_gvc (nd_snap.c:147):
- comb5, plan_active, plan_vtx, plan_vtxname, vp[0..3], tile_x0..tile_fy, lt, lt_n, lk, shs, sht: LEAK (walker). Option Y.
- dual_on, w0, w1, env, oml, primz, use_t1, fogf, tex_on: RECORD (nd_ap, applied snap).

Other walker reads of nd_bo, not in the page list:
- nd_comb.c:200-201 (combine key words nd_bo.x0, y0, fx, fy): LEAK (draw-time walker), applied path.
- nd_comb.c:280-281, 333-334 (uv with nd_bo): LEAK.
- nd_rect.c:192-193, 262-263 (rect clamp and uv with nd_bo): LEAK. Set at nd_rect.c:160 (cur = -1).
- nd_direct.c:129-130, 188-189 (uv with nd_bo): OPEN. Set at nd_direct.c:108-111 in the same file. Draw-local only if the same call sets it first. Not checked in this round.
- gv_params_calc (nd_geom.c:97): LEAK, reads nd_bo through nd_apw_gvc. Also reads nd_ap->in.dual_on (applied: RECORD).
- sprite (pm_gpu.c:5059-5071): nd_apw(NDAPW_*) words are RECORD (applied snap). c.r_mix = gs.r_mix, c.r_replace = r_replace, c.cconst = cconst, c.mixcol = r_mixcol are LEAK (walker). c.rgb_scale: E7, own gv.boost (draw-local).

## STATELEAK E1-E7 (commit 4faff556c5), moved values and consumers
- E1 pm_gpu.c:4364-4366 (model record): r_mix, mixcol (nd_snap_mix of the record's words), zmark (nd_zmark_own), r_replace = 0, cconst = 0. Consumers: nd_model.c:408 (k.r_replace), nd_model.c:412 (ti cconst), nd_model.c:463 (w[18], w[19]). All read the record. RECORD.
- E2 nd_geom.c nd_zmark_own: the zmark rule on record words. Consumer pm_gpu.c:4366 (model path). RECORD. Walker zmark (gs.r_zmark, pm_gpu.c:4147-4156, read at 629, 1863, 1883, 1937, 4063-4102) is the sprite and batch path, not a moved value.
- E3 nd_model.c:412: leg 4 constant from co.cc_on, co.cc. RECORD.
- E4 nd_msnap_in.c:15 d_dual; read by nd_msnap_gvc dual_on (RECORD). nd_geom.c:97 reads nd_ap->in.dual_on (applied, RECORD).
- E5 background.c (nd_sky_ds_get, nd_ds.c): sky saves fog, blend, prim, env after nd_uq_sync in the same function. DRAW-LOCAL.
- E6 nd_snap.c skip path: pm_gpu_set_mix(nd_ap->mixk, nd_ap->mixc). Applied snap. RECORD.
- E7 pm_gpu.c:5066 c.rgb_scale: own gv.boost. DRAW-LOCAL.

Cheap leak with a record value: none found. The sprite cconst, r_mix, r_replace, mixcol reads (pm_gpu.c:5070-5071) have no record word. No fix made. Host tests: no seeded fault added (no fix).

## Verification
- Host: PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh, PASS (see the commit).
- Build: rc 0.
- memcheck: static 21868, margin 118 KB on o3ds_xl OVER. Known warning, same as main.
- No Azahar run. No console run done here.
