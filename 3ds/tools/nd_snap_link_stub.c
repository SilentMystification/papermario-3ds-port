/* nd_snap_link_stub.c: host link stub for the snap symbols that nd_direct.c (nd_glyph_draw, NDR3) references. The host test of
 * nd_direct_test.c includes nd_direct.c and links no nd_snap.c. The snap is never armed on the host (nd_snap_arm stays 0). */
unsigned char nd_snap_arm;
void nd_snapchk_tri(void) {}
unsigned nd_snap_render_n; void nd_snap_render(void) { nd_snap_render_n++; } /* NAT2A: nd_direct_test.c counts it */
unsigned char nd_c0w; /* NAT1: host link stub (nd_direct.c) */
/* INTERP9: link stubs for the anchor symbols that nd_direct.c (nd_trect_run, nd_trect_rec) references. The host test is never in the t = 0.5 pass and has no anchor. */
int pm_interp_repl;
int nd_anchor_mark;
/* INTERP10: nd_direct.c reads the scroll slot of a rectangle and its t = 0.5 shift (nd_rec.c, pm_interp.c are not linked here). */
unsigned nd_scroll_cur;
int pm_scroll_shift(unsigned slot, int* ds, int* dt) { (void)slot; *ds = *dt = 0; return 0; }
void nd_anchor_tr_words(unsigned int* w0, unsigned int* w1) { (void)w0; (void)w1; }
