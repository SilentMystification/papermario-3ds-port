/* HANGDUMP: the PM64 part of the GPU hang dump. The kit (ctrdk/dump.h) writes the directory; this file is the provider that
 * adds the GX queue in flight, the command lists it names, the flame and main target regions, the GPU registers and the state.
 * Devkit builds only (PM_DEVKIT): the kit's dump module is built with the devkit libraries. */
#include "pm_hangdump.h"

#ifdef PM_DEVKIT

#include <3ds.h>
#include <citro3d.h>
#include <stdio.h>
#include <string.h>
#include "ctrdk/dump.h"
#include "pm_build.h"
#include "pm_port.h"
#include "pm_linear.h"

#define PM_HANG_DIR "sdmc:/3ds/PaperMario/hang"
#define HANG_SCRATCH_BYTES (96u * 1024u) /* the RAM view DMA of the largest region (the flame buffers, about 80 KB) */
#define HANG_STATE_BYTES 1024u

extern unsigned char __C3D_Context[]; /* citro3d context: its first member is the GX queue (pm_gpu.c) */
extern unsigned pm_frame_count(void);
extern volatile unsigned pm_wd_phase;
const char* pm_wd_phase_name(unsigned p);
int pm_gpu_hang_dump(char* b, int n);
const char* pm_debug_text(void);
void pm_gpu_hang_regions(void);
void pm_flame_dump_regions(void);

static int s_added;
static void* s_scratch;

/* The GPU part of the dump: the queue and its lists are the kit's (ctrdk_dump_gpu_queue). */
static void provider(void* user) {
    (void)user;
    /* the lists and the queue are the kit's GPU part, written before the providers (a second queue dump would repeat them) */
    pm_flame_dump_regions();
    pm_gpu_hang_regions();
    { /* the frame list: the linear command buffer of citro3d (the lists of the frame live there) */
        u32* adr = NULL;
        u32 size = 0, off = 0;
        GPUCMD_GetBuffer(&adr, &size, &off);
        ctrdk_dump_note("frame_list", adr, size * 4u);
    }
    { /* state.txt: the GX queue line, the game phase, the build, the frame and the switch words */
        char st[HANG_STATE_BYTES];
        int n = pm_gpu_hang_dump(st, 400);
        int m = snprintf(st + n, sizeof st - (size_t)n, "\nphase %u %s\nbuild %s\nframe %u\nswitches %s\n", pm_wd_phase,
                         pm_wd_phase_name(pm_wd_phase), PM_BUILD_STR, pm_frame_count(), pm_debug_text());
        if (m < 0) m = 0;
        if ((size_t)(n + m) >= sizeof st) n = (int)sizeof st - 1 - m;
        ctrdk_dump_file("state.txt", st, (uint32_t)(n + m));
    }
}

/* The kit's step lines ("hangdump: step ... start/done", "file X: rc N") go to the crash log ring. */
static void hang_log(const char* text, void* user) {
    (void)user;
    pm_log_w("%s", text);
}

void pm_hangdump_write(void) {
    if (!s_added) {
        s_added = 1;
        ctrdk_dump_add_provider(provider, NULL);
    }
    ctrdk_dump_set_log(hang_log, NULL);
    if (!s_scratch) s_scratch = pm_linear_memalign(HANG_SCRATCH_BYTES, 16);
    if (!s_scratch) pm_log_w("hangdump: scratch: no linear memory (%u bytes), GPU lists only", HANG_SCRATCH_BYTES);
    ctrdk_dump_set_gpu((void*)__C3D_Context, s_scratch, s_scratch ? HANG_SCRATCH_BYTES : 0);
    ctrdk_dump_set_gpu_stuck(1); /* this is the hang path: the GPU is stuck, so no RAM view waits on its queue */
    pm_log_w("hangdump: GPU stuck, writing %s", PM_HANG_DIR);
    if (PMDL("dumpfull")) ctrdk_dump_full(PM_HANG_DIR, NULL); /* the switch word dumpfull: every part (CHANGE 4) */
    else ctrdk_dump_run(PM_HANG_DIR, NULL);
}

#endif /* PM_DEVKIT */
