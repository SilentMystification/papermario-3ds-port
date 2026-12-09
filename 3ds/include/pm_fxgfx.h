/* QTMBUF: one aligned RAM copy of the effect graphics per effect index (3ds/src/pm_fxgfx.c). */
#ifndef PM_FXGFX_H
#define PM_FXGFX_H

/* Graphics of effect idx, ROM range [a, b). Hit: the copy (no ROM read). Miss: a new copy. NULL: the caller loads the old way. */
void* pm_fxgfx_get(int idx, unsigned a, unsigned b);
/* 1 when g is a copy of this cache (it stays cached and idle); 0 for any other pointer (the caller frees it). */
int pm_fxgfx_put(const void* g);
/* Every copy becomes idle (clear_effect_data: no effect uses one now). */
void pm_fxgfx_idle_all(void);

#endif
