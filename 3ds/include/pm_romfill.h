/* ASSETS S4: fill the ROM asset arrays of the lite build at boot. The table pm_romfill_tab (romfill_tab.c, made by
 * 3ds/tools/romfill_gen.py) holds {symbol, ROM offset, size, kind}; pm_romfill_dst (romfill_dst.c, lite build only) holds the arrays.
 * The reader returns a pointer to len raw big-endian ROM bytes at addr, or NULL (the game passes pm_rom_ptr). */
#ifndef PM_ROMFILL_H
#define PM_ROMFILL_H

#define PM_ROMFILL_VTX 0 /* Vtx array: per 16 bytes, the first 12 bytes are six big-endian u16 (swapped), the last 4 are bytes */
#define PM_ROMFILL_RAW 1 /* copy as is (INCLUDE_IMG and INCLUDE_PAL binaries) */

typedef struct {
    const char* sym;
    unsigned off, size;
    int kind;
    unsigned blob; /* offset of the row's raw ROM bytes in the lite rom.pak fill blob (rom_pack.py --fill) */
} PmRomFillEnt;

typedef const unsigned char* (*PmRomFillRd)(unsigned addr, unsigned len);

extern const PmRomFillEnt pm_romfill_tab[];
extern const unsigned pm_romfill_n;
extern const unsigned pm_romfill_blob_bytes; /* size of the fill blob appended to the packed image of the lite rom.pak */
extern void* const pm_romfill_dst[]; /* lite build only */

/* 0 = filled, 1 = unknown kind or size not a multiple of 16 for a Vtx array, 2 = the reader gave no bytes. */
int pm_romfill_one(const PmRomFillEnt* e, void* dst, PmRomFillRd rd);
/* Fills every row into dst[i]; returns the number of rows that failed (0 = all filled). */
unsigned pm_romfill_all(const PmRomFillEnt* tab, unsigned n, void* const* dst, PmRomFillRd rd);
/* The lite boot does not keep the 1.2 MB of asset ranges in the resident ROM (the RAM margin is too small). It reads each row's raw ROM bytes
 * straight into its array: from the fill blob of rom.pak (base = packed image size, by_blob 1) or from the SD ROM (base 0, by_blob 0). The
 * conversion is in place. Returns the number of failed rows. f is a FILE*. */
unsigned pm_romfill_stream(void* f, unsigned base, int by_blob, const PmRomFillEnt* tab, unsigned n, void* const* dst);
void pm_romfill_conv(int kind, void* dst, unsigned size); /* in place: raw ROM bytes to the array bytes */
unsigned pm_romfill_fnv(const void* p, unsigned n); /* FNV-1a 32 bit, the hash of pm_os.c */

#endif
