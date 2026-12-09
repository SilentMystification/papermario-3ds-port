/* pm_qtm.h: the New 3DS extra RAM of the application (pm_qtm.c). osConvertVirtToPhys of libctru maps the range to PM_QTM_PADDR, so
 * citro3d BufInfo_Add and the index buffer word take a QTM pointer. A block is never freed (never give it to linearFree) and never goes
 * to the DSP. The CPU writes back its data cache (svcStoreProcessDataCache) before the PICA reads. */
#pragma once
#define PM_QTM_VADDR 0x1E800000u
#define PM_QTM_PADDR 0x1F000000u
#define PM_QTM_BYTES 0x00200000u
int pm_qtm_available(void);
/* framebuffer data cache: store (CPU writes before the screen reads) and invalidate (CPU reads after the GPU wrote); QTM or GSP for linear */
void pm_fb_store(const void* p, unsigned n);
void pm_fb_inv(const void* p, unsigned n);
void* pm_qtm_alloc(unsigned bytes, unsigned align);
unsigned pm_qtm_used(void);
