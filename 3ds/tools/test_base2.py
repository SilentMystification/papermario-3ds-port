"""BASE2: a base start that is tool:stale is retried by base_run; the retry counts. base_retried() drops a stale start that a
later start of the same list retried; base_pending() lets one more start run unless a second stale start follows a stale one.

Run: python3 3ds/tools/test_base2.py    (stdlib only). Prints "base2 cases 5 bad <b>"; exit 1 when b > 0.
Fault: BASE2_FAULT=1 skips base_retried (the old check), so case 1 fails.
"""
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import bench  # noqa: E402

bad = 0


def check(name, ok):
    global bad
    if not ok:
        bad += 1
        print("FAIL %s" % name)


def rec(result):
    return {"result": result}


def not_stored(recs):  # the same test base_run applies after its retries
    kept = recs if os.environ.get("BASE2_FAULT") == "1" else bench.base_retried(recs)
    return any(r.get("result") != "log_pass" for r in kept)


# case 1: a list of two where start 2 is stale and the retry is clean: the base is not failed by the stale start
check("case 1 stale start replaced by a clean retry is stored", not not_stored([rec("log_pass"), rec("tool:stale"), rec("log_pass")]))

# case 2: a stale start with no retry after it stays a failure
check("case 2 trailing stale start is not stored", not_stored([rec("log_pass"), rec("tool:stale")]))

# case 3: one more start is allowed after a stale start, and after a clean start
check("case 3 stale start gets one retry", bench.base_pending([rec("log_pass"), rec("tool:stale")]))

# case 4: a second stale start in a row stops the base (no third start)
check("case 4 second stale stops", not bench.base_pending([rec("tool:stale"), rec("tool:stale")]))

# case 5: a log_pass run then a failed run (not stale) stops the base
check("case 5 non-stale failure stops", not bench.base_pending([rec("log_pass"), rec("tool:fault")]))

print("base2 cases 5 bad %d" % bad)
sys.exit(1 if bad else 0)
