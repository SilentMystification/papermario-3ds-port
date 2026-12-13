#!/bin/sh
# WINBG3: the room visibility ramp (rooms.c, mdl_set_room_shroud_amt) writes RoomShroudAmt, not ShroudTintAmt. The sky reads
# mdl_get_shroud_tint_params (background.c:199), which keeps the map value (0) at a room SHOW ramp end (255). Models read
# mdl_get_model_shroud_amt (the larger of the two): 255. The room colour is 0 (as the old setter set it): mdl_shroud_model_col.
# The functions are extracted from src/model.c (the real code). Prints `winbg3 ok`. Seeded faults: the room setter writes
# ShroudTintAmt, and the colour is never zeroed; both must print FAIL.
N=/tmp/winbg3; rm -rf $N; mkdir -p $N
tr -d '\r' < src/model.c > $N/model.txt
{
  printf 'typedef unsigned char u8;\n#include <stdio.h>\n'
  awk '/^u8 ShroudTintAmt = 0;/ {on=1} on {print} /^static u8 mdl_shroud_model_amt/ {exit}' $N/model.txt
  awk '/^static u8 mdl_shroud_model_col/ {on=1} on {print} on && /^}/ {on=0; print ""}' $N/model.txt
  awk '/^void mdl_set_shroud_tint_params|^void mdl_get_shroud_tint_params|^u8 mdl_get_model_shroud_amt|^void mdl_set_room_shroud_amt/ {on=1} on {print} on && /^}/ {on=0; print ""}' $N/model.txt
} > $N/new.c
grep -q "^void mdl_set_room_shroud_amt" $N/new.c && grep -q "^static u8 mdl_shroud_model_col" $N/new.c || { echo "winbg3 FAIL extract"; exit 1; }
cat >> $N/new.c <<'EOT'
int main(void) {
    u8 r, g, b, a;
    int ok = 1;
    mdl_set_shroud_tint_params(0, 0, 0, 0);
    mdl_set_room_shroud_amt(255);
    mdl_get_shroud_tint_params(&r, &g, &b, &a);
    if (a != 0) ok = 0;
    if (mdl_get_model_shroud_amt() != 255) ok = 0;
    if (mdl_shroud_model_col(200) != 0) ok = 0;
    mdl_set_room_shroud_amt(0);
    if (mdl_get_model_shroud_amt() != 0) ok = 0;
    if (mdl_shroud_model_col(200) != 200) ok = 0;
    mdl_set_shroud_tint_params(0, 0, 0, 200);
    if (mdl_get_model_shroud_amt() != 200) ok = 0;
    if (mdl_shroud_model_col(200) != 200) ok = 0;
    printf(ok ? "winbg3 ok\n" : "winbg3 FAIL sky\n");
    return !ok;
}
EOT
sed 's/RoomShroudAmt = a;/ShroudTintAmt = a;/' $N/new.c > $N/seed1.c
sed 's/return RoomShroudAmt > ShroudTintAmt ? 0 : c;/return c;/' $N/new.c > $N/seed2.c
cmp -s $N/seed1.c $N/new.c && { echo "winbg3 seed1 not made"; exit 1; }
cmp -s $N/seed2.c $N/new.c && { echo "winbg3 seed2 not made"; exit 1; }
for s in seed1 seed2; do
  gcc -m32 -w -o $N/$s $N/$s.c || { echo "winbg3 FAIL $s build"; exit 1; }
  got=$($N/$s | head -1)
  case "$got" in "winbg3 FAIL"*) ;; *) echo "winbg3 $s seeded fault not seen: [$got]"; exit 1;; esac
done
gcc -m32 -w -o $N/t $N/new.c || { echo "winbg3 FAIL build"; exit 1; }
$N/t || exit 1
