/* nd_culrep.h: CULL9 task 1. Per-model and per-second counters of a native model draw, and the log lines of PMDL("culrep").
 * Pure C: no pm_ or nd_ state here. The caller (nd_model_set.c) fills the fields from the draw. */
#ifndef ND_CULREP_H
#define ND_CULREP_H
#include <stdint.h>

/* one model draw (one call of nd_model_draw with emit 1) */
typedef struct {
    unsigned serial;   /* draw serial since boot */
    uint32_t id;       /* the model record address */
    unsigned grp;      /* ranges of the native walk */
    unsigned listed;   /* triangles in the display list (ND_FS_TRI1 1, ND_FS_TRI2 2) */
    unsigned emitted;  /* triangles of the native ranges (nidx / 3) */
    unsigned drop_none;   /* tri_drop[0]: a vertex not on the ring */
    unsigned drop_other;  /* tri_drop[1]: all vertices on the ring, nd_gv_tri refused */
    unsigned slotfix;     /* dlc_c.slotfix delta */
    unsigned ringfail;    /* dlc_c.ringfail delta */
    unsigned ringfull;    /* gv_fb[GVR_RING] delta */
    unsigned deadslot;    /* tri_deadslot delta (a vertex index with no ring copy) */
    int interp;        /* the last G_MTX load before the draw: 0 not interp, 1 paired (replacement found), 2 no pair (the count guard or no key; not split, see nd_mtx_ist) */
    int tex;           /* 1 textured draw */
    int res;           /* texture slot resident: 1 yes, 0 no */
    int slot;          /* texture slot id, -1 none */
    int pal;           /* palette id, -1 none */
} CulRepModel;

/* one window (60 frames): the sum of the model draws */
typedef struct {
    unsigned models, listed, emitted, drop_none, drop_other, slotfix, ringfail, ringfull, deadslot, flagged;
    unsigned box_n, box_culled; /* the game-side model box test of the window (model.c render_models) */
    unsigned raw_a, raw_z;     /* native raw batches refused for a missing pass A / zmark template in the window (nraw_why 1 and 2) */
} CulRepSum;

/* triangles of a display list: walks at most 4096 ops, stops at ND_FS_END */
unsigned culrep_raw_tris(const uint32_t* l);
/* 1 when the model line is printed: emitted != listed, a drop, a slot fix, a ring fail, an unpaired or mismatched matrix, a texture slot miss */
int culrep_flag(const CulRepModel* m);
/* writes the model line (frame f) into out; returns the length, 0 when the buffer is too small */
int culrep_model_line(char* out, unsigned n, unsigned f, const CulRepModel* m);
void culrep_sum_add(CulRepSum* s, const CulRepModel* m);
/* model.c: one box test (culled 1 or 0); culrep_box_take returns the tests and culls since the last take and clears them */
void culrep_box_note(int culled);
void culrep_box_take(unsigned* n, unsigned* culled);
/* writes the summary line (frame f) into out; returns the length, 0 when the buffer is too small */
int culrep_sum_line(char* out, unsigned n, unsigned f, const CulRepSum* s);

#endif
