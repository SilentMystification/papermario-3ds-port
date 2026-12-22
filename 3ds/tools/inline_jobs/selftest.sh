#!/bin/sh
# FAST1 INLPAR: job selftest of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 13,14,15,16,17,18.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  python3 3ds/tools/nd_stream_cmp.py --selftest
  python3 3ds/tools/asset_census.py --selftest || { echo "FAIL asset_census selftest"; fail=1; }
  python3 3ds/tools/rom_pack.py --selftest || { echo "FAIL rom_pack selftest"; fail=1; }
  python3 3ds/tools/rom_scan.py --selftest || { echo "FAIL rom_scan selftest"; fail=1; }
  sh 3ds/package.sh --selftest || { echo "FAIL package selftest"; fail=1; }
  python3 3ds/tools/rsf_check.py || { echo "FAIL rsf_check (CIA header specs, PM_HEADER)"; fail=1; }
[ "$fail" = 0 ]
