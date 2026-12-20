/* pm_assetfmt_redo.c: host helper for push_data.py. Runs the S7 redo rule of pm_assetfmt.h (the same C functions as the game).
 * Usage: pm_assetfmt_redo <manifest file or -> <rom fnv hex>
 * Prints "item <i> redo <0|1>" for every item. A manifest that cannot be read counts as no manifest (every item redo). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pm_assetfmt.h"

static char* read_all(const char* path) {
    FILE* f;
    long n;
    char* b;
    if (strcmp(path, "-") == 0) return NULL;
    f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    n = ftell(f);
    if (n < 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    b = malloc((size_t)n + 1);
    if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    b[n] = '\0';
    fclose(f);
    return b;
}

int main(int argc, char** argv) {
    PmAssetManifest m;
    char* text;
    unsigned long fnv;
    if (argc != 3) {
        fprintf(stderr, "usage: pm_assetfmt_redo <manifest file or -> <rom fnv hex>\n");
        return 2;
    }
    fnv = strtoul(argv[2], NULL, 16);
    text = read_all(argv[1]);
    if (text) pm_assetfmt_parse(text, &m);
    else m.valid = 0;
    for (int i = 0; i < PM_ASSET_ITEMS; i++) {
        printf("item %d redo %d\n", i, pm_assetfmt_redo(text ? &m : NULL, (uint32_t)fnv, i));
    }
    free(text);
    return 0;
}
