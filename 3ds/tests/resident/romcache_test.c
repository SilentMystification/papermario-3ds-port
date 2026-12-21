/* romcache_test.c: host unit for STREAM2 (pm_romcache.c). Prints "romcache ok" or the failing checks.
 * The reader is a synthetic file in memory: every hit must equal the file bytes; sequential walks read whole slots. */
#include <stdio.h>
#include <string.h>

#include "pm_romcache.h"

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define FILE_BYTES (1u << 20)   /* 1 MB synthetic ROM */
static uint8_t file_img[FILE_BYTES];
static uint8_t slots[RC_MAX * 32u * 1024u];

typedef struct { uint32_t calls, small_calls, fail_addr; uint32_t pin_base; int pin_hits; } Probe;

static int reader(void* ctx, uint32_t addr, uint8_t* out, uint32_t n) {
    Probe* p = (Probe*)ctx;
    p->calls++;
    if (n < 32u * 1024u) p->small_calls++;
    if (addr == p->fail_addr) return -1;
    if (addr == p->pin_base) p->pin_hits++;
    if (addr + n > FILE_BYTES) return -1;
    memcpy(out, file_img + addr, n);
    return (int)n;
}

static uint32_t rng = 1u;
static uint32_t rnd(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

static void fill_file(void) {
    for (uint32_t i = 0; i < FILE_BYTES; i++) file_img[i] = (uint8_t)(rnd() ^ (i >> 5));
}

static void test_random(uint32_t slot, uint32_t nslots) {
    RomCache c;
    Probe p = { 0, 0, 0xFFFFFFFFu, 0xFFFFFFFFu, 0 };
    uint8_t buf[4096];
    int bad = 0;
    CHECK(rc_init(&c, slots, slot, nslots, FILE_BYTES, reader, &p) == 0, "init slot %u n %u", (unsigned)slot, (unsigned)nslots);
    for (uint32_t k = 0; k < 20000u; k++) {
        uint32_t n = 1u + rnd() % 4096u;
        uint32_t a = rnd() % (FILE_BYTES - n);
        CHECK(rc_read(&c, a, buf, n) == 0, "random read %u at %u failed", n, a);
        if (memcmp(buf, file_img + a, n) != 0) bad++;
    }
    CHECK(bad == 0, "random: %d reads differ from the file", bad);
    CHECK(c.hits + c.misses > 0 && c.misses > 0, "random: no misses counted");
    printf("romcache random slot %u KB x %u: 20000 reads equal the file, hits %u misses %u\n", (unsigned)(slot >> 10), (unsigned)nslots,
           (unsigned)c.hits, (unsigned)c.misses);
}

/* sequential walk: 4 KB reads from 0 to the end; every miss is one whole slot read, so the reader is never called with less than a slot
 * except for the last slot of the file */
static void test_sequential(uint32_t slot, uint32_t nslots) {
    RomCache c;
    Probe p = { 0, 0, 0xFFFFFFFFu, 0xFFFFFFFFu, 0 };
    uint8_t buf[4096];
    uint32_t a;
    int bad = 0;
    CHECK(rc_init(&c, slots, slot, nslots, FILE_BYTES, reader, &p) == 0, "seq init");
    for (a = 0; a < FILE_BYTES; a += 4096u) {
        CHECK(rc_read(&c, a, buf, 4096u) == 0, "seq read at %u failed", (unsigned)a);
        if (memcmp(buf, file_img + a, 4096u) != 0) bad++;
    }
    CHECK(bad == 0, "sequential: %d reads differ", bad);
    CHECK(p.calls == FILE_BYTES / slot, "sequential: %u reader calls, want %u", (unsigned)p.calls, (unsigned)(FILE_BYTES / slot));
    CHECK(p.small_calls == 0, "sequential: %u reads below the slot size", (unsigned)p.small_calls);
    printf("romcache sequential slot %u KB: %u reads of %u KB each, all equal the file\n", (unsigned)(slot >> 10), (unsigned)p.calls,
           (unsigned)(slot >> 10));
}

/* hot range: a pinned slot is never evicted, its bytes stay and the reader is not called for it again */
static void test_pin(void) {
    RomCache c;
    Probe p = { 0, 0, 0xFFFFFFFFu, 0x40000u, 0 };
    uint8_t buf[256];
    uint32_t k;
    int bad = 0;
    CHECK(rc_init(&c, slots, 32u * 1024u, 4, FILE_BYTES, reader, &p) == 0, "pin init");
    CHECK(rc_pin(&c, 0x40000u) == 0, "pin load");
    CHECK(rc_pin(&c, 0x50000u) == 0, "second pin load");
    CHECK(rc_pin(&c, 0x60000u) == 0, "third pin of four slots");
    CHECK(rc_pin(&c, 0x70000u) == -1, "a fourth pin must fail (one slot stays free)");
    p.pin_hits = 0;
    for (k = 0; k < 5000u; k++) {
        uint32_t a = rnd() % (FILE_BYTES - 256u);
        CHECK(rc_read(&c, a, buf, 256u) == 0, "pin walk read failed");
        if (memcmp(buf, file_img + a, 256u) != 0) bad++;
    }
    for (k = 0; k < 256u; k++) {
        CHECK(rc_read(&c, 0x40000u + k * 128u, buf, 256u) == 0, "pinned read");
        if (memcmp(buf, file_img + 0x40000u + k * 128u, 256u) != 0) bad++;
    }
    CHECK(bad == 0, "pin: %d reads differ", bad);
    CHECK(p.pin_hits == 0, "pin: pinned slot read %d times after the pin", p.pin_hits);
    /* STREAM5: a song change unpins: a slot can be pinned again afterwards */
    rc_unpin_all(&c);
    CHECK(rc_pin(&c, 0x70000u) == 0, "pin after rc_unpin_all failed");
    printf("romcache pin: 3 pinned slots of 32 KB held through 5000 random reads, reader not called for them\n");
}

static void test_errors(void) {
    RomCache c;
    Probe p = { 0, 0, 0x20000u, 0xFFFFFFFFu, 0 };
    uint8_t buf[64];
    CHECK(rc_init(&c, slots, 3000u, 4, FILE_BYTES, reader, &p) == -1, "non power of two slot accepted");
    CHECK(rc_init(&c, slots, 32768u, 0, FILE_BYTES, reader, &p) == -1, "zero slots accepted");
    CHECK(rc_init(&c, slots, 32768u, 4, FILE_BYTES, reader, &p) == 0, "init");
    CHECK(rc_read(&c, FILE_BYTES - 8u, buf, 16u) == -1, "read past the end accepted");
    CHECK(rc_read(&c, 0x20000u, buf, 16u) == -1, "failed slot read reported as ok");
    CHECK(rc_read(&c, 0x20000u, buf, 16u) == -1, "failed slot read on second try");
    CHECK(rc_read(&c, 0x100u, buf, 16u) == 0 && memcmp(buf, file_img + 0x100u, 16u) == 0, "read after a failed slot");
    printf("romcache errors: bad init, read past the end and a failed slot read are refused\n");
}

int main(void) {
    fill_file();
    test_random(32u * 1024u, 4);
    test_random(128u * 1024u, 3);
    test_sequential(32u * 1024u, 4);
    test_sequential(256u * 1024u, 2);
    test_pin();
    test_errors();
    if (fails) { printf("romcache FAILED: %d checks\n", fails); return 1; }
    printf("romcache ok\n");
    return 0;
}
