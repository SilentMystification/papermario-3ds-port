#!/usr/bin/env python3
"""devlink.py IP [devupdate.py arguments...]
Waits up to 60 s for the console dev server (TCP 5050), then runs devupdate.py with --ip IP --transport dev and the arguments.
One connect try is no proof. This tool tries once per second for 60 s (DEVLINK_SECONDS), prints each failure reason once, then runs devupdate.py."""
import glob, os, socket, subprocess, sys, time
ip = sys.argv[1]
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
du = os.path.join(ROOT, "libs", "ctr-devkit", "devupdate", "devupdate.py")
if not os.path.exists(du):  # the main checkout has an empty submodule: use a worktree copy
    c = sorted(glob.glob(os.path.join(ROOT, "build3ds", "wt", "*", "libs", "ctr-devkit", "devupdate", "devupdate.py")))
    du = os.environ.get("DEVUPDATE_PY") or (c[0] if c else du)
end = time.time() + float(os.environ.get("DEVLINK_SECONDS", "60"))
last = ""
while True:
    try:
        socket.create_connection((ip, 5050), timeout=3).close()
        break
    except OSError as e:
        if str(e) != last:
            print("devlink: %s" % e, flush=True)
            last = str(e)
        try:
            u = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); u.sendto(b"x", (ip, 9)); u.close()
        except OSError:
            pass
        if time.time() > end:
            print("devlink: no dev server on %s:5050 after the wait" % ip)
            sys.exit(2)
        time.sleep(1)
sys.exit(subprocess.call([sys.executable, du, "--ip", ip, "--transport", "dev"] + sys.argv[2:]))
