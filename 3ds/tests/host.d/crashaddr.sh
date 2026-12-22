#!/bin/sh
# HOSTTIER: fast
# CRASH2: the data address of a faulting load or store is decoded from the instruction at the fault pc (3ds/src/pm_crash_addr.c). The
# CRASH1 store (e5830444 with r3=0) must give 00000444. Built with the game's host flags, -Werror.
sh 3ds/tools/hostlink.sh -m32 -Wall -Wextra -Werror -I 3ds/include -I 3ds/src -o "${TMPDIR:-/tmp}/crashaddr.$$" 3ds/tools/crash_addr_test.c 3ds/src/pm_crash_addr.c && "${TMPDIR:-/tmp}/crashaddr.$$"; rc=$?; rm -f "${TMPDIR:-/tmp}/crashaddr.$$"; exit $rc
