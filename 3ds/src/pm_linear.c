/* LINRACE: see pm_linear.h. One LightLock around each libctru linear call. No call of this file nests inside another, so the lock is not
 * recursive. The __wrap_ functions are the link-time wrap (CMakeLists --wrap=linearAlloc ...): a call from libctru or citro3d goes to the
 * same locked path, and the __real_ calls reach libctru directly. */
#include <3ds.h>
#include <stdint.h>
#include "pm_linear.h"
#include "pm_qtm.h"
#include "pm_port.h"

void* __real_linearAlloc(size_t size);
void* __real_linearMemAlign(size_t size, size_t align);
void __real_linearFree(void* p);
void* __real_linearRealloc(void* p, size_t size);

/* QTM: citro3d allocates its command buffer itself. pm_gpu_init sets pm_linear_qtm_want to that size around C3D_Init. */
unsigned pm_linear_qtm_want;
/* QTM framebuffers: gfxInit(BGR8, RGB565) in pm_gpu_init allocates, in this order, two top blocks (576000 bytes each: 400x240x3 for both eyes)
 * and two bottom blocks (153600 bytes each: 320x240x2). pm_gpu_init sets the size and the count of each block size around that call only.
 * pm_linear_qtm_fb_took is the sum of the blocks that came from QTM (the HUD row). */
unsigned pm_linear_qtm_fb_bytes[2];
int pm_linear_qtm_fb_n[2];
unsigned pm_linear_qtm_fb_took;

static LightLock lin_lock; /* zero is unlocked: _LOCK_T is int32_t and LightLock_Init sets 0 */

void* pm_linear_alloc(size_t size) {
    LightLock_Lock(&lin_lock);
    void* p = __real_linearAlloc(size);
    LightLock_Unlock(&lin_lock);
    return p;
}
void* pm_linear_memalign(size_t size, size_t align) {
    LightLock_Lock(&lin_lock);
    void* p = __real_linearMemAlign(size, align);
    LightLock_Unlock(&lin_lock);
    return p;
}
void pm_linear_free(void* p) {
    if (!p || (uintptr_t)p - PM_QTM_VADDR < PM_QTM_BYTES) return; /* a QTM block is never freed (C3D_Fini frees the command buffer) */
    LightLock_Lock(&lin_lock);
    __real_linearFree(p);
    LightLock_Unlock(&lin_lock);
}
void* pm_linear_realloc(void* p, size_t size) {
    LightLock_Lock(&lin_lock);
    void* q = __real_linearRealloc(p, size);
    LightLock_Unlock(&lin_lock);
    return q;
}

void* __wrap_linearAlloc(size_t size) {
    if (size && size == pm_linear_qtm_want) {
        pm_linear_qtm_want = 0;
        void* q = pm_qtm_alloc(size, 128);
        if (q) return q;
        pm_log_evt("qtm: command buffer not in QTM");
    }
    for (int i = 0; i < 2; i++) {
        if (size && size == pm_linear_qtm_fb_bytes[i] && pm_linear_qtm_fb_n[i] > 0) {
            pm_linear_qtm_fb_n[i]--;
            void* q = pm_qtm_alloc(size, 128);
            if (q) { pm_linear_qtm_fb_took += (unsigned)size; return q; }
            pm_log_evt("qtm: %s framebuffer not in QTM", i == 0 ? "top" : "bottom");
        }
    }
    return pm_linear_alloc(size);
}
void* __wrap_linearMemAlign(size_t size, size_t align) { return pm_linear_memalign(size, align); }
Result __real_GX_ProcessCommandList(u32* buf, u32 size, u8 flags);
Result __wrap_GX_ProcessCommandList(u32* buf, u32 size, u8 flags) {
    if ((uintptr_t)buf - PM_QTM_VADDR < PM_QTM_BYTES) svcStoreProcessDataCache(CUR_PROCESS_HANDLE, (u32)(uintptr_t)buf, size);
    return __real_GX_ProcessCommandList(buf, size, flags);
}
void __wrap_linearFree(void* p) { pm_linear_free(p); }
void* __wrap_linearRealloc(void* p, size_t size) { return pm_linear_realloc(p, size); }
