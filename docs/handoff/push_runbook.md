# Push runbook (one page, edit in place). Every agent reads this before a console push. No guessing.

## Facts
- Consoles: O3DS 192.168.1.170 (`o`), N3DS 192.168.1.224 (`n`), O3DS XL 192.168.1.131 (give `-ip 192.168.1.131`, target `o`).
- The netloader broadcast probe does NOT reach the consoles from this PC. go.ps1 uses the address above, so no probe runs.
- The user opens the netloader. The user's word "ready" is a fact. A probe, ping or send failure is never a console state.
- `go.ps1 push` builds unless `-NoBuild`. A build runs only when build3ds/pm_3ds.3dsx is stale. Never start a push while a build is needed.

## Order (the user's rule)
1. Merge and build main (`sh 3ds/build.sh` as ONE background job, run directly, not in a subshell with `&`; wait for its notice). The 3dsx time and `build3ds/out/main_build*.done` show it.
2. Gate: `python 3ds/tools/binchk.py build3ds/pm_3ds.elf --file docs/handoff/push_strings.txt` prints `binchk OK`. Key check: `PM_LANE= PM_KEY_ONLY=1 sh 3ds/build.sh` equals `build3ds/build_key.txt`.
3. Push at once (step 4), with no question first. Only when the push log shows a connect or send failure, ask the user with AskUserQuestion: `Build <commit> ready. Is the netloader open on <console>?` (options: yes, push now / not yet), and push again on yes. Plain text is not a prompt for the user.
4. On the answer yes run the command below at once. Nothing else first. Never push without that word: the auto-mode classifier denies it.

## Commands (PowerShell, from the repo root, run in the background)
- A push starts detached (`PUSH STARTED pid N`) and reads the game log itself for -Seconds s. The game serves ONE log client: never start a second reader (livelog.py) while the push reads, the two kick each other off. At once start the harness background job `powershell -NoProfile -Command "Wait-Process -Id N -ErrorAction SilentlyContinue"`: its end is the notice. Then read the last complete window (the lines from the second to last `fps` line) in build3ds/out/push_o_<stamp>.txt. Perf runs use -Seconds 150 (about 3 windows after the boot window). Never end a turn with only `waiting for push`.
- Default push, game defaults, 75 s of live log: `powershell -NoProfile -File 3ds/go.ps1 push o -ip 192.168.1.170 -NoBuild -Seconds 75`
- Other consoles: `push n -NoBuild` (N3DS), `push o -ip 192.168.1.131 -NoBuild` (XL).
- Fault finding (debug log, bottom screen shows info): add `-Profile log`.
- Perf numbers (prof lines, bottom screen log OFF by design: conlevel=off): add `-Profile prof -GameDebug "warp=mac_01:0 pos=0:0:200"`.
- Profiles are the words of 3ds/tools/bench_defs.json "profiles" (prof, log, none). No profile = game defaults (loglevel 1: about 6 lines after boot).
- A scripted bench recipe: `python 3ds/tools/bench.py show <bench>` prints the command. Read the real command in the code, not its echo line.
- Before the user spends console time on a new scenario: `python 3ds/tools/capture_check.py --row <id> --proof "<lines>" <push game words>` once in Azahar (CLAUDE.md rule 3).

## Reading the result (never claim before the log shows it)
- Files: `build3ds/out/push_o_<time>.txt` (+ `.err`), `build3ds/hw_live_log_<last octet>.txt` (170, 224, 131), `build3ds/out/push_<ip>_<time>_aN.txt` (3dslink output).
- The launcher prints `PUSH STARTED` and exits. The push runs detached. Read `PUSH RESULT` in `push_o_<time>.txt`. `ok rc 0` = sent and log read.
- `Sending pm_3ds.3dsx, N bytes` and `N sent (P%)` = the transfer runs. Only this line means the console answered.
- The game replays the old SD file crash.txt at boot (`#PMFILE crash.txt`). Those `[CRASH]` blocks carry old build numbers: compare with the `#3 build <N>` line of the run.
- fps and stutter: `prof f<n> w<n> at` lines (prof profile only). Ingest: `python 3ds/tools/bench.py ingest build3ds/hw_live_log_<octet>.txt --bench <name> --host o3ds --build <N>`.

## Failure table
- Build of main fails at link with `undefined reference to pm_dev_line`, or a dev build has no server: `libs/ctr-devkit` is empty. Run `git submodule update --init libs/ctr-devkit` in the checkout (main and every worktree). The CMake step now stops with a FATAL_ERROR when a dev build finds the kit empty.
- `No route to host` / ARP INCOMPLETE / `Connection refused` on 5050: the user's word that the console works is fact. The fault is in the tool call or the command. Run `python3 3ds/tools/devlink.py <ip> <args>` (60 s retry), then read FTP port 5000 (`ftplib`, anonymous) for debug3ds.txt and log.txt. Refused = the console answers and the game listens on no port: read log.txt for `devupdate` and the `ctrdev` panel line. Never write a network cause.
- `no answer to the netloader broadcast from this PC`: the probe, not the console. Use go.ps1 `push o|n` (it passes -ip). Retry at once.
- `attempt 1: no response for 15s (console never answered)`: a 3dslink handshake timeout. The tool retries 3 times. Wait for attempt 2 and 3.
- `Connection to <ip> failed` three times, after an earlier push in the same session: the earlier game may still run on the console and no netloader listens. Tell the user that one fact. Push again when the user says so.
- `STALE 3DSX`: a source file changed after the build. Build first (step 1), then repeat steps 2 to 4.
- `NETLOADER REFUSED` / send below 100%: not enough free RAM in applet mode. See docs/handoff/test_catalog.md section C.
- `PUSH REFUSED: binchk`: the binary lacks merged code (push_strings.txt). Build main again.

## After the push
- Pull the SD log: `powershell -NoProfile -File 3ds/go.ps1 pull o -ip 192.168.1.170` (FTP).
- Put console findings into docs/handoff/verify_list.md. Never look at a screenshot (CLAUDE.md rule 2).

## FBI install of a CIA (first install, or recovery when the game has no devupdate server)
Tool: `python3 /home/andrew/Documents/GitHub/ttyd-3ds/tools/port3ds/fbi_install.py --ip <console ip> --cia <abs path of pm_3ds.cia>` (Python 3, standard library only; no powershell). The CIA is `build3ds/lane-<ROW>/pm_3ds.cia`. Check that its mtime is newer than the last commit and that the SMDH name is right (`python3 3ds/tools/smdh_dump.py`, read the tool for its arguments) before the user opens FBI.
- Console side (the user does this): quit the game to HOME, open FBI, Remote Install, "Receive URLs over the network". FBI listens on TCP 5000 and shows the console address. It stays in that screen until the transfer ends. The game is NOT running then, so the game has no part in this path: a game without devupdate does not matter.
- What the tool does: copies the CIA to a temp folder, serves it over HTTP on this PC's address on the route toward the console (port 8080, `--port` changes it), sends FBI the URL (4 byte big-endian length, then the URL, on TCP 5000) and waits until FBI closes the connection (a reset is normal). It prints `serving`, `URL sent`, then `served N of M bytes in K request(s): the file was fully requested`. Exit 0 only for a fully requested file.
- Run it in the foreground with a timeout of 600000 ms. Run it once. Read its output.
- After the install: the user starts the game from HOME. A dev build (PM_DEVKIT=1, the default) starts the devupdate server at once (3ds/src/pm_main.c dev_start; `devupdate=off` in sd:/3ds/PaperMario/debug3ds.txt turns it off). Then `devupdate.py --ip <ip> --transport dev log --crash|log|restart|push` works over port 5050. A release build (PM_DEVKIT=0) has no server.
### Failure table (FBI path)
- `FAIL: cannot reach FBI at <ip>:5000` with `No route to host` (errno 113): the console does not answer ARP: it is not on this Wi-Fi, or the console is asleep, or the game is running without a network (no socInit). Fix on the console: go to HOME, open FBI, Receive URLs. Check `ip neigh show <ip>`: FAILED or INCOMPLETE means no link-level answer. The user's word that the console is on the network is a fact: the cause is on the PC or console path (PC on the 5 GHz SSID while the console is 2.4 GHz only, access point client isolation, wrong IP). Never switch the PC's Wi-Fi without asking: it drops this session.
- `Connection refused`: FBI is open but not in "Receive URLs over the network" (it is in another menu), or another app owns port 5000 (the old netloader, an FTP server).
- `timeout`: FBI got the URL but did not fetch it. The PC address picked by `lan_address` is not the address the console reaches (Tailscale, a docker or virtual bridge). Check `ip route get <console ip>`: the `src` must be the Wi-Fi address on the console's subnet.
- `NOT fully requested` (exit 1): the transfer broke (Wi-Fi drop, the user cancelled in FBI, the PC firewall blocked 8080). Run the tool again. Use `--port` if 8080 is busy.
- FBI shows an install error: not enough free SD space for the title (FBI shows the size), or an install block by a damaged old title: delete the old title in FBI (Titles) and install again. The title ID is 000400000FD96000 (rsf/pm64.rsf, UNIQUE_ID 0xFD960).
- After the install the HOME banner still shows the old name or a number: the SMDH of the CIA was built before the name fix. Read the SMDH of the CIA with the tool above, rebuild (`sh 3ds/build.sh`; PM_DISC_ICON=1 for the chapter icon, build3ds/out/jingle_raw.raw for the jingle), install again.
