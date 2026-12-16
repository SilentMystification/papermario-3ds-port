Model: none (no coder). The FLICKER2 capture is void (a tool fault). The cause stays OPEN.
# FLICKER3: why the FLICKER2 ndmcheck capture shows nothing
## Tool fault (code read, FACT)
- Output: nok_02 `recs 19211 eq 0 diff 9628 nodraw 9583`, tik `recs 3632 eq 0 diff 3025 nodraw 607`, `ndmcheck fields nraw 9628` and
  `nraw 3025` only. Log line #30: `ndmcheck nraw rec ... nat 1 used 0 walk 0 ... dlc calls 0`.
- nd_recs.c:254-262: with ndmcheck on, rec_miss calls only pm_gpu_ndm_begin (pm_gpu.c:4301, model_draw with emit 0: build, no draw).
  The `else if` draw path is skipped. No walker geometry exists for a model record any more (nd_recs.c has no geometry walk).
- So between ndm_begin and ndm_end (nd_recs.c:271) nothing draws. ndm_cmp (pm_gpu.c:1900, called from the native raw draw) never runs.
  ndm_rec_cmp stays 0. pm_gpu.c:4592-4596 counts every record with built draws as `nraw` diff, the rest as nodraw (:4608). No `ndmcheck diff`
  line can print (NDM_CMP is only in ndm_cmp). The models are not drawn at all in this mode.
- The switch ndmcheck compares the native path with a walker path that the code no longer has. It cannot be fixed by a small edit.
  Do not use it as a gate. The FLICKER2 benches flk_nok02_ndm and flk_tik_btl_ndm cannot pass: do not merge branch FLICKER2.
- negpan printed nothing. nd_tex_set.c:492 prints only for a negative tile start that reaches tex_win_s25 (an inverted window,
  nd_tex_set.c:115, nd_rec.c:702). In ndmcheck mode the models do not draw, so this is no evidence either.
## Cause (OPEN)
- nok_02 panner: U toggles 0 / 0x4000 every 12 frames (SetTexPanner TEX_PANNER_0 on 10 models, nok_02 main.c:41-50, GUESS for the step values): 16 texels, positive, no 12-bit wrap. Two cache keys
  (the panner words rec[18..21] are in key A, pm_gpu.c nd_mkey_a). No code fault is named.
- tik misu panner V -500 per frame unbounded (GUESS, from the FLICKER2 page): the 12-bit window passes 0x800 and wraps. The inverted window goes through tex_win_s25.
  Both forms map to the same texels for a masked tile (period divides 1024 texels). No code fault is named.
- A related fact from FIREFX5: a model that model_draw refuses is not drawn (nd_recs.c:254-271). A refusal in some frames only would
  flicker. In the FLICKER2 runs `why` counts were 0 (ndm mode builds with emit 0), so this is not shown for these scenes.
## Decision for the user (default: park FLICKER)
- The user names the exact model that flickers and how often (every frame, every 12 frames, once per seconds). With that the oracle can
  match a code path. Without it, no fix can be named from the code alone, and a capture is a diagnosis run (not allowed).
