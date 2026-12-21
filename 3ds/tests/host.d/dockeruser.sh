# ROOTOWN: every docker run of the project shell tools that mounts the project folder read-write runs as the host user (--user),
# HOSTTIER: fast
# or chowns its project outputs at exit (a trap with chown in the same container command). A root container writes root-owned
# files into the project (postmerge and base folders, 3ds/src generated files). Test: python3 3ds/tests/host.d/dockeruser.py (below).
# The check itself is seeded: a built-in line without --user must fail. Files: sh 3ds/tests/host.d/dockeruser.sh [file...].
set -u
D=3ds/tests/host.d/dockeruser.py
[ -f "$D" ] || { echo "dockeruser: $D missing"; exit 1; }
python3 "$D" --selftest || { echo "dockeruser: selftest failed"; exit 1; }
if [ $# -gt 0 ]; then python3 "$D" "$@"; else python3 "$D" $(ls 3ds/build.sh 3ds/*.sh 3ds/tools/*.sh 3ds/tests/*.sh 3ds/tests/*/*.sh 2>/dev/null | grep -v "/dockeruser.sh$"); fi
rc=$?
[ "$rc" = 0 ] && echo "dockeruser: ok"
exit $rc
