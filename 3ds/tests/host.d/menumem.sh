#!/bin/sh
# HOSTTIER: fast
# MENUMEM: host test of the Select menu state machine (pm_options_ui.c): Select inside a submenu closes to the parent tab with the
# cursor on the entry, reopen and enter again restore the last row of the submenu (kind and area). Seeded fault: the close line
# without the tab reset (sub_mem_save(); tab = home_tab;) must fail the test.
sh 3ds/tools/hostlink.sh -m32 -Wall -I . -I 3ds/tests/menumem -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/menumem_ok 3ds/tools/pm_menu_test.c || { echo "menumem FAIL: build"; exit 1; }
got=$(/tmp/menumem_ok) || { echo "menumem FAIL: [$got]"; exit 1; }
case "$got" in "menumem OK"*) ;; *) echo "menumem FAIL: got [$got]"; exit 1 ;; esac
sed 's/{ sub_mem_save(); tab = home_tab; }/{ sub_mem_save(); }/' 3ds/src/pm_options_ui.c > /tmp/menumem_fault_ui.c
cmp -s 3ds/src/pm_options_ui.c /tmp/menumem_fault_ui.c && { echo "menumem FAIL: the seeded fault was not applied"; exit 1; }
sh 3ds/tools/hostlink.sh -m32 -Wall -DMENU_SRC=\"/tmp/menumem_fault_ui.c\" -I . -I 3ds/tests/menumem -I 3ds/include -I 3ds/stub_include -I include -I ver/us/build/include -o /tmp/menumem_bad 3ds/tools/pm_menu_test.c || { echo "menumem FAIL: build of the seeded fault"; exit 1; }
if /tmp/menumem_bad > /tmp/menumem_bad.out; then echo "menumem FAIL: the seeded fault passed"; exit 1; fi
echo "menumem OK: $got; seeded fault fails: $(cat /tmp/menumem_bad.out)"
