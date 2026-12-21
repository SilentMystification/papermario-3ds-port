#!/bin/sh
# HOSTTIER: fast
# FADE2: the room door ramp (rooms.c) writes ShroudTintAmt, the same value the sky reads (background.c:199). The room shroud is
# no longer a second value (RoomShroudAmt is gone), so models and sky read one amount. The battle zeroes the world shroud at
# start (16C8E0.c, after the save) and restores it at the end. The functions are extracted from src/model.c (the real code).
# Prints `fade2 ok`. Seeded faults: the room setter copy back to mdl_set_room_shroud_amt, and the battle copy without the
# zeroing line; both must print FAIL.
N=/tmp/fade2; rm -rf $N; mkdir -p $N
R=src/world/script_api/rooms.c
B=src/battle/16C8E0.c
tr -d '\r' < src/model.c > $N/model.txt
{
  printf 'typedef unsigned char u8;\n#include <stdio.h>\n'
  awk '/^u8 ShroudTintAmt = 0;/ {on=1} on {print} /^static u8 mdl_shroud_model_amt/ {exit}' $N/model.txt
  awk '/^void mdl_set_shroud_tint_params|^void mdl_get_shroud_tint_params|^u8 mdl_get_model_shroud_amt/ {on=1} on {print} on && /^}/ {on=0; print ""}' $N/model.txt
} > $N/new.c
grep -q "^u8 mdl_get_model_shroud_amt" $N/new.c && grep -q "^static u8 mdl_shroud_model_amt" $N/new.c || { echo "fade2 FAIL extract"; exit 1; }
cat >> $N/new.c <<'EOT'
int main(void) {
    u8 r, g, b, a;
    int ok = 1;
    mdl_set_shroud_tint_params(0, 0, 0, 255);
    mdl_get_shroud_tint_params(&r, &g, &b, &a);
    if (a != 255) ok = 0;
    if (mdl_get_model_shroud_amt() != 255) ok = 0;
    mdl_set_shroud_tint_params(0, 0, 0, 0);
    mdl_get_shroud_tint_params(&r, &g, &b, &a);
    if (a != 0) ok = 0;
    if (mdl_get_model_shroud_amt() != 0) ok = 0;
    printf(ok ? "fade2 unit ok\n" : "fade2 FAIL unit\n");
    return !ok;
}
EOT
sh 3ds/tools/hostlink.sh -m32 -w -o $N/t $N/new.c || { echo "fade2 FAIL build"; exit 1; }
$N/t || exit 1
# (c) the room door ramp writes the tint amount (no second amount)
check_rooms() { grep -q "mdl_set_shroud_tint_params(0, 0, 0, alpha);" "$1"; }
# (d) the battle zeroes the world shroud after the save and before the player is moved
check_btl() {
  s=$(grep -n "mdl_get_shroud_tint_params(&SavedWorldShroud" "$1" | head -1 | cut -d: -f1)
  z=$(grep -n "^    mdl_set_shroud_tint_params(0, 0, 0, 0); /\* FADE2:" "$1" | head -1 | cut -d: -f1)
  p=$(grep -n "playerStatus->pos.x = NPC_DISPOSE_POS_X" "$1" | head -1 | cut -d: -f1)
  [ -n "$s" ] && [ -n "$z" ] && [ -n "$p" ] && [ "$s" -lt "$z" ] && [ "$z" -lt "$p" ]
}
fail=0
check_rooms $R || { echo "fade2 FAIL rooms"; fail=1; }
check_btl $B || { echo "fade2 FAIL battle"; fail=1; }
# seeded faults: each copy must fail its check
sed 's/mdl_set_shroud_tint_params(0, 0, 0, alpha);/mdl_set_room_shroud_amt(alpha);/' $R > $N/rooms_seed.c
sed '/FADE2: the room shroud/d' $B > $N/btl_seed.c
check_rooms $N/rooms_seed.c && { echo "fade2 seed rooms not caught"; fail=1; }
check_btl $N/btl_seed.c && { echo "fade2 seed battle not caught"; fail=1; }
[ "$fail" = 0 ] || exit 1
echo "fade2 ok"
