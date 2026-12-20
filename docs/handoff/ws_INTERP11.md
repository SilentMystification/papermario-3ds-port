# ws_INTERP11: model texture panner interpolation at 60 fps (PARKED)
Parked by the orchestrator: option C (own design row, no walker change yet). Reason, from the coder's code read:
- The model panner is not a draw-coordinate shift. model.c:1515-1527 and :1561-1566 emit texPannerMainU/V and AuxU/V (>>8) as NDTX_TSZ tile-size words; the walker binds them as a texture window (txr_take nd_rec.c:703-712, nd_tsz_set nd_tex_set.c:109-127, nd_texw0 nd_texwin.c:11). The INTERP10 scroll shift (pm_scroll_rec, pm_scroll_shift at nd_tex_set.c:205, nd_direct.c:323) does not cover it.
- A window origin shift is whole texels (x0 = uls >> 2); a typical pan (dv -500 raw, about 2 units of 1/4 texel per tick) is below one texel, so a whole-texel step is not enough. A sub-texel uv shift of tile-0 draws is needed (draw path).
- Slots: SC_N = 32 (pm_interp.c:211) shared with msg (2) and sky (1); 16 panner IDs x main/aux = 32 can starve them: raise SC_N or cap panner IDs.
- Wrap: 0x20000 raw >>8 = 512 in 10.2 units; short-way wrap w = 512 (scwrap pm_interp.c:215-223) is a GUESS.
- Other pans (water, lava, conveyor) are not checked. Pan writers: TexturePan.inc.c, evt/map_api.c:229-243, shared store model.c:3620-3634.
Restart condition: a console capture (CONSOLEQ2) shows the pan judder is visible in a scene, or the user asks. Then a coder designs the sub-texel path first (Sonnet only after a Haiku hand-back stuck on the same cause). Delete this page when done.
