/* QTM RAM: the New 3DS extra RAM, application part (2 MiB at 0x1E800000, exheader memory mapping, same as the TTYD port).
 * O3DS has no such memory: the range is not mapped there, svcQueryMemory says so at run time, pm_qtm_alloc returns NULL and
 * every caller falls back to its normal memory. The part after the first 2 MiB belongs to the qtm service: never touch it. */
#include <3ds.h>
#include <stddef.h>
#include <stdint.h>
#include "pm_qtm.h"

static int qtm_ok = -1;
static unsigned qtm_next;

int pm_qtm_available(void) {
    if (qtm_ok < 0) {
        MemInfo mi;
        PageInfo pi;
        qtm_ok = R_SUCCEEDED(svcQueryMemory(&mi, &pi, PM_QTM_VADDR)) && mi.state != MEMSTATE_FREE && mi.base_addr <= PM_QTM_VADDR &&
                 mi.base_addr + mi.size >= PM_QTM_VADDR + PM_QTM_BYTES && (mi.perm & (MEMPERM_READ | MEMPERM_WRITE)) == (MEMPERM_READ | MEMPERM_WRITE);
    }
    return qtm_ok;
}

int pm_debug_has(const char* word);

/* Bump allocation, never freed. NULL when QTM is absent or full, or with the debug switch noqtm (the FCRAM side of a compare). */
void* pm_qtm_alloc(unsigned bytes, unsigned align) {
    if (!pm_qtm_available() || pm_debug_has("noqtm") || align == 0 || (align & (align - 1))) return NULL;
    unsigned o = (qtm_next + align - 1) & ~(align - 1);
    if (o + bytes > PM_QTM_BYTES) return NULL;
    qtm_next = o + bytes;
    return (void*)(PM_QTM_VADDR + o);
}

unsigned pm_qtm_used(void) { return qtm_next; }
