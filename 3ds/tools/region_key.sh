#!/bin/sh
# region_key REGION: the footer key of a decomp version (ver/<region>): us US, pal PAL, jp JP, ique CN (iQue).
# The key goes to PM_REGION_STR (3ds/include/pm_region.h). Prints the key; exit 1 for an unknown region.
case "$1" in
    us) echo US ;;
    pal) echo PAL ;;
    jp) echo JP ;;
    ique) echo CN ;;
    *) exit 1 ;;
esac
