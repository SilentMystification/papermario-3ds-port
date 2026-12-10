/* HANGDUMP: the GPU hang dump. The watchdog calls pm_hangdump_write once when the GPU is stuck. The writer is the kit's
 * dump directory (libs/ctr-devkit/include/ctrdk/dump.h); this module adds the PM64 part as a provider. Devkit builds only. */
#ifndef PM_HANGDUMP_H
#define PM_HANGDUMP_H

#ifdef PM_DEVKIT
#include "ctrdk/dump.h"
/* Every GSPGPU_FlushDataCache site notes its range (the cache check of the dump reads the last 64). */
#define PM_FLUSH_NOTE(ptr, size) ctrdk_dump_note_flush((ptr), (size))
#else
#define PM_FLUSH_NOTE(ptr, size) ((void)0)
#endif

/* Writes sdmc:/3ds/PaperMario/hang/ (queue.bin, list_e<i>.bin, regions.txt, region_*.bin, hwregs.bin, hwregs.txt, state.txt
 * and the kit's files). The process stays up. Host decoder: libs/ctr-devkit/tools/ctrdk_dump.py. */
void pm_hangdump_write(void);

#endif
