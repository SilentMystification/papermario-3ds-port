# CONSOLEQ1C: the kit queue matcher (libs/ctr-devkit/devupdate/queue.c, re_search) must end a queue entry on its until line.
# Feeds the console entry log (3ds/tests/consoleq_entry_previous.log: a timeout run whose log holds "shot 23 frame 280") line by line.
# Seeded fault: the same log without the frame-280 lines must give until=0. \b must not match "frame 2801".
set -u
Q=libs/ctr-devkit/devupdate/queue.c
S=3ds/tests/consoleq_entry_previous.log
U='shot \d+ frame 280\b'
[ -f "$Q" ] && [ -f "$S" ] || { echo "consoleq_until: skipped (no libs/ctr-devkit checkout or $S)"; exit 0; }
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
gcc -std=c99 -Wall -Werror -Wno-unused-function -I"$T" -o "$T/m" "$T/main.c" || { echo "consoleq_until: matcher build failed"; exit 1; }
got=$("$T/m" "$U" "$S") || { echo "consoleq_until: matcher run failed"; exit 1; }
case "$got" in until=1*) ;; *) echo "consoleq_until: entry log does not end the entry: $got"; exit 1;; esac
grep -v "frame 280" "$S" > "$T/seed.log"
bad=$("$T/m" "$U" "$T/seed.log")
case "$bad" in until=0*) ;; *) echo "consoleq_until: seeded fault gave: $bad"; exit 1;; esac
printf 'shot 23 frame 2801\n' > "$T/b.log"
b=$("$T/m" "$U" "$T/b.log")
case "$b" in until=0*) ;; *) echo "consoleq_until: \\b matched frame 2801: $b"; exit 1;; esac
echo "consoleq_until ok ($got)"
