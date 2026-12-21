# CONSOLEQ1C: the kit queue matcher (libs/ctr-devkit/devupdate/queue.c, re_search) must end a queue entry on its until line.
# HOSTTIER: fast
# Feeds the console entry log (3ds/tests/consoleq_entry_previous.log: a timeout run whose log holds "shot 23 frame 280") line by line.
# Seeded fault: the same log without the frame-280 lines must give until=0. \b must not match "frame 2801".
set -u
Q=libs/ctr-devkit/devupdate/queue.c
S=3ds/tests/consoleq_entry_previous.log
U='shot \d+ frame 280\b'
[ -f "$Q" ] && [ -f "$S" ] || { echo "consoleq_until: missing $Q or $S"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
awk '/A small regular-expression matcher/{on=1} /^static uint64_t now_ms/{on=0} on' "$Q" > "$T/re.inc"
[ -s "$T/re.inc" ] || { echo "consoleq_until: matcher not found in $Q"; exit 1; }
cat > "$T/main.c" <<'CEOF'
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "re.inc"
int main(int argc, char** argv) {
    FILE* f = fopen(argv[2], "r");
    char line[1024];
    int hit = 0, lines = 0;
    if (f == NULL || !re_valid(argv[1])) { return 2; }
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        lines++;
        if (re_search(argv[1], line)) { hit++; }
    }
    fclose(f);
    printf("until=%d lines=%d\n", hit > 0, hit);
    return 0;
}
CEOF
sh 3ds/tools/hostlink.sh -std=c99 -Wall -Werror -Wno-unused-function -I"$T" -o "$T/m" "$T/main.c" || { echo "consoleq_until: matcher build failed"; exit 1; }
got=$("$T/m" "$U" "$S") || { echo "consoleq_until: matcher run failed"; exit 1; }
case "$got" in until=1*) ;; *) echo "consoleq_until: entry log does not end the entry: $got"; exit 1;; esac
grep -v "frame 280" "$S" > "$T/seed.log"
bad=$("$T/m" "$U" "$T/seed.log")
case "$bad" in until=0*) ;; *) echo "consoleq_until: seeded fault gave: $bad"; exit 1;; esac
printf 'shot 23 frame 2801\n' > "$T/b.log"
b=$("$T/m" "$U" "$T/b.log")
case "$b" in until=0*) ;; *) echo "consoleq_until: \\b matched frame 2801: $b"; exit 1;; esac
# CONSOLEQ1D: the until as the manifest writer leaves it (json.dump escapes each backslash: "shot \\d+ frame 280\\b").
# devupdate.py load_manifest decodes it to one backslash per \d and \b. The matcher gets the decoded text only.
# The console drain (pm_log.c QHOOK) hands the body after the "#<seq> " prefix. The #155 line carries the prefix.
J='shot \\d+ frame 280\\b'
D=$(printf '%s' "$J" | sed 's/\\\\/\\/g')
[ "$D" = "$U" ] || { echo "consoleq_until: manifest decode gave [$D]"; exit 1; }
pre=$(grep "^#155 " "$S" | head -1)
[ -n "$pre" ] || { echo "consoleq_until: no #155 line in $S"; exit 1; }
body=$(printf '%s\n' "$pre" | sed 's/^#[0-9]* //')
printf '%s\n' "$body" > "$T/body.log"
p=$("$T/m" "$D" "$T/body.log")
case "$p" in until=1*) ;; *) echo "consoleq_until: prefixed #155 body does not match: $p"; exit 1;; esac
q=$("$T/m" "$J" "$T/body.log")
case "$q" in until=0*) ;; *) echo "consoleq_until: undecoded manifest until matched: $q"; exit 1;; esac
# CONSOLEQ1D stat line: stat_format (queue.c, between the STATFMT markers) on sample values, exact bytes. The last lines are cut at 60.
F=$(awk '/STATFMT-BEGIN/{on=1} on{print} /STATFMT-END/{on=0}' "$Q")
[ -n "$F" ] || { echo "consoleq_until: no STATFMT block in $Q"; exit 1; }
{ printf '#include <stdio.h>\n#include <string.h>\n#include <stddef.h>\n'; printf '%s\n' "$F"; cat <<'SEOF'
int main(void) {
    char out[400], lng[100];
    const char* u = "shot \\d+ frame 280\\b";
    stat_format(out, sizeof out, "pass", u, (unsigned)strlen(u), 7, 160, 158, "shot 22 frame 280", "shot 23 frame 280", 3, 1);
    puts(out);
    memset(lng, 'x', 99);
    lng[99] = '\0';
    stat_format(out, sizeof out, "f150", u, (unsigned)strlen(u), 7, 150, 140, lng, "", 0, 0);
    puts(out);
    return 0;
}
SEOF
} > "$T/stat.c"
sh 3ds/tools/hostlink.sh -std=c99 -Wall -Werror -Wno-unused-function -o "$T/s" "$T/stat.c" || { echo "consoleq_until: stat_format build failed"; exit 1; }
"$T/s" > "$T/stat.out" || { echo "consoleq_until: stat_format run failed"; exit 1; }
want1='[QUEUE] stat pass n=7 until="shot \d+ frame 280\b" ulen=20 passed=160 compared=158 last="shot 22 frame 280" "shot 23 frame 280" drops=3 abandoned=1'
x60=$(printf '%060d' 0 | tr 0 x)
want2='[QUEUE] stat f150 n=7 until="shot \d+ frame 280\b" ulen=20 passed=150 compared=140 last="'"$x60"'" "" drops=0 abandoned=0'
[ "$(sed -n 1p "$T/stat.out")" = "$want1" ] || { echo "consoleq_until: stat line 1 is [$(sed -n 1p "$T/stat.out")]"; exit 1; }
[ "$(sed -n 2p "$T/stat.out")" = "$want2" ] || { echo "consoleq_until: stat line 2 is [$(sed -n 2p "$T/stat.out")]"; exit 1; }
echo "consoleq_until ok ($got)"
