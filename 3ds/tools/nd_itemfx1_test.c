#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#define _GNU_SOURCE
#include <signal.h>
#include <ucontext.h>
static void segv(int sig, siginfo_t* si, void* uc) { (void)sig; printf("SEGV addr %p eip %lx\n", si->si_addr, (unsigned long)((ucontext_t*)uc)->uc_mcontext.gregs[REG_EIP]); fflush(stdout); _exit(3); }
/* nd_itemfx1_test.c: ITEMFX1 host test. got_item_outline draws four 128x32 parts from four lists (src/effects/got_item_outline.c):
 * part 0 loads the 16 shared vertices (gsSPVertex 16 at slot 0) and draws quad 0; parts 1-3 are triangle lists with no vertex load
 * (slots 4..15). The lists are the real asset lists (assets/us/effects/gfx). Part 0 is drawn by the native entity path (nd_eg_run), which
 * ends with nd_vtx_native_end; parts 1-3 then run on the walker (triangle-only lists are refused by nd_dlc_compile, NDR_SLOT). Each of
 * the 8 triangles must reach the ring test of draw_tri (tri_drop[0] counts it: the stand-in ring has no room, vert_ring = GV_NONE);
 * a triangle dropped for a dead slot counts in dlc_c.slotfix instead. Prints `itemfx1 ok 8` or FAIL lines. */
#include "nd.h"
#include "nd_int.h"
#include "nd_snap.h"
#include "nd_fs.h"
extern const Gfx* const itemfx1_l[4]; /* nd_itemfx1_gfx.c: the real asset lists */
#define D_09008170_34DCB0 itemfx1_l[0]
#define D_09008190_34DCD0 itemfx1_l[1]
#define D_090081A8_34DCE8 itemfx1_l[2]
#define D_090081C0_34DD00 itemfx1_l[3]

static unsigned live_n(void) { unsigned n = 0, i; for (i = 0; i < 64; i++) n += vert_live[i]; return n; }

/* the op interpreter of a list on the walker: the host gbi (3ds/tools/gbi_inc) gives the lists as unit words (ND_FS_*) */
static void run_list(const Gfx* g) {
    for (;; g++) {
        uint32_t w0 = g->words.w0, w1 = g->words.w1;
        switch (w0 >> 24) {
        case ND_FS_VTX: nd_geom_vtx(w0, w1, NULL, 0u, 0u); break;
        case ND_FS_TRI2: draw_tri(w0); draw_tri(w1); break;
        case ND_FS_END: return;
        default: break;
        }
    }
}
/* part 0 flat unit list, as nd_eg_build keeps it in k->fw (the entity key) */
static NdW2 fw0[8]; static unsigned fw0_n;
static void flat(const Gfx* g) {
    for (fw0_n = 0;; g++) {
        uint32_t w0 = g->words.w0, w1 = g->words.w1;
        if ((w0 >> 24) == ND_FS_END) return;
        if ((w0 >> 24) == ND_FS_VTX) { fw0[fw0_n].words.w0 = w0; fw0[fw0_n++].words.w1 = w1; }
        if ((w0 >> 24) == ND_FS_TRI2) { fw0[fw0_n].words.w0 = w0; fw0[fw0_n++].words.w1 = w1; }
    }
}

int main(void) {
    { struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_sigaction = segv; sa.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &sa, NULL); }
    int bad = 0;
    unsigned drop0, fix0;
    extern unsigned tri_drop[2];
    flat(D_09008170_34DCB0);
    if (fw0_n != 2u) { printf("FAIL flat %u\n", fw0_n); return 1; }
    /* interpreter reference: all four lists on the walker */
    memset(vert_live, 0, sizeof vert_live); tri_since_vtx = 1; tri_drop[0] = 0; dlc_c.slotfix = 0;
    run_list(D_09008170_34DCB0); run_list(D_09008190_34DCD0); run_list(D_090081A8_34DCE8); run_list(D_090081C0_34DD00);
    if (tri_drop[0] != 8u || dlc_c.slotfix) { printf("FAIL interp tri_drop %u slotfix %u\n", tri_drop[0], (unsigned)dlc_c.slotfix); bad = 1; }
    /* the entity path: part 0 native (its slots are not left live), parts 1-3 on the walker */
    memset(vert_live, 0, sizeof vert_live); tri_since_vtx = 1; tri_drop[0] = 0; dlc_c.slotfix = 0;
    nd_vtx_native_end(fw0, fw0_n);
    run_list(D_09008190_34DCD0); run_list(D_090081A8_34DCE8); run_list(D_090081C0_34DD00);
    drop0 = tri_drop[0]; fix0 = (unsigned)dlc_c.slotfix;
    if (fix0 != 0u || drop0 != 6u) { printf("FAIL native: parts 1-3 reached the ring test %u of 6, dead-slot drops %u (y 0..-64 not drawn)\n", drop0, fix0); bad = 1; }
    if (live_n() != 16u) { printf("FAIL native: live slots %u of 16\n", live_n()); bad = 1; }
    /* another load drops the record: the old record is not replayed over it */
    memset(vert_live, 0, sizeof vert_live); tri_since_vtx = 1; nd_vtx_native_end(fw0, fw0_n);
    run_list(D_09008170_34DCB0);
    if (nd_vtx_pend_n != 0u) { printf("FAIL record kept after a load\n"); bad = 1; }
    if (bad) return 1;
    printf("itemfx1 ok 8\n");
    return 0;
}
