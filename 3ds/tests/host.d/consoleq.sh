# CONSOLEQ1: consoleq.py parses a recorded queue log. Good sample: the until line, the last logstat and PG0 values.
# HOSTTIER: fast
# Seeded fault: the same log without the until line must exit non-zero with until=0. Files: 3ds/tools/consoleq.py, 3ds/tests/consoleq_sample.log.
set -u
C=3ds/tools/consoleq.py
S=3ds/tests/consoleq_sample.log
[ -f "$C" ] && [ -f "$S" ] || { echo "consoleq: missing $C or $S"; exit 1; }
want='consoleq name=mim01_ring_det until=1 frames=120 work_ms=12.05 wall_ms=16.90 flush_calls=426 result=ok'
got=$(python3 "$C" parse "$S") || { echo "consoleq: parse failed: $got"; exit 1; }
[ "$got" = "$want" ] || { echo "consoleq: good sample mismatch: $got"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
grep -v "shot 12 frame 280" "$S" > "$T/seed.log"
bad=$(python3 "$C" parse "$T/seed.log"); rc=$?
[ "$rc" != 0 ] || { echo "consoleq: seeded fault passed: $bad"; exit 1; }
case "$bad" in *"until=0"*) ;; *) echo "consoleq: seeded fault gave wrong line: $bad"; exit 1;; esac
python3 "$C" manifest --scenario mim01_ring_det --out "$T/m.json" >/dev/null || { echo "consoleq: manifest failed"; exit 1; }
python3 -c "import json,sys; e=json.load(open(sys.argv[1]))['entries'][0]; assert e['timeout_s']==90 and e['collect']==[] and e['until'].startswith('shot'), e" "$T/m.json" || { echo "consoleq: manifest fields wrong"; exit 1; }
# CONSOLEQ1E: the manifest switches carry logstat and phase (the logstat and PG0 lines), each once, and the scenario words stay.
python3 -c "import json,sys; sw=json.load(open(sys.argv[1]))['entries'][0]['switches'].split(); assert all(sw.count(w)==1 for w in ('logstat','phase','loglevel=debug')), sw" "$T/m.json" || { echo "consoleq: manifest switches lack logstat or phase, or repeat one"; exit 1; }
# the manifest keys are the kit's queue schema: devupdate.py line 637 QUEUE_FIELDS (copied here: the host container has no libs/ctr-devkit).
python3 -c "
import json, sys
QUEUE_FIELDS = ('name', 'switches', 'padfile', 'until', 'frames', 'timeout_s', 'collect')
e = json.load(open(sys.argv[1]))['entries'][0]
assert set(e) <= set(QUEUE_FIELDS), sorted(e)
" "$T/m.json" || { echo "consoleq: manifest keys are not the kit queue schema"; exit 1; }
# with the kit checked out, the row built by the kit's queue_lines has the 7 fields in order
if [ -f libs/ctr-devkit/devupdate/devupdate.py ]; then
python3 -I -c "
import importlib.util, json, sys
sp = importlib.util.spec_from_file_location('dk', 'libs/ctr-devkit/devupdate/devupdate.py')
dk = importlib.util.module_from_spec(sp); sp.loader.exec_module(dk)
doc = json.load(open(sys.argv[1]))
text, up = dk.queue_lines(doc['entries'])
f = text.rstrip('\n').split('\t')
assert len(f) == 7 and f[0] == 'mim01_ring_det' and 'loglevel=debug' in f[1] and f[3].startswith('shot') and f[5] == '90' and f[6] == '', f
assert up == {}
" "$T/m.json" || { echo "consoleq: kit queue_lines row wrong"; exit 1; }
fi
echo "consoleq ok"
