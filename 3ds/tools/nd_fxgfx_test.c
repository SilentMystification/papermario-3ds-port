/* QTMBUF host test: the effect graphics cache (3ds/src/pm_fxgfx.c) with stubs for the ROM, walker and texture cache. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

unsigned pm_frame_n;
static int rom_plain_ok = 1;
static unsigned rom_reads, waits, invals;
static const void* inval_p[64];
static unsigned inval_n[64];
static unsigned char rom[0x60000];

int pm_rom_plain(unsigned a, unsigned n) { (void)a; (void)n; return rom_plain_ok; }
const unsigned char* pm_rom_ptr(unsigned addr, unsigned len) {
    (void)len;
    rom_reads++;
    return rom + addr;
}
void pm_walk_read(const char* why, unsigned s) { (void)why; (void)s; waits++; }
unsigned pm_walk_stamp(void) { return 0; }
void pm_tex_invalidate(const void* ptr, unsigned size) {
    if (invals < 64) { inval_p[invals] = ptr; inval_n[invals] = size; }
    invals++;
}

void* pm_fxgfx_get(int idx, unsigned a, unsigned b);
int pm_fxgfx_put(const void* g);
void pm_fxgfx_idle_all(void);

static int bad;
#define CHECK(c) do { if (!(c)) { bad++; printf("fxgfx FAIL line %d: %s\n", __LINE__, #c); } } while (0)

#define A 0x1000u
#define N 12912u
#define B (A + N)

int main(void) {
    unsigned i;
    unsigned r0, w0, i0;
    void *p0, *p1, *p2, *p10, *again;
    static int foreign;

    for (i = 0; i < sizeof rom; i++) rom[i] = (unsigned char)(i * 7u + 3u);

    /* case 1: first get copies from the ROM once, waits once, invalidates once, 16-aligned, bytes equal */
    r0 = rom_reads; w0 = waits; i0 = invals;
    p0 = pm_fxgfx_get(0, A, B);
    CHECK(p0 != NULL);
    CHECK(rom_reads - r0 == 1);
    CHECK(waits - w0 == 1);
    CHECK(invals - i0 == 1);
    CHECK(p0 != NULL && ((unsigned long)p0 & 15u) == 0);
    CHECK(p0 != NULL && memcmp(p0, rom + A, N) == 0);
    CHECK(invals > 0 && inval_p[0] == p0 && inval_n[0] == N);

    /* case 2: second get of the same range makes no ROM read, no wait, no invalidate, and returns the same pointer */
    r0 = rom_reads; w0 = waits; i0 = invals;
    again = pm_fxgfx_get(0, A, B);
    CHECK(again == p0);
    CHECK(rom_reads - r0 == 0);
    CHECK(waits - w0 == 0);
    CHECK(invals - i0 == 0);

    /* case 3: put returns 1 for an owned copy and 0 for a foreign pointer */
    CHECK(pm_fxgfx_put(p0) == 1);
    CHECK(pm_fxgfx_put(&foreign) == 0);
    CHECK(pm_fxgfx_put(NULL) == 0);
    /* the copy is idle again; a get of it is still a hit */
    again = pm_fxgfx_get(0, A, B);
    CHECK(again == p0);
    CHECK(rom_reads == 1);
    pm_fxgfx_idle_all();
    CHECK(pm_fxgfx_put(p0) == 1);

    /* case 4: the cap. Entry 1 is idle from step 0, entry 2 from step 3. At step 4 entry 1 is the oldest idle of age >= 2. */
    pm_frame_n = 0;
    p1 = pm_fxgfx_get(1, A, B);
    CHECK(pm_fxgfx_put(p1) == 1);
    pm_frame_n = 3;
    p2 = pm_fxgfx_get(2, A, B);
    CHECK(pm_fxgfx_put(p2) == 1);
    pm_frame_n = 4;
    for (i = 3; i <= 9; i++) CHECK(pm_fxgfx_get((int)i, A, B) != NULL); /* 0 busy, 3..9 busy: 9 copies */
    CHECK(pm_fxgfx_get(0, A, B) == p0); /* entry 0 is busy from case 3 onward */
    i0 = invals;
    p10 = pm_fxgfx_get(10, A, B); /* 11 copies would be 142032 bytes, over 131072: entry 1 goes */
    CHECK(p10 != NULL);
    CHECK(invals - i0 == 2);
    CHECK(inval_p[i0] == p1 && inval_n[i0] == N);
    CHECK(inval_p[i0 + 1] == p10 && inval_n[i0 + 1] == N);
    /* a younger idle entry (entry 2, age 1) and the busy entry 0 stay */
    r0 = rom_reads;
    CHECK(pm_fxgfx_get(2, A, B) == p2);
    CHECK(pm_fxgfx_get(0, A, B) == p0);
    CHECK(rom_reads == r0);

    /* case 5: a range that is not plain gives NULL and no ROM read */
    rom_plain_ok = 0;
    r0 = rom_reads;
    CHECK(pm_fxgfx_get(20, A, B) == NULL);
    CHECK(rom_reads == r0);
    rom_plain_ok = 1;

    if (bad) { printf("fxgfx FAIL %d checks\n", bad); return 1; }
    printf("fxgfx ok\n");
    return 0;
}
