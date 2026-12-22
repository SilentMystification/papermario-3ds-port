#!/bin/sh
# FAST1 INLPAR: job devup of the inline unit (host_inline.sh). Lines of the former serial block, in order, from host_inline.sh lines 48,49,50.
set -e
fail=0
FP="-msse2 -mfpmath=sse -ffp-contract=off"
  sh 3ds/tools/du_path_test.sh > /dev/null || { echo "FAIL du_path_test"; fail=1; }
  sh 3ds/tools/push_data_test.sh > /dev/null || { echo "FAIL push_data_test"; fail=1; }
  sh 3ds/tools/push_variant_test.sh > /dev/null || { echo "FAIL push_variant_test"; fail=1; }
[ "$fail" = 0 ]
