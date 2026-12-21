/* ASSETS S9: ROM auto-find (see pm_romfind.h). The region rows are data: a version is used only when accepted is 1. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "pm_romfind.h"

/* US 1.0 (NMQE): the version the game is built for (rom_remap.h, splat.yaml). The sha1 rows are the checksum.sha1 of each region. */
const PmRomRegion pm_rom_regions[] = {
    { "us", 0x02800000ULL, 0x0244636Cu, 1, "3837f44cda784b466c9a2d99df70d77c322b97a0" },
    { "pal", 0ULL, 0u, 0, "2111d39265a317414d359e35a7d971c4dfa5f9e1" },
    { "jp", 0ULL, 0u, 0, "b9cca3ff260b9ff427d981626b82f96de73586d3" },
    { "ique", 0ULL, 0u, 0, "5c724685085eba796537573dd6f84aaddedc8582" },
};
const unsigned pm_rom_regions_n = sizeof(pm_rom_regions) / sizeof(pm_rom_regions[0]);

unsigned pm_romfind_fnv(const unsigned char* p, size_t n) {
    unsigned h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

int pm_romfind_match(const PmRomCand* c, const PmRomRegion* r) {
    if (!r->accepted) return 0;
    return c->size == r->size && c->magic == PM_ROMFIND_MAGIC && c->head_fnv == r->head_fnv;
}

int pm_romfind_pick(const PmRomCand* c, unsigned n, const PmRomRegion* tab, unsigned tn, unsigned* region) {
    for (unsigned i = 0; i < n; i++) {
        for (unsigned k = 0; k < tn; k++) {
            if (pm_romfind_match(&c[i], &tab[k])) {
                if (region) *region = k;
                return (int)i;
            }
        }
    }
    return -1;
}

PmRomCand pm_romfind_cand(unsigned long long size, const unsigned char* head) {
    PmRomCand c;
    c.size = size;
    c.magic = ((unsigned)head[0] << 24) | ((unsigned)head[1] << 16) | ((unsigned)head[2] << 8) | (unsigned)head[3];
    c.head_fnv = pm_romfind_fnv(head, PM_ROMFIND_HEAD_BYTES);
    return c;
}

/* Reads the first PM_ROMFIND_HEAD_BYTES of a file. Returns 1 and the candidate, or 0 when the file is too small or unreadable. */
static int cand_of_file(const char* path, unsigned long long size, PmRomCand* out) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    unsigned char* head = (unsigned char*)malloc(PM_ROMFIND_HEAD_BYTES);
    int ok = 0;
    if (head && fread(head, 1, PM_ROMFIND_HEAD_BYTES, f) == PM_ROMFIND_HEAD_BYTES) {
        *out = pm_romfind_cand(size, head);
        ok = 1;
    }
    free(head);
    fclose(f);
    return ok;
}

int pm_rom_find_in_dir(const char* dir, char* out, size_t outn) {
    DIR* d = opendir(dir);
    if (!d) return 0;
    struct dirent* e;
    int found = 0;
    while (!found && (e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        char path[300];
        if (snprintf(path, sizeof(path), "%s/%s", dir, e->d_name) >= (int)sizeof(path)) continue;
        struct stat st;
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        /* only a file with the size of an accepted region is read (no 40 MB read for a save or a picture) */
        int size_ok = 0;
        for (unsigned k = 0; k < pm_rom_regions_n; k++)
            if (pm_rom_regions[k].accepted && (unsigned long long)st.st_size == pm_rom_regions[k].size) size_ok = 1;
        if (!size_ok) continue;
        PmRomCand c;
        if (!cand_of_file(path, (unsigned long long)st.st_size, &c)) continue;
        if (pm_romfind_pick(&c, 1, pm_rom_regions, pm_rom_regions_n, NULL) == 0) {
            if (strlen(path) + 1 > outn) continue;
            strcpy(out, path);
            found = 1;
        }
    }
    closedir(d);
    return found;
}
