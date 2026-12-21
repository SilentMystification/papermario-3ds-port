#!/bin/sh
# HOSTTIER: fast
# WIDEVP: pm_vp_wide_full (the wide 3D viewport map of set_cam_viewport, cam_main.c). Pure header test; exit code = failed checks.
sh 3ds/tools/hostlink.sh -Wall -Wextra -Werror -I 3ds/include -o build3ds/out/vpwide_t 3ds/tools/vpwide_test.c || exit 1
build3ds/out/vpwide_t || { echo "vpwide FAILED"; exit 1; }
echo "vpwide ok 11"
