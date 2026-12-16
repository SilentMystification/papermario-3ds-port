Model: Haiku (macros and table edits with exact text; core 1 record side only, no core 0 change).
# INTERP8: a stable leaf key (call site and its occurrence), no node drop on a leaf count change
Worktree build3ds/wt/INTERP8 from main, branch INTERP8. PM_ROW=INTERP8 PM_LANE=INTERP8. Counters C1..C12: none.
## Facts (code read, main 9a69f8370e)
- pm_interp_lerp drops every leaf of a node whose leaf count changed (pm_interp.c:210-211, `ok = ... nleaves == ...`).
  It pairs leaves by (node, idx) (:201, :213, :216), and idx is the record order in the node (:262). One inserted leaf shifts the rest.
- Every leaf comes through pm_interp_record (:255), from guMtxF2L (pm_gu.c:39) or pm_interp_copy (:268-282, IMOV1).
- gu writers: pm_gu.c:17, :81, :121, src/os frustum.c:24, guLookAt.c:58, guOrtho.c:23, guRotate.c:44, lookathil.c:138, lookatref.c:84,
  perspective.c:40, position.c:42, rotateRPY.c:36. Prototypes: include/PR/gu.h:83-151. effect_utils.c:8 takes guMtxF2L as a pointer (no parens: no macro).
## Edit 1: the call site of a leaf (include/PR/gu.h after :151, include/pm_interp_fi.h after :8)
- gu.h: `#if !defined(PM_GU_NO_SITE)` / `extern unsigned pm_interp_site;` / `#ifndef PM_SITE` /
  `#define PM_SITE ((unsigned)__LINE__ * 2654435761u ^ (unsigned)(unsigned long)__FILE__)` / `#endif`, then one line per writer:
  `#define guTranslate(m, ...) (pm_interp_site = PM_SITE, guTranslate(m, __VA_ARGS__))` and the same for guScale, guRotate, guRotateRPY,
  guPosition, guAlign, guOrtho, guFrustum, guPerspective, guLookAt, guLookAtReflect, guLookAtHilite. Special forms:
  `#define guMtxF2L(mf, m) (pm_interp_site = PM_SITE, guMtxF2L(mf, m))`, `#define guMtxIdent(m) (pm_interp_site = PM_SITE, guMtxIdent(m))`. `#endif`.
- pm_interp_fi.h: the same PM_SITE block and `#define pm_interp_copy(d, s) (pm_interp_site = PM_SITE, pm_interp_copy(d, s))` under the guard.
- Put `#define PM_GU_NO_SITE` as line 1 of pm_gu.c, pm_interp.c and the 9 src/os files above (the definitions must not expand).
- If a build error names dead.h:115, add `#undef guMtxF2L` before that line.
## Edit 2: pm_interp.c, the key
- Define `unsigned pm_interp_site;`. Leaf (:23-28): add `unsigned site, socc;`.
- Add a site table in the malloc block (:111-114), 2048 entries of `typedef struct { unsigned node, site, gen, n; } SO;` (32 KB, fps60 only).
  memset it to 0 once after the malloc.
- pm_interp_record (:255-265), after `l->idx = ...`:
  `const unsigned s_ = pm_interp_site; pm_interp_site = 0u; unsigned h_ = (n->id ^ (s_ * 2246822519u)) >> (32 - 11);`
  `for (;; h_ = (h_ + 1u) & 2047u) { SO* e = &sotab[h_]; if (e->gen != frames + 1u) { *e = (SO){ n->id, s_, frames + 1u, 1u }; l->socc = 0u; break; }`
  `  if (e->node == n->id && e->site == s_) { l->socc = e->n++; break; } }` and `l->site = s_;` (nleaf <= 1024 < 2048: a free slot exists).
- pm_interp_lerp: remove the ntab build (:194-199) and the node gate (:208-211). :207 becomes `int j;`. ptab key (:201) and lookup (:213) become
  `hash4(node, site, socc, 1u)`. Compare (:216): `o->node != l->node || o->site != l->site || o->socc != l->socc`.
## Host test: 3ds/tools/pm_interp_key_test.c and 3ds/tests/host.d/interp8.sh (pattern: interp2.sh, the same gcc flags)
- Step 1, node (7,1): site A x 0, site B x 10, site C x 20 (mf[3][0]). Step 2: A x 2, X x 99 (new), B x 12, C x 22. lerp(0.5):
  find(A2)[3][0] = 1, find(B2) = 11, find(C2) = 21, find(X2) = NULL. Set pm_interp_site before each pm_interp_record call.
- Loop case: site L 3 times (x 0, 10, 20 then 2, 12, 22): 1, 11, 21 in order. Print `interp8 ok`.
- `-DINTERP8_FAULT` keys by (node, idx) and keeps the node gate: find(B2) must fail. interp8.sh needs the fault build to fail.
## Gate (1 build, 2 Azahar runs)
1. Build. `sh 3ds/tools/nd_host_test.sh` PASS with `interp8 ok`. c0gate.
2. `bench.py run spot_mac01_det --row INTERP8 --why "INTERP8 Native byte gate"`, cmp `--commit $(git merge-base HEAD main)`: all equal.
3. `bench.py run spot_mac01_fps60_det --row INTERP8 --why "INTERP8 key frames"`, cmp: one parity (key frames, GUESS even) all equal.
   Report both parities and the `kcost1` output values lv, pr, rn, rl. rn must be 0.
Stop: a failed step: hand back the output path. Pass: SubagentHandback with the commit, host line, cmp results, kcost1 values. Delete this page.
