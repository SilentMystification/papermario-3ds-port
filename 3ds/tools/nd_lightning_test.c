/* KAMEKBOX: the pipeline state entries of src/effects/lightning.c. Types 0 to 2 draw the mesh after D_09003888 (prim colour, no depth
 * compare), types 3 to 5 after D_09003948 (depth compare). One entry for both drew the Kamek intro lightning (type 1 and 2) with the
 * state of the battle lightning. The test builds the two states with the gbi macros of those lists, reads the ND_PSO_DESC lines of the
 * source and compares combine words and render mode; both combines must also build as a two cycle plan. */
#include "ultra64.h"
#include "pm_gpu.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int desc_words(const char* src, const char* name, unsigned w[5]) {
    char key[64]; const char* p;
    snprintf(key, sizeof key, "ND_PSO_DESC(%s, ", name);
    p = strstr(src, key);
    if (!p) return 0;
    p += strlen(key);
    for (int i = 0; i < 5; i++) { char* e; w[i] = (unsigned)strtoul(p, &e, 16); if (e == p) return 0; p = e; while (*p == ',' || *p == ' ') p++; }
    return 1;
}

int main(void) {
    static char buf[1 << 17];
    FILE* f = fopen("src/effects/lightning.c", "rb");
    size_t n; Gfx g[4]; Gfx* p = g; int bad = 0;
    if (!f) { printf("FAIL lightning: no source\n"); return 1; }
    n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f);
    /* D_09003888 (types 0 to 2) and D_09003948 (types 3 to 5): gsDPSetCombineLERP and gsDPSetRenderMode of the asset lists */
    gDPSetCombineLERP(p++, 1, TEXEL0, PRIMITIVE, TEXEL0, TEXEL1, ENVIRONMENT, TEXEL1, TEXEL0, 0, 0, 0, COMBINED, COMBINED, 0, SHADE, 0);
    gDPSetRenderMode(p++, G_RM_PASS, G_RM_CLD_SURF2);
    gDPSetCombineLERP(p++, TEXEL0, 0, TEXEL0, 0, TEXEL1, ENVIRONMENT, TEXEL0, TEXEL0, 1, COMBINED, PRIMITIVE, COMBINED, COMBINED, 0, PRIMITIVE, 0);
    gDPSetRenderMode(p++, G_RM_PASS, G_RM_ZB_CLD_SURF2);
    {
        static const char* nm[2] = { "pe_lightning_281_w", "pe_lightning_281" };
        for (int t = 0; t < 2; t++) {
            unsigned w[5]; PmPlan pl;
            if (!desc_words(buf, nm[t], w)) { printf("FAIL lightning: %s missing\n", nm[t]); bad++; continue; }
            if (w[0] != g[2 * t].words.w0 || w[1] != g[2 * t].words.w1) { printf("FAIL lightning: %s combine %08x %08x want %08x %08x\n", nm[t], w[0], w[1], (unsigned)g[2 * t].words.w0, (unsigned)g[2 * t].words.w1); bad++; }
            if (w[3] != g[2 * t + 1].words.w1) { printf("FAIL lightning: %s render mode %08x want %08x\n", nm[t], w[3], (unsigned)g[2 * t + 1].words.w1); bad++; }
            if (((w[3] & 0x10u) != 0) != t) { printf("FAIL lightning: %s depth compare bit\n", nm[t]); bad++; }
            if (pm_comb_build(w[0], w[1], 1, 0, &pl) != 0) { printf("FAIL lightning: %s plan refused\n", nm[t]); bad++; }
        }
    }
    if (bad) return 1;
    printf("lightning ok (entries of types 0-2 and 3-5 match their lists)\n");
    return 0;
}
