/* nd_culrep.c: CULL9 task 1. Pure counters and line format of the PMDL("culrep") log (see nd_culrep.h). No state of its own. */
#include <stdio.h>
#include <string.h>
#include "nd_culrep.h"
#include "nd_fs.h"

unsigned culrep_raw_tris(const uint32_t* l) {
    unsigned n = 0;
    for (unsigned i = 0; i < 4096u; i++) {
        unsigned op = l[2u * i] >> 24;
        if (op == ND_FS_END) break;
        if (op == ND_FS_TRI1) n++;
        else if (op == ND_FS_TRI2) n += 2u;
    }
    return n;
}

static unsigned box_n_, box_c_;
void culrep_box_note(int culled) { box_n_++; box_c_ += culled ? 1u : 0u; }
void culrep_box_take(unsigned* n, unsigned* culled) { *n = box_n_; *culled = box_c_; box_n_ = box_c_ = 0; }

int culrep_flag(const CulRepModel* m) {
    if (m->emitted != m->listed) return 1;
    if (m->drop_none || m->drop_other || m->deadslot || m->slotfix || m->ringfail || m->ringfull) return 1;
    if (m->interp == 2) return 1;
    if (m->tex && !m->res) return 1;
    return 0;
}

int culrep_model_line(char* out, unsigned n, unsigned f, const CulRepModel* m) {
    int k = snprintf(out, n, "culrep m f%u serial %u id %08lx grp %u listed %u emitted %u drop none %u dead %u other %u slotfix %u ringfail %u ringfull %u interp %d tex %d res %d slot %d pal %d",
        f, m->serial, (unsigned long)m->id, m->grp, m->listed, m->emitted, m->drop_none, m->deadslot, m->drop_other, m->slotfix, m->ringfail, m->ringfull, m->interp, m->tex, m->res, m->slot, m->pal);
    return (k < 0 || (unsigned)k >= n) ? 0 : k;
}

void culrep_sum_add(CulRepSum* s, const CulRepModel* m) {
    s->models++;
    s->listed += m->listed;
    s->emitted += m->emitted;
    s->drop_none += m->drop_none;
    s->drop_other += m->drop_other;
    s->slotfix += m->slotfix;
    s->ringfail += m->ringfail;
    s->ringfull += m->ringfull;
    s->deadslot += m->deadslot;
    s->flagged += culrep_flag(m) ? 1u : 0u;
}

int culrep_sum_line(char* out, unsigned n, unsigned f, const CulRepSum* s) {
    int k = snprintf(out, n, "culrep sum f%u models %u listed %u emitted %u drop none %u dead %u other %u slotfix %u ringfail %u ringfull %u flagged %u box %u culled %u rawA %u rawZ %u",
        f, s->models, s->listed, s->emitted, s->drop_none, s->deadslot, s->drop_other, s->slotfix, s->ringfail, s->ringfull, s->flagged, s->box_n, s->box_culled, s->raw_a, s->raw_z);
    return (k < 0 || (unsigned)k >= n) ? 0 : k;
}
