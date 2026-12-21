#!/bin/sh
# HOSTTIER: fast
# HWFIX: host tests of pm_vp_snap (3ds/tools/pm_vpsnap_test.c). A seeded fault (the dedupe loop empty) must fail at dedupe first.
FL="-m32 -Wall -DF3DEX_GBI_2 -D_LANGUAGE_C -DTARGET_3DS -DVERSION_US -D_MIPS_SZLONG=32 -I 3ds/tools/gbi_inc -I include -I ver/us/build/include -I 3ds/include -I 3ds/stub_include"
mkdir -p /tmp/vps_seed
sed 's/k < n; k++/k < 0u; k++/' 3ds/src/pm_vpsnap.c > /tmp/vps_seed/pm_vpsnap.c
sh 3ds/tools/hostlink.sh $FL -o /tmp/vps_seed/t 3ds/tools/pm_vpsnap_test.c /tmp/vps_seed/pm_vpsnap.c || exit 1
got=$(/tmp/vps_seed/t)
if [ "$got" != "vpsnap FAIL dedupe" ]; then echo "vpsnap seed FAIL: got [$got]"; exit 1; fi
sh 3ds/tools/hostlink.sh $FL -o /tmp/vps_t 3ds/tools/pm_vpsnap_test.c 3ds/src/pm_vpsnap.c || exit 1
/tmp/vps_t || exit 1
# HWFIX: nd_sc_flags (3ds/include/nd_scsig.h, the flag word of sc_sig_now). The seed joins the bits with a comma: only vprim is left, so tex_on fails first.
mkdir -p /tmp/scs_seed
sed 's/) | (unsigned)vprim << 9;/, (unsigned)vprim << 9);/' 3ds/include/nd_scsig.h > /tmp/scs_seed/nd_scsig.h
sh 3ds/tools/hostlink.sh -m32 -w -I /tmp/scs_seed -o /tmp/scs_seed/t 3ds/tools/nd_scsig_test.c || exit 1
got=$(/tmp/scs_seed/t)
if [ "$got" != "scsig FAIL tex_on" ]; then echo "scsig seed FAIL: got [$got]"; exit 1; fi
sh 3ds/tools/hostlink.sh -m32 -Wall -Werror -I 3ds/include -o /tmp/scs_t 3ds/tools/nd_scsig_test.c || exit 1
/tmp/scs_t || exit 1
