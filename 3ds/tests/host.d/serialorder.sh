#!/bin/sh
# HOSTTIER: fast
# CRASH1: a spawn serial store (X->serial = pm_interp_serial()) must come after X is assigned (serial_order.py). The fixture bad.c
# is the CRASH1 form (seeded fault: it must flag), good.c must not. The real tree (src, 3ds/src) must have no bad site.
b=$(python3 -I 3ds/tools/serial_order.py 3ds/tests/serialorder/bad.c | tail -1)
case $b in *"bad 1") ;; *) echo "serialorder FAIL seeded fault not seen: [$b]"; exit 1 ;; esac
g=$(python3 -I 3ds/tools/serial_order.py 3ds/tests/serialorder/good.c | tail -1)
case $g in *"bad 0") ;; *) echo "serialorder FAIL good fixture: [$g]"; exit 1 ;; esac
t=$(python3 -I 3ds/tools/serial_order.py src 3ds/src | tail -1)
case $t in *"bad 0") ;; *) echo "serialorder FAIL tree: [$t]"; exit 1 ;; esac
echo "serialorder ok"
