#!/bin/sh
# PIPE3C: the /tmp inputs of the host units, made by nd_host_test.sh in the host container before the units run.
# A unit reads these /tmp files (not traced: outside /work), so this file is part of the runner key (hostsel.py K0).
# The gfx prep compile is traced to /tmp/rt/prep.log (nd_host_test.sh copies it to the output folder).
set -e
  mkdir -p /tmp/gconv; cp -r ${GCSRC:-/gcache}/. /tmp/gconv/; # PIPE5: GCSRC=/gcw when the gfx table was built in this container
  rm -rf /tmp/gconv/out; rm -f /tmp/gconv/key.txt /tmp/gconv/outs.sha1
  RT_LOG=/tmp/rt/prep.log RT_ROOT=/work/ LD_PRELOAD='/tmp/rt/$PLATFORM/rt.so' gcc -m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -DVERSION=us -D_MIPS_SZLONG=32 -Dnullptr=NULL -DND_HOST_GFX -I 3ds/include -I 3ds/stub_include -I 3ds/tools/gbi_inc -I include -I src -I assets/us -I ver/us/build/include -c -o /tmp/gconv/nd_gfx_tab.o /tmp/gconv/nd_gfx_tab.c
  # HOSTCACHE: /tmp/ndcomb.o, /tmp/ndcombs.c, /tmp/ndlogs.c are the RO inputs of the host.d units (RO=/tmp); made here, on every path.
  gcc -m32 -w -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -c -o /tmp/ndcomb.o 3ds/src/pm_comb.c
  printf "void pm_log_d(const char* fmt, ...) { (void)fmt; }\n__attribute__((weak)) void pm_log_w(const char* fmt, ...) { (void)fmt; }\nvoid pm_log_prof_line(const char* fmt, ...) { (void)fmt; }\nunsigned pm_frame_count(void) { return 0; }\nunsigned nd_r13_nohit;\nint pm_texf_centre; int pm_tex_filt_linear(void) { return 0; }\nstatic unsigned char gs_dummy[1024];\nvoid* gGameStatusPtr = gs_dummy;\n" > /tmp/ndlogs.c
  printf "#include <nd.h>
#include <string.h>
void nd_comb_dec(const NdCombIn* in, NdCombOut* out) { (void)in; memset(out, 0, sizeof *out); }
int pm_gpu_noise_ok(void) { return 0; }
void pm_gpu_noise_draw(NdUnit* u, float* nzo) { (void)u; (void)nzo; }
void* nd_ntab_find(const void* list) { (void)list; return 0; } /* GKEY2: rec_inline (nd_rec.c) links; the unit tests have no device entries (nd_gtab.c needs the generated tables) */
__attribute__((weak)) int pm_wide; __attribute__((weak)) int is_host(unsigned p) { return p >= 0x00100000u; } __attribute__((weak)) void tex_win_s25(int* a, int* b, int* c, int* d, unsigned e, unsigned f, unsigned g, unsigned h) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; } /* NST1: nd_ds.c (linked with nd_rec.c, the nd_rec_nr hook) */
__attribute__((weak)) void nd_omh_run(const uint32_t* q) { (void)q; } /* NAT4J: nd_r11_walk (nd_model.c) names the OMH record runner */
__attribute__((weak)) void nd_ew_run(const uint32_t* q) { (void)q; } /* NC0B: nd_r11_walk names the entry record runner */
__attribute__((weak)) void nd_nr_run(const uint32_t* q) { (void)q; } /* NSTREAM2: nd_r11_walk (nd_model.c) names the native record runner; weak: nd_geo_test.c and the other unit doubles define their own */
__attribute__((weak)) void nd_call_run(const uint32_t* q) { (void)q; } /* NAT6G1: nd_r11_walk (nd_model.c) names the call runner */
__attribute__((weak)) void nd_epm_run(const uint32_t* q) { (void)q; } __attribute__((weak)) void nd_cgv_run(const uint32_t* q) { (void)q; } /* RUINS2: nd_r11_walk names them */
__attribute__((weak)) void nd_oml_run(const uint32_t* q) { (void)q; } __attribute__((weak)) void nd_prim_run(const uint32_t* q) { (void)q; } __attribute__((weak)) void nd_cbd_run(const uint32_t* q) { (void)q; } /* NAT6C: nd_r11_walk names them */
" > /tmp/ndcombs.c
