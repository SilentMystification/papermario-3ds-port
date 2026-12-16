Model: Haiku. Branch MENULAG3 from MENULAG2 tip 5cc1d3a700. Lines below are pm_gpu.c on that tip.
# MENULAG3: skip the right-eye replay only for an off pass that does not depend on the eye
## Why MENULAG2 fails the right eye (FACT, code read)
1. The grab is an off pass (grab_impl :3107 pm_gpu_off_begin(cfb), quad :3109-3121). Its source grab_tex is a copy of the target. The replay maps that
   copy to targetR (:2814-2817). With the off list skipped, the right eye shows the left grab.
2. Each frame resets every slot (:3217). The first pass into a slot clears it (fill, :2498-2499). The fill address is not in the target, so
   sr_map_span leaves it (nd_srmap.h) and the replay runs the clear again (:2813). The draw list is skipped: the right-eye slot stays clear.
3. bind_main :2750 calls C3Di_UpdateContext before its split, so the main state of pm_gpu_off_end (rebuild_3d, :2834) goes in the off list tail. The skip drops it.
4. A slot can get 2 passes in one frame (V05 reuse :2470-2472, ring_wrap pm_gpu_rect.c:63-72, grab resume :3125). The right eye then reads the last content only.
5. The eye shift moves perspective entries only (pm4.v.pica:44-51). A draw with a perspective projection (nd_proj_wn != 0) depends on the eye.
## Edits
- nd_sroff.h: keep sr_is_off. Add these 3 pure functions. The seed is -DSROFF_FAULT3.
```c
static inline int sr_off_find(uint32_t l, const uint32_t* off, unsigned n) { for (unsigned k = 0; k < n; k++) if (off[k] == l) return (int)k; return -1; }
static inline int sr_slot_skip(unsigned w, unsigned dep) {
#ifdef SROFF_FAULT3
    (void)dep; return w == 1u;
#else
    return w == 1u && !dep; /* one pass into the slot this frame, no eye input */
#endif
}
static inline int sr_in_span(uint32_t a, uint32_t v, uint32_t p, uint32_t n) { return a - v < n || a - p < n; }
```
- pm_gpu.c :196: after `static void sr_force_all(void);`, add `static int sr_inoff; static u8 sr_slotw[OFF_ALL], sr_sdep[OFF_ALL], sr_offslot[32]; static unsigned sr_skipn;`. Delete the `static int sr_inoff;` line at :2534.
- :1538: before `eyd_sync();`, add `if (__builtin_expect(sr_inoff, 0) && (nd_proj_wn != 0.f || grab_bind || pm_tex_off_idx() >= 0 || pm_tex_aux_off_idx() >= 0)) sr_sdep[gs.off_cur] = 1; /* MENULAG3 */`
- :2713 sr_frame_begin: after `sr_inoff = 0;`, add `memset(sr_slotw, 0, sizeof sr_slotw); memset(sr_sdep, 0, sizeof sr_sdep);`
- sr_split :2728: `sr_off[sr_offn++] = ...` becomes `{ sr_offslot[sr_offn] = (u8)gs.off_cur; sr_off[sr_offn++] = q->entries[q->numEntries - 1].data[1]; }`
- sr_off_begin :2738: after `sr_inoff = 1;`, add `if (sr_slotw[gs.off_cur] < 255u) sr_slotw[gs.off_cur]++;`
- bind_main: before `sr_inoff = 0;` (:2753), add `const int was_off = sr_inoff;`. The last `sh_clear();` (:2766) becomes `if (was_off) sr_force_all(); else sh_clear(); /* MENULAG3: the next main list writes all state */`
- Add above sr_replay a static `sr_fill_skip(u32 a)`: return 1 when sr_slot_skip(sr_slotw[k], sr_sdep[k]) and gs.offs[k].rt and sr_in_span(a, v, osConvertVirtToPhys((void*)v), gs.offs[k].tex.size) (C3D_TexInit sets size), v = (u32)gs.offs[k].tex.data, any k < OFF_ALL.
- sr_replay :2807: the `sr_is_off` line becomes `{ const int k = sr_off_find(e.data[1], sr_off, sr_offn); if (k >= 0 && sr_slot_skip(sr_slotw[sr_offslot[k]], sr_sdep[sr_offslot[k]])) { sr_skipn++; continue; } }`
- :2811, the first line in the `id == 0x02u` branch (:2810), before `uint32_t from[4], to[4];`: `if (sr_fill_skip(e.data[1])) continue; /* MENULAG3 */`
- Set sr_skipn = 0 in sr_frame_begin. Add `skip %u` with sr_skipn to the `stereo: replay` log line (:2822).
## Host test 3ds/tests/host.d/menulag3.sh (copy the menulag2.sh form). Counter: OPEN (no C-counter names this bench).
- sr_off_find: found at k in tables of 1, 5 and 32. Returns -1 for a main address and n 0.
- sr_slot_skip: (1,0)=1, (1,1)=0, (2,0)=0, (0,0)=0. The seed must print `menulag3 FAIL dep` first.
- sr_in_span(a, 0x1000, 0x18001000, 0x800): a 0x1000=1, 0x17FF=1, 0x1800=0, 0x0FFF=0, 0x18001400=1.
## Gate (1 build, 2 Azahar runs, base --commit $(git merge-base HEAD main))
- cmp pause_spin_grab_det_w300_stereo_l and _stereo_r: 40/40 byte-equal each.
- Hand back: commit, host line, both cmp counts, the `skip` values of the 4 `stereo: replay` lines (skip 0 also passes, the gain is OPEN).
  Stop on a right-eye diff: do not change the dep rule. Hand back the cmp output path and the `skip` values.
