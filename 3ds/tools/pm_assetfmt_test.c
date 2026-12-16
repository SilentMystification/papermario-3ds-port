/* pm_assetfmt_test.c: host test of the manifest and the redo rule (pm_assetfmt.h, ASSETS S7).
 * Seeds are text manifests in memory (no file). Checks: a current manifest redoes nothing; a stale format number redoes that item
 * only; a missing item line redoes that item only; a different ROM FNV, a missing manifest, a manifest without a rom line, or an
 * out-of-range item redo as the rule says. Usage: pm_assetfmt_test (no arguments). Exit 1 on any fail. */
#include <stdio.h>
#include <string.h>
#include "pm_assetfmt.h"

static int fails;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s (line %d)\n", msg, __LINE__); fails++; } } while (0)

/* builds the seed text: a rom line with fnv and one item line per item at the current format, except item skip (not written)
 * and item stale (written with format stale_fmt) */
static void seed(char* buf, size_t cap, uint32_t fnv, int skip, int stale, unsigned stale_fmt) {
    size_t n = 0;
    n += (size_t)snprintf(buf + n, cap - n, "rom 0x%08lx\r\n", (unsigned long)fnv);
    for (int i = 0; i < PM_ASSET_ITEMS; i++) {
        if (i == skip) continue;
        unsigned f = (i == stale) ? stale_fmt : (unsigned)pm_assetfmt_cur(i);
        n += (size_t)snprintf(buf + n, cap - n, "item %d %u\n", i, f);
    }
}

static void expect_only(const PmAssetManifest* m, uint32_t fnv, int only, const char* what) {
    for (int i = 0; i < PM_ASSET_ITEMS; i++) {
        int want = (i == only);
        if (only == -1) want = 1;           /* all items redo; -2 means none */
        int got = pm_assetfmt_redo(m, fnv, i);
        if (got != want) { printf("FAIL %s: item %d redo %d want %d\n", what, i, got, want); fails++; }
    }
}

int main(void) {
    char buf[512];
    PmAssetManifest m;
    const uint32_t fnv = 0x1234ABCDu;

    /* the format table: every item has a number, and the item range is checked */
    for (int i = 0; i < PM_ASSET_ITEMS; i++) CHECK(pm_assetfmt_cur(i) != 0, "cur item has a format number");
    CHECK(pm_assetfmt_cur(-1) == 0 && pm_assetfmt_cur(PM_ASSET_ITEMS) == 0, "cur out of range is 0");

    /* current manifest: nothing redone */
    seed(buf, sizeof buf, fnv, -1, -1, 0);
    CHECK(pm_assetfmt_parse(buf, &m) == 1, "parse current: valid");
    CHECK(m.rom_fnv == fnv, "parse current: rom fnv");
    expect_only(&m, fnv, -2, "current manifest");

    /* stale number on item 3: that item only */
    seed(buf, sizeof buf, fnv, -1, PM_ASSET_GFXTAB, (unsigned)pm_assetfmt_cur(PM_ASSET_GFXTAB) + 1);
    CHECK(pm_assetfmt_parse(buf, &m) == 1, "parse stale: valid");
    expect_only(&m, fnv, PM_ASSET_GFXTAB, "stale format on item 3");

    /* missing item line: that item only */
    seed(buf, sizeof buf, fnv, PM_ASSET_IMGFX, -1, 0);
    CHECK(pm_assetfmt_parse(buf, &m) == 1, "parse missing item: valid");
    expect_only(&m, fnv, PM_ASSET_IMGFX, "missing item line");

    /* a zero format number is a missing item */
    seed(buf, sizeof buf, fnv, -1, PM_ASSET_PSO, 0);
    CHECK(pm_assetfmt_parse(buf, &m) == 1, "parse zero fmt: valid");
    expect_only(&m, fnv, PM_ASSET_PSO, "zero format number");

    /* a different ROM FNV: every item redone */
    seed(buf, sizeof buf, fnv, -1, -1, 0);
    CHECK(pm_assetfmt_parse(buf, &m) == 1, "parse for fnv change: valid");
    expect_only(&m, fnv ^ 1u, -1, "ROM FNV differs");

    /* no manifest (NULL, or the text had no rom line): every item redone */
    expect_only(NULL, fnv, -1, "NULL manifest");
    CHECK(pm_assetfmt_parse("item 0 1\nitem 1 1\n", &m) == 0, "no rom line: not valid");
    expect_only(&m, fnv, -1, "no rom line");
    CHECK(pm_assetfmt_parse("", &m) == 0, "empty text: not valid");
    expect_only(&m, fnv, -1, "empty text");

    /* out-of-range item: ignored, and the redo of a bad item number is 1 */
    seed(buf, sizeof buf, fnv, -1, -1, 0);
    strcat(buf, "item 99 1\n");
    CHECK(pm_assetfmt_parse(buf, &m) == 1, "parse out of range: valid");
    expect_only(&m, fnv, -2, "out of range item ignored");
    CHECK(pm_assetfmt_redo(&m, fnv, -1) == 1 && pm_assetfmt_redo(&m, fnv, PM_ASSET_ITEMS) == 1, "redo of bad item is 1");

    /* words after the rom and item lines and numbers with a bad digit do not change the result */
    CHECK(pm_assetfmt_parse("rom 1234abcd item 0 1 junk\n item 1 1x\n", &m) == 1, "parse junk: valid");
    CHECK(m.rom_fnv == 0x1234abcdu && m.fmt[0] == 1 && m.fmt[1] == 0, "parse junk: fields");

    if (fails) { printf("pm_assetfmt_test FAIL %d\n", fails); return 1; }
    printf("pm_assetfmt_test ok (%d items)\n", PM_ASSET_ITEMS);
    return 0;
}
