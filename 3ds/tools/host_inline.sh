#!/bin/sh
# PIPE3C: the inline unit of nd_host_test.sh (its own hostsel unit "inline"). nd_host_test.sh runs it in the host container
# under the read trace (RT_LOG=/tmp/rt/inline.log, RT_KINDS=1), so its reads and output make its key. Its /tmp inputs come from host_prep.sh.
set -e
t0=$(date +%s); stage() { now=$(date +%s); echo "STAGE $1 $((now - t0)) s" >&2; t0=$now; }
  gcc -m32 -Wall -Wextra -o /tmp/ndd 3ds/tools/nd_host_decode_test.c 2>&1 | grep -v "^$" || true
  stage L26
  /tmp/ndd
  stage L27
  gcc -m32 -Wall -c -o /tmp/ndst.o 3ds/tools/nd_host_stubs.c
  stage L28
  echo "stubs compile"
  python3 3ds/tools/nd_stream_cmp.py --selftest
  python3 3ds/tools/asset_census.py --selftest || { echo "FAIL asset_census selftest"; fail=1; }
  python3 3ds/tools/rom_pack.py --selftest || { echo "FAIL rom_pack selftest"; fail=1; }
  python3 3ds/tools/rom_scan.py --selftest || { echo "FAIL rom_scan selftest"; fail=1; }
  sh 3ds/package.sh --selftest || { echo "FAIL package selftest"; fail=1; }
  python3 3ds/tools/rsf_check.py || { echo "FAIL rsf_check (CIA header specs, PM_HEADER)"; fail=1; }
  stage L30
  FP="-msse2 -mfpmath=sse -ffp-contract=off"
  gcc -m32 -Wall -Wextra -Werror $FP -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndseam 3ds/tools/nd_seam_test.c 3ds/src/nd_mtx.c 3ds/src/nd_seam.c 3ds/src/nd_dlc.c -lm
  stage L32
  gcc -m32 -Wall -Wextra -Werror $FP -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndm 3ds/tools/nd_mtx_test.c 3ds/src/nd_mtx.c -lm
  stage L33
  /tmp/ndm
  stage L34
  stage L35
  gcc -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndt 3ds/tools/nd_tmpl_test.c 3ds/src/nd_tmpl.c /tmp/ndcomb.o -lm
  stage L36
  sh 3ds/tools/game_local.sh need 3ds/tests/ndref/ndref_*.bin && /tmp/ndt 3ds/tests/ndref/ndref_*.bin
  stage L37
  printf "#include <nd.h>\nint pm_tex_slot_find(unsigned k, unsigned f, unsigned s, uint32_t d, const void* img, const void* tlut, NdUnit* u) { (void)k; (void)f; (void)s; (void)d; (void)img; (void)tlut; (void)u; return -1; }
int pm_tex_slot_clean(int i, const void* img, const void* tlut) { (void)i; (void)img; (void)tlut; return 0; }
void pm_tex_stale_chk(int i, const void* img, const void* pal, unsigned key) { (void)i; (void)img; (void)pal; (void)key; }\nunsigned pm_tex_slot_key(int i) { (void)i; return 0; }
unsigned pm_tex_slot_gen(int i) { (void)i; return 0; }\nint pm_tex_slot_unit(int i, NdUnit* u) { (void)i; (void)u; return 0; }\nvoid pm_log_prof_line(const char* fmt, ...) { (void)fmt; }\n" > /tmp/ndtexs.c
  gcc -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndx 3ds/tools/nd_tex_test.c 3ds/src/nd_tex.c /tmp/ndtexs.c
  stage L42
  sh 3ds/tools/game_local.sh need 3ds/tests/ndref/ndref_*.bin && /tmp/ndx 3ds/tests/ndref/ndref_*.bin
  stage L43
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/idxt 3ds/tools/pm_tex_idx_test.c
  stage L44
  /tmp/idxt
  gcc -m32 -Wall -Wextra -Werror -I 3ds/src -o /tmp/tkd 3ds/tools/pm_tex_key_test.c
  /tmp/tkd
  # ASSETS S7: manifest parse and the redo rule (pm_assetfmt.h)
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/paft 3ds/tools/pm_assetfmt_test.c && /tmp/paft || { echo "FAIL pm_assetfmt test"; fail=1; }
  # ASSETS10: devupdate data/ name mapping (kit files.c), push_data (fake devlink), push_variant (stubs)
  sh 3ds/tools/du_path_test.sh > /dev/null || { echo "FAIL du_path_test"; fail=1; }
  sh 3ds/tools/push_data_test.sh > /dev/null || { echo "FAIL push_data_test"; fail=1; }
  sh 3ds/tools/push_variant_test.sh > /dev/null || { echo "FAIL push_variant_test"; fail=1; }
  # ASSETS S4: romfill (synthetic ROM, a wrong size must fail) and the table generator selftest
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/pmrf 3ds/tools/pm_romfill_test.c 3ds/src/pm_romfill.c && /tmp/pmrf || { echo "FAIL pm_romfill test"; fail=1; }
  # ASSETS S9: ROM auto-find (seeded heads, region table rules; 64-bit host build: the test uses stdio and dirent)
  gcc -Wall -Wextra -Werror -I 3ds/include -o /tmp/pmrfd 3ds/tools/pm_romfind_test.c 3ds/src/pm_romfind.c && /tmp/pmrfd || { echo "FAIL pm_romfind test"; fail=1; }
  python3 3ds/tools/romfill_gen.py --selftest || { echo "FAIL romfill_gen selftest"; fail=1; }
  stage L45
  gcc -m32 -Wall -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndcm 3ds/tools/nd_cmd_test.c 3ds/tools/nd_op.c 3ds/src/nd_tmpl.c /tmp/ndcomb.o -lm
  stage L46
  sh 3ds/tools/game_local.sh need 3ds/tests/ndref/ndref_*.bin && /tmp/ndcm 3ds/tests/ndref/ndref_*.bin
  stage L47
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/ndapi 3ds/tools/nd_api_test.c 3ds/src/nd_api.c
  stage L48
  /tmp/ndapi
  stage L49
  gcc -m32 -Wall -Wextra -Werror $FP -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/nddir 3ds/tools/nd_direct_test.c 3ds/src/nd_api.c 3ds/tools/nd_snap_link_stub.c -lm
  stage L50
  /tmp/nddir
  stage L51
  gcc -m32 -Wall -Wextra -Werror -DND_SCOMP_HOST -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndsc 3ds/tools/nd_scomp_test.c 3ds/src/nd_scomp.c; /tmp/ndsc
  stage L52
  gcc -m32 -Wall -Wextra -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/nde 3ds/tools/nd_emit_test.c 3ds/src/nd_emit.c 3ds/src/nd_tmpl.c /tmp/ndcomb.o -lm
  stage L53
  sh 3ds/tools/game_local.sh need 3ds/tests/ndref/ndref_*.bin && /tmp/nde 3ds/tests/ndref/ndref_*.bin
  stage L54
  gcc -m32 -Wall -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I 3ds/stub_include -I 3ds/tools -o /tmp/ndg 3ds/tools/nd_gbi_test.c 3ds/tools/nd_gbi_ref.c 3ds/src/nd_state.c 2>&1 | grep -E "error" && exit 1
  stage L55
  /tmp/ndg
  stage L56
  gcc -m32 -Wall -Wextra -Werror -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndl 3ds/tools/nd_dlc_test.c 3ds/src/nd_dlc.c
  stage L57
  /tmp/ndl assets/us/mapfs/geom/mac_01_shape.bin assets/us/mapfs/geom/mac_02_shape.bin
  stage L58
  gcc -m32 -Wall -Wextra -Werror $FP -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndgv 3ds/tools/nd_gv_test.c 3ds/src/nd_model.c 3ds/tools/nd_op.c 3ds/src/nd_mtx.c 3ds/src/nd_tmpl.c /tmp/ndcomb.o /tmp/ndcombs.c /tmp/ndlogs.c -lm
  stage L68
  /tmp/ndgv
  stage L69
  gcc -m32 -Wall -Wextra -Werror $FP -DF3DEX_GBI_2 -D_LANGUAGE_C -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -I 3ds/stub_include -o /tmp/ndmd 3ds/tools/nd_model_test.c 3ds/src/nd_model.c 3ds/tools/nd_op.c 3ds/src/nd_mtx.c 3ds/src/nd_tmpl.c /tmp/ndcomb.o /tmp/ndcombs.c /tmp/ndlogs.c -lm
  stage L70
  /tmp/ndmd
  stage L71
  # S7CONV: the gfx table tool and the host compare of its tables (nd_gtab_test.c: old list reader against the tables)
  # HSDEP: /tmp/gconv and nd_gfx_tab.o are made before the units (see the start of this container)
  gcc -m32 -Wall -Wextra -Werror -DND_SCOMP_HOST -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -o /tmp/ndgt 3ds/tools/nd_gtab_test.c 3ds/src/nd_gtab.c 3ds/src/nd_scomp.c /tmp/gconv/nd_gfx_tab.o /tmp/gconv/gconv_in.o -Wl,--gc-sections
  stage L75
  /tmp/ndgt
  stage L76
  sh 3ds/tools/game_local.sh need 3ds/tests/ndref/ndref_*.bin && /tmp/ndseam assets/us/mapfs/geom/mac_01_shape.bin assets/us/mapfs/geom/mac_02_shape.bin 3ds/tests/ndref/ndref_*.bin -- assets/us/mapfs/geom/mac_01_shape.bin assets/us/mapfs/geom/mac_00_shape.bin assets/us/mapfs/geom/kkj_14_shape.bin assets/us/mapfs/geom/iwa_10_shape.bin assets/us/mapfs/geom/kmr_20_shape.bin assets/us/mapfs/geom/nok_11_shape.bin
  sh 3ds/tools/game_local.sh need 3ds/tests/ndref/ndref_*.bin && { if SEAM_SEED=5 /tmp/ndseam assets/us/mapfs/geom/mac_01_shape.bin assets/us/mapfs/geom/mac_02_shape.bin 3ds/tests/ndref/ndref_*.bin -- assets/us/mapfs/geom/mac_01_shape.bin assets/us/mapfs/geom/mac_00_shape.bin assets/us/mapfs/geom/kkj_14_shape.bin assets/us/mapfs/geom/iwa_10_shape.bin assets/us/mapfs/geom/kmr_20_shape.bin assets/us/mapfs/geom/nok_11_shape.bin > /tmp/ndseam5.txt; then echo "FAIL: seam seed 5 passed"; exit 1; fi; grep -q "FAIL: mac_01 step 5" /tmp/ndseam5.txt; }
  sh 3ds/tools/game_local.sh need 3ds/tests/ndref/ndref_*.bin && { if SEAM_SEED=6 /tmp/ndseam assets/us/mapfs/geom/mac_01_shape.bin assets/us/mapfs/geom/mac_02_shape.bin 3ds/tests/ndref/ndref_*.bin -- assets/us/mapfs/geom/mac_01_shape.bin assets/us/mapfs/geom/mac_00_shape.bin assets/us/mapfs/geom/kkj_14_shape.bin assets/us/mapfs/geom/iwa_10_shape.bin assets/us/mapfs/geom/kmr_20_shape.bin assets/us/mapfs/geom/nok_11_shape.bin > /tmp/ndseam6.txt; then echo "FAIL: seam seed 6 passed"; exit 1; fi; grep -q "FAIL: mac_01 step 6" /tmp/ndseam6.txt; }
  stage L77
  gcc -m32 -Wall -Wextra -Werror $FP -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include -c -o /tmp/ndtexwin.o 3ds/src/nd_texwin.c  # S7TEX1: compile check of the moved tile window (nd_texwin.c)
  stage L78
  gcc -m32 -Wall -Wextra -Werror -I 3ds/include -o /tmp/kcc 3ds/tools/kccmd_test.c
  stage L79
  /tmp/kcc
  stage L80
