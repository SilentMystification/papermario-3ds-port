/* ASSETS S9: the lite build finds the ROM in the user ROM folder by itself (no setting). The region table lists every ROM version;
 * a region is used only when accepted is 1 (the game's asset ranges and offsets are the ones of that version). The check is the one
 * of pm_os.c: size, big-endian z64 magic, FNV-1a of the first ROM_HEAD_BYTES bytes. The pure functions are host tested
 * (3ds/tools/pm_romfind_test.c); pm_rom_find_in_dir reads the folder on the console. */
#ifndef PM_ROMFIND_H
#define PM_ROMFIND_H

#include <stddef.h>

#define PM_ROMFIND_HEAD_BYTES 0x10000u /* same as ROM_HEAD_BYTES in pm_os.c */
#define PM_ROMFIND_MAGIC 0x80371240u   /* big-endian z64 header word */

typedef struct {
    const char* name;
    unsigned long long size; /* ROM file size in bytes */
    unsigned head_fnv;       /* FNV-1a of the first PM_ROMFIND_HEAD_BYTES bytes */
    int accepted;            /* 1: the game runs this version; 0: listed only (sha1 known, not supported yet) */
    const char* sha1;        /* ver/<region>/checksum.sha1 */
} PmRomRegion;

/* One file of the ROM folder: its size and the header facts (magic word and head FNV). */
typedef struct {
    unsigned long long size;
    unsigned magic;
    unsigned head_fnv;
} PmRomCand;

extern const PmRomRegion pm_rom_regions[];
extern const unsigned pm_rom_regions_n;

/* FNV-1a 32 bit, the hash of pm_os.c (h = (h ^ b) * 16777619). */
unsigned pm_romfind_fnv(const unsigned char* p, size_t n);
/* 1 when the candidate is the accepted region r (size, magic and head FNV all equal). */
int pm_romfind_match(const PmRomCand* c, const PmRomRegion* r);
/* Index of the first candidate that matches an accepted region (region index in *region), or -1. */
int pm_romfind_pick(const PmRomCand* c, unsigned n, const PmRomRegion* tab, unsigned tn, unsigned* region);
/* Reads the header facts of one file (head must hold PM_ROMFIND_HEAD_BYTES bytes read from the start). */
PmRomCand pm_romfind_cand(unsigned long long size, const unsigned char* head);
/* Scans the folder dir for a ROM of an accepted region. On success writes "dir/<file>" into out and returns 1. */
int pm_rom_find_in_dir(const char* dir, char* out, size_t outn);

#endif
