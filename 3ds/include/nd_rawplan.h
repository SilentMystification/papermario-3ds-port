/* nd_rawplan.h: CULL9 task 3. The passes of one native raw batch (pm_gpu.c nd_raw_native) as a pure decision.
 * A batch is drawn only when every pass it needs has its template. A missing pass A (stencil mark of a decal2 batch)
 * or a missing zmark pass 3 refuses the whole batch to the walker: pass B never draws without the mark, and no zmark pass
 * is dropped silently. Pure C: no pm_ or nd_ state, so the host unit tests this file as it is. */
#ifndef ND_RAWPLAN_H
#define ND_RAWPLAN_H

#define RAW_PASS_A 1u /* stencil mark (decal2) */
#define RAW_PASS_B 2u /* the batch itself */
#define RAW_PASS_Z 4u /* zmark pass 3 */

/* decal2, zmark: the batch needs pass A, pass Z. ok_a, ok_b, ok_z: the template build of each pass succeeded.
 * Returns 0 to refuse (the walker draws the batch), else the mask of the passes to submit, in the order A, B, Z.
 * refuse_why (may be NULL): 1 pass A missing, 2 zmark pass missing, 3 pass B missing, 0 none. */
static inline unsigned raw_batch_plan(int decal2, int zmark, int ok_a, int ok_b, int ok_z, unsigned* refuse_why) {
    unsigned why = 0u, mask = 0u;
    if (decal2 && !ok_a) why = 1u;
    else if (zmark && !ok_z) why = 2u;
    else if (!ok_b) why = 3u;
    if (refuse_why) *refuse_why = why;
    if (why) return 0u;
    if (decal2) mask |= RAW_PASS_A;
    mask |= RAW_PASS_B;
    if (zmark) mask |= RAW_PASS_Z;
    return mask;
}

#endif
