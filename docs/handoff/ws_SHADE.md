# ws_SHADE: shaded sprites (Mario, partner) vanish or garble (user: isk_04 and kkj_11 in the attract loop)

## Cause (FACT, code and Azahar census of demo scenes 2 and 13)
- Census: tex_shaded0 (3ds/src/nd_tex_set.c:455) failed its test on every call (`ok 0`, `cond` = `m1`), so load_shaded_sprite and
  shade_mean never ran (`smean 0`). pm_gpu.c:4838 then multiplies each shaded sprite by dual_f = 0,0,0 (`dmin 0,0,0 dmax 0,0,0`).
- Commit 2d249aa1fd (NWS4B 1) changed the test from the walker combine (`nd_ws.tst1.comb_a/comb_c`) to `nd_ap->in.tst[0]/[2]`, the
  applied snap. At SetTileSize 0 the applied snap is not the one of this sprite (it is from an earlier draw). Core 0 no longer
  writes the walker comb fields; core 1 (nd_ds.c:215) evaluates the same test with its own state and sets dual_on.
- shade_mean (nd_tex_set.c, cc_cycle1 in nd_comb.c:102-125) reads nd_ap->in.tst, prim and env too, so a fix of the test alone is
  not enough: the shade colour needs the combine and colours of this sprite.

## Goal
At SetTileSize 0 of a shaded sprite, the test and shade_mean use the combine and colours of that sprite (for example: core 1 puts
the decision and the needed words into the record, or arms the snap before the tile size op). Choose the smallest change.

## Start and gates
`sh 3ds/tools/wt_new.sh SHADE`. PM_ROW=SHADE PM_LANE=SHADE. Add a host test for the decision if the code allows. Build, host tests,
c0gate. Then the hidden Azahar runner: `PM_ROW=SHADE sh 3ds/run_azahar.sh -x build3ds/lane-SHADE/pm_3ds.3dsx -d "warp=kmr_03:0
story=ch0_toad_town demoscene=2 shadecen loglevel=debug" -u "seamfix map tik_03_shape" -t 45 -o build3ds/out/run_isk04.log`, and the
same with demoscene=13 and until `seamfix map arn_08_shape`. Pass: `ok` above 0, `cond` 0 for shaded draws, `dmax` above 0,0,0.
This PC has no `python` command: put a python -> python3 link on PATH.

## Done
One commit with the fix and the deletion of this page. Do not merge. Hand back the hash and the census sums.
