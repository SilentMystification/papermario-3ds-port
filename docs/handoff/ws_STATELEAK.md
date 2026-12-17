Model: Haiku (8 local edits. The host test copies test 3a of 3ds/tools/nd_model_test.c:90-114 and the link of nmdl0.sh:9).
# STATELEAK: a draw reads state of an earlier unrelated draw. Branch from main. Counter: none of C1..C12 (correctness row).
## Leaks, ranked (FACT: code read on main 869384132a)
1. pm_gpu.c:4319-4320 model fog mix 2 reads gs.r_mix, r_mixcol (last walker nd_render_apply, nd_set.c:73). Dim or fog tint. HIGH.
2. nd_msnap.c:37 model dual_on reads nd_ap->in.dual_on (last walker snap, nd_snap.c:182, :249). It sets gv.boost, so rgb_scale 2 (nd_model_set.c:40). HIGH.
3. nd_model.c:395 and :446 read c->cconst = walker cconst (pm_gpu.c:4312, set at nd_comb.c:229). Leg 4 colour (nd_tmpl.c:244). MED-HIGH.
4. background.c:312-313 (fog, blend) and :320-321 (prim, env) are never restored. Retail's sky sets none of them. Every later record snap without its own word takes them (nd_msnap_in.c:15: prim, prim_lod, fogc, blendc, envc), then model_draw (pm_gpu.c:4312, :4319). MED-HIGH.
5. nd_snap.c:192-194: the render-sync skip signature has no mixc. A walker draw with the same othermode keeps the old mix colour. MED.
6. pm_gpu.c:4310 model zmark reads gs.r_zmark (nd_geom.c:225, cleared only at the next walker sync, nd_set.c:78). Depth. MED.
7. pm_gpu.c:5002 unshaded native sprite reads the walker rgb_scale (nd_geom.c:267, :272, :412, nd_shape.c:442). Its gv (:4996) halves cm/ca on boost (nd_model.c:55). LOW-MED.
8. pm_gpu.c:4311 model r_replace: set and reset around each fill (nd_rect.c:343, :348). No effect today. LOW.
Clean (FACT): sky palette lerp (background.c:257-269), bg_fill (:326-328), sky rect mix by its snap (nd_rect.c:248), sprite mix (pm_gpu.c:5011-5016). No fixed defaults in gfx_init_state: retail reads the value the frame before left. The cache key (pm_gpu.c:4186-4195) is a superset. Do not edit it.
## Edits (in this order, one commit)
E1 pm_gpu.c:4319-4320. Before: `if (nd_snap_mix(...) == 1) { c.r_mix = 1; c.mixcol = mixc; } else { c.r_mix = gs.r_mix == 2 ? 2 : 0; c.mixcol = r_mixcol; }`
   After: `const int mk_ = nd_snap_mix(ol_, msw[MSW_FOGC], msw[MSW_BLENDC], pm_nofog, &mixc); c.r_mix = mk_; c.mixcol = mk_ ? mixc : 0u;`
   In the same block add: `const uint32_t oh_ = *mode_ok ? (c.base_oh & ~mdl_mode.wh) | mdl_mode.om_h : c.base_oh;`
   and `{ extern int nd_zmark_own(uint32_t ol, uint32_t oh, uint32_t prim, float* zn); c.zmark = nd_zmark_own(ol_, oh_, msw[MSW_PRIM], &c.zn); }`
   Delete line 4310. In 4311 and 4312 write `c.r_replace = 0;` and `c.cconst = 0u;` (E3 makes cconst unread).
E2 nd_geom.c after gv_epoch_enter add: `int nd_zmark_own(uint32_t ol, uint32_t oh, uint32_t prim, float* zn) { const int on = nd_img_role_m(0, ol, oh) == ROLE_DEPTH; *zn = on ? 2.f * depth_of_word(word_5551(prim)) - 1.f : 0.f; return on; } /* STATELEAK: the rule of :225 on the record's words */`
E3 nd_model.c:395: `c->cconst` becomes `co.cc_on ? co.cc : 0u` (dc_legacy sets cc_on for leg 4, nd_decide.c:33-35). Same change in w[19] at :446.
E4 nd_msnap.h:13: `uint32_t d_fogf, d_texon, d_dual, d_pad2;` (size stays a multiple of 8). nd_msnap_in.c:16 add `m->d_dual = (uint32_t)s->dual_on;`.
   nd_msnap.c:37: `c->dual_on = nd_ap->in.dual_on;` becomes `c->dual_on = (int)ms_cur->d_dual;`. Fix the comment.
E5 background.c: before :306 add `const uint32_t svf = nd_ds.fogc, svb = nd_ds.blendc, svp = nd_ds.w.prim, svl = nd_ds.w.prim_lod, sve = nd_ds.w.envc; /* STATELEAK-SV */`
   (add `#include "nd_ds.h"`). After :403 (before the closing brace) add this line:
   `if (bgMix) { nd_nr(ND_FS_W0(ND_FS_FOG, 0u), svf); nd_nr(ND_FS_W0(ND_FS_BLEND, 0u), svb); } if (bgRemap) { nd_nr(ND_FS_W0(ND_FS_PRIM, svl), svp); nd_nr(ND_FS_W0(ND_FS_ENV, 0u), sve); } /* STATELEAK-RS */`
E6 nd_snap.c:194: `if (nd_sr_same(sg)) { pm_gpu_set_mix(nd_ap->mixk, nd_ap->mixc); nd_c0w &= ~2u; return; }` (declare pm_gpu_set_mix as at :198).
E7 pm_gpu.c:5002: `: rgb_scale;` becomes `: (gv.boost ? 2 : 1);` (as nd_model_set.c:40).
## Host test 3ds/tests/host.d/stateleak.sh + 3ds/tools/nd_stateleak_test.c (prints `stateleak ok 4`)
A order: build ctx c as test 3a with a leg 4 combine (G_CC_PRIMITIVE, assert st.k.combine == 4). Run nd_model_state twice, the walker
  value c.cconst 0x11111111 then 0xEEEEEEEE (the two draw orders). memcmp NdDraw and st.k of the two runs: equal.
D text: in pm_gpu.c from `NdMCtx c;` to `nd_model_draw(rec, &c`, comments removed, no match of `gs\.r_mix|r_mixcol|gs\.r_zmark|= r_replace|= cconst`.
B dual: nd_msnap_take on an NdDs with dual_on 1 and 0 gives d_dual 1 and 0. grep nd_msnap.c for `ms_cur->d_dual`: one hit.
C sky: awk the STATELEAK-SV and STATELEAK-RS lines of src/background.c into $N/sv.inc and $N/rs.inc. Set pre values with nd_ds_apply.
  For A in 0, 128, 255 and (bgMix, bgRemap) in (1,0), (0,1): include sv.inc, apply the sky fog/blend/prim/env with A, include rs.inc
  (`#define nd_nr(k, v) nd_ds_apply(&nd_ds, (k), (v))`), nd_msnap_take: fogc, blendc, prim, prim_lod, envc equal the pre values.
Seeds (each must print FAIL): nd_model.c copy with `c->cconst` at :395 (A). nd_msnap.c copy with the old :37 (B). rs.inc without FOG (C). pm_gpu.c copy with old :4310 (D).
## Gate (1 build, 2 Azahar runs)
Build. `sh 3ds/tools/nd_host_test.sh`: all ok, stateleak ok 4. c0gate. Then `bench.py cmp spot_mac01_det --row STATELEAK --commit $(git merge-base HEAD main)`
and `bench.py cmp spot_mac01_fps60_det` the same. Expected: EQUAL (GUESS: mac_01 has no F08 model, no sky tint, no dual boost). A DIFF stops the gate.
May edit to pass: the test file, stateleak.sh, host stubs. Not E1-E7. Stop after the 2 runs or 3 rounds on one cause. Hand-back: commit hash, host line, both cmp lines, the DIFF path if any. Delete this page in the last commit.
