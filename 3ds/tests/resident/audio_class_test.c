/* audio_class_test.c: BUDGET3. Reads the audio hot/cold list (audio_class.tsv) and checks its shape.
 * Prints "audio class ok" or the failing lines. Hot items are loaded at boot and never evicted (pm_resident PR_HOT);
 * cold items load on their trigger and may stream. The list is the code read, not a guess (see the file header).
 */
#include <stdio.h>
#include <string.h>

int main(int argc, char** argv) {
    FILE* f;
    char line[512];
    int hot = 0, cold = 0, bad = 0, lineno = 0;
    static char groups[64][40];
    int ng = 0, i;
    if (argc < 2) { printf("audio class FAIL: usage: audio_class_test FILE\n"); return 1; }
    f = fopen(argv[1], "r");
    if (!f) { printf("audio class FAIL: cannot open %s\n", argv[1]); return 1; }
    while (fgets(line, sizeof line, f)) {
        char cls[16], grp[40], loader[200], when[200];
        size_t n = strlen(line);
        lineno++;
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (n == 0 || line[0] == '#') continue;
        /* four tab-separated fields: split at the first three tabs */
        {
            char* fld[4];
            char* p = line;
            int k, ok = 1;
            for (k = 0; k < 4 && ok; k++) {
                fld[k] = p;
                if (k < 3) {
                    p = strchr(p, '\t');
                    if (!p) ok = 0;
                    else *p++ = 0;
                }
            }
            if (!ok) { printf("audio class FAIL line %d: need 4 tab-separated fields\n", lineno); bad++; continue; }
            snprintf(cls, sizeof cls, "%s", fld[0]);
            snprintf(grp, sizeof grp, "%s", fld[1]);
            snprintf(loader, sizeof loader, "%s", fld[2]);
            snprintf(when, sizeof when, "%s", fld[3]);
        }
        if (strcmp(cls, "hot") == 0) hot++;
        else if (strcmp(cls, "cold") == 0) cold++;
        else { printf("audio class FAIL line %d: class '%s' is not hot or cold\n", lineno, cls); bad++; continue; }
        if (!loader[0] || !when[0]) { printf("audio class FAIL line %d (%s): loader and trigger must be given\n", lineno, grp); bad++; }
        for (i = 0; i < ng; i++) if (strcmp(groups[i], grp) == 0) { printf("audio class FAIL line %d: group %s listed twice\n", lineno, grp); bad++; }
        if (ng < 64) snprintf(groups[ng++], sizeof groups[0], "%s", grp);
    }
    fclose(f);
    if (hot != 5) { printf("audio class FAIL: %d hot groups, want 5 (boot set: INIT, BK headers, SEF, PER, PRG)\n", hot); bad++; }
    if (cold != 5) { printf("audio class FAIL: %d cold groups, want 5 (songs, song reload, ambient, aux banks, samples)\n", cold); bad++; }
    if (bad) { printf("audio class FAIL: %d problems\n", bad); return 1; }
    printf("audio class ok: %d hot (boot, never evicted), %d cold (on trigger)\n", hot, cold);
    return 0;
}
