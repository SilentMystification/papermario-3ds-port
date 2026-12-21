#!/bin/sh
# mergeq_check.sh [status.json]: prints OK or a FAULT line for the merge queue status (default build3ds/out/status.json).
# Exit 0 OK, 1 FAULT. FAULT: pid dead while running, heartbeat older than 120 s while running, state stopped (a stop
# reason waits for the orchestrator), no readable status. Logic: 3ds/tools/mergeq.py --check.
here=$(dirname "$0")
PY=python3; command -v python3 >/dev/null 2>&1 || PY=python
exec "$PY" -I "$here/mergeq.py" --check "${1:-build3ds/out/status.json}"
