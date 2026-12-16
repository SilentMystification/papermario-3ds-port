Model: Haiku (one host test, the code is written out below). Start: main. Branch FIREFX4. Drop branch FIREFX3 (stale base, probes only).
# FIREFX4: candle combine, host proof (kkj_27 flame missing). Objective: prove on the host what the port's plan draws for the candle combine, against the N64 rule. No Azahar run. No fix in this row.
- FACT nd_gfx_tab.c:40326: candle words cw0 0xfc10e5e0 cw1 0x230b1d52 (PM_CC_CANDLE_1/2, include/macros.h:485-486), 2-cycle.
- FACT ws_FIREFX.md on FIREFX3: prim 75,31,19,255 (0x4B1F13FF), env 255,118,77,0 (0xFF764D00).
- FACT assets/us/mapfs/tex/kkj_tex.json: kkj_rousoku_ftif main I4, aux I4. I4 is RGB = A = intensity (pm_tex.c:418-419, GPU_LA4).
- FACT pm_comb.c:151-161 (FX3c) and :165-168 (iso A) clamp (A-B)*C+1 at 1. The RDP keeps 9 bits: 0x100..0x17F gives 255,
  0x180..0x1FF gives 0 (the rule of nd_decide.c:141 and pm_comb.c:187, used there for 0-B*C only).
Steps:
1. Copy 3ds/tools/nd_flame_test.c to 3ds/tools/nd_candle_test.c. Keep lines 1-16 (includes, unpack8, cl, ab). Delete mask_test and the flame stubs.
   Keep the stubs pm_dbg_gen, pm_debug_has, pm_ticks, pm_log. Add a stub only when the link names it missing. Write main() from this code:
```c
static int rdp9(int a, int b, int c, int d) { int v = ((((a - b) * c) + 0x80) >> 8) + d; v &= 0x1ff; return v < 0x100 ? v : v < 0x180 ? 255 : 0; }
int main(void) {
    const unsigned w0 = 0xfc10e5e0u, w1 = 0x230b1d52u, pr = 0x4B1F13FFu, en = 0xFF764D00u;
    const int P[3] = { 75, 31, 19 }, E[3] = { 255, 118, 77 };
    NdCombIn c; NdCombOut o; long sp = 0, sr = 0; int er = 0, ea = 0, n = 0;
    memset(&c, 0, sizeof c);
    /* c.tst[0..15]: the 16 lines of nd_flame_test.c main (t[0] .. t[15]) */
    c.w0 = w0; c.w1 = w1; c.omode_h = 1u << 20; c.prim = pr; c.env = en; c.leg_mode = 2; c.tex_on = 1; c.t1_valid = 1; c.comb_set = 1;
    nd_comb_core(&c, 0, 0, &o);
    printf("candle plan_on %d use %d why %d leg %d stages %d t1 %d\n", o.plan_on, o.use, o.why, o.leg, o.plan.n, o.plan.uses_tex1);
    if (!o.plan_on) return 0;
    pm_comb_colours(&o.plan, pr, en, 0, 0, 0);
    for (int i = 0; i <= 255; i += 3) for (int j = 0; j <= 255; j += 3) {
        const float a = i / 255.f, b = j / 255.f, t0[4] = { a, a, a, a }, t1[4] = { b, b, b, b }, sh[4] = { 1, 1, 1, 1 };
        float out[4]; pm_comb_eval(&o.plan, t0, t1, sh, out);
        const int c1r = rdp9(i, j, i, 256), c1a = rdp9(256, i, j, 256), ra = rdp9(c1a, i, i, i); /* cycle 2 TEXEL1 = tile 0 (pm_comb_swap_c2) */
        const int pa = (int)(out[3] * 255.f + .5f), prr = (int)(out[0] * 255.f + .5f), rr = rdp9(0, P[0], c1r, E[0]);
        er += ab((float)(prr - rr)) > 2.f; ea += ab((float)(pa - ra)) > 2.f; sp += pa; sr += ra; n++;
    }
    printf("candle grid %d err rgb %d alpha %d alpha sum port %ld rdp %ld\n", n, er, ea, sp, sr);
    return 0;
}
```
2. Write 3ds/tests/host.d/candle.sh from 3ds/tests/host.d/flamesize.sh: S without nd_flame.c. Build /tmp/ndcandle and /tmp/ndcandle_f
   (-DCOMB_NO_CMBLERP). Seeded fault: the "candle grid" line of _f must differ from the normal run, else print "candle seeded fault not seen", exit 1. Print both lines of the normal run.
Gate (exact): `sh 3ds/tools/nd_host_test.sh` passes with candle.sh in it. Build plus c0gate as every commit. No bench (no game code changed).
May edit: only the two new files. A compile fault in them is mechanical: fix it.
Stop: commit "FIREFX4: candle combine host test". Hand back with SubagentHandback: the commit hash and the 3 printed lines
(plan_on line, grid line, seeded line). The orchestrator gives them to the oracle for the fix page.
