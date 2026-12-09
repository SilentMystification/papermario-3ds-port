#!/bin/sh
# KPAB: the flame pass bounds (index, vertex address, attribute 0 index) from nd_flame_mesh, 3ds/tests/flame/flame_bounds.c. The compile line is the one of flamesize.sh.
set -e
F=$(sed -n 4p 3ds/tests/host.d/flamesize.sh | cut -d= -f2- | tr -d '"')
S="3ds/src/nd_decide.c 3ds/src/nd_psokey.c 3ds/src/nd_tmpl.c 3ds/src/pm_comb.c 3ds/src/nd_flame.c 3ds/tools/nd_flame_model.c"
gcc $F -o build3ds/out/flamebounds 3ds/tests/flame/flame_bounds.c $S -lm
build3ds/out/flamebounds
