/* CULL9 task 1 host unit: the counters and the line format of nd_culrep.c on a fixed display list and three model draws.
 * Expected lines are exact. CULREP_SEED_FAULT changes one emitted count: the unit must fail then. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "nd_culrep.h"
#include "nd_fs.h"

static int bad;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL %s\n", msg); bad = 1; } } while (0)

int main(void) {
    /* list: TRI1, TRI2, TRI1, END -> 4 triangles */
    uint32_t l[8]; memset(l, 0, sizeof l);
    l[0] = (uint32_t)ND_FS_TRI1 << 24; l[2] = (uint32_t)ND_FS_TRI2 << 24; l[4] = (uint32_t)ND_FS_TRI1 << 24; l[6] = (uint32_t)ND_FS_END << 24;
    CHECK(culrep_raw_tris(l) == 4u, "raw_tris of the fixed list is 4");

    CulRepModel a; memset(&a, 0, sizeof a);
    a.serial = 1; a.id = 0x1000; a.grp = 1; a.listed = 4; a.emitted = 4; a.interp = 1; a.slot = -1; a.pal = -1;
    CHECK(culrep_flag(&a) == 0, "model A clean: not flagged");

    CulRepModel b = a; b.serial = 2; b.id = 0x2000; b.emitted = 3; b.drop_none = 1;
#ifdef CULREP_SEED_FAULT
    b.emitted = 4;
#endif
    CHECK(culrep_flag(&b) == 1, "model B short emit: flagged");
    char lb[256];
    CHECK(culrep_model_line(lb, sizeof lb, 60u, &b) > 0, "model B line fits");
    CHECK(strcmp(lb, "culrep m f60 serial 2 id 00002000 grp 1 listed 4 emitted 3 drop none 1 dead 0 other 0 slotfix 0 ringfail 0 ringfull 0 interp 1 tex 0 res 0 slot -1 pal -1") == 0, "model B line text");

    CulRepModel c = a; c.serial = 3; c.id = 0x3000; c.tex = 1; c.res = 0; c.slot = 7;
    CHECK(culrep_flag(&c) == 1, "model C texture miss: flagged");

    CulRepModel d = a; d.serial = 4; d.id = 0x4000; d.deadslot = 2; d.interp = 2;
    CHECK(culrep_flag(&d) == 1, "model D dead slot and no pair: flagged");
    CHECK(culrep_flag(&a) == 0, "model A still clean after the new fields");

    CulRepSum s; memset(&s, 0, sizeof s);
    culrep_sum_add(&s, &a); culrep_sum_add(&s, &b); culrep_sum_add(&s, &c);
    CHECK(s.models == 3 && s.listed == 12 && s.emitted == 11 && s.drop_none == 1 && s.flagged == 2 && s.deadslot == 0, "sum counts");
    culrep_sum_add(&s, &d); /* a fourth draw: the dead slot and the no pair */
    CHECK(s.models == 4 && s.deadslot == 2 && s.flagged == 3, "sum counts with the dead slot draw");
    culrep_box_note(1); culrep_box_note(0); culrep_box_note(1);
    culrep_box_take(&s.box_n, &s.box_culled);
    CHECK(s.box_n == 3 && s.box_culled == 2, "box tests and culls taken");
    unsigned bn, bc; culrep_box_take(&bn, &bc);
    CHECK(bn == 0 && bc == 0, "box take clears the counters");
    s.models = 3; s.listed = 12; s.emitted = 11; s.drop_none = 1; s.deadslot = 0; s.flagged = 2; /* the three draws of the line below */
    CHECK(culrep_sum_line(lb, sizeof lb, 120u, &s) > 0, "sum line fits");
    CHECK(strcmp(lb, "culrep sum f120 models 3 listed 12 emitted 11 drop none 1 dead 0 other 0 slotfix 0 ringfail 0 ringfull 0 flagged 2 box 3 culled 2 rawA 0 rawZ 0") == 0, "sum line text");
    CHECK(culrep_model_line(lb, 10, 1u, &a) == 0, "short buffer refused");

    if (bad) return 1;
    printf("culrep ok\n");
    return 0;
}
