# AZSLOT: the Azahar slot gate (3ds/tools/az_slot.sh): 5 dummy starts on 3 slots, at most 3 overlap, a killed holder frees its slot
# HOSTTIER: fast
# (3ds/tests/azslot/run.sh). No Azahar.
sh 3ds/tests/azslot/run.sh > /tmp/azslot_hostd.txt 2>&1 || { tail -n 5 /tmp/azslot_hostd.txt; exit 1; }
tail -n 3 /tmp/azslot_hostd.txt
