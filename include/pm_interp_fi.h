#ifndef PM_INTERP_FI_H
#define PM_INTERP_FI_H
/* F06-3: frame interpolation node calls (PaperBoat FrameInterpolation_RecordOpenChild / CloseChild). Record only, no game state. */
extern void pm_interp_open(unsigned a, unsigned b);
extern void pm_interp_close(void);
#define FI_OPEN(n, t) pm_interp_open((unsigned)(n), (unsigned)(t))
#define FI_CLOSE() pm_interp_close()
extern unsigned pm_img_key(unsigned call, unsigned w, unsigned h, unsigned fmt, unsigned siz, unsigned raster); /* FLKRX8, FLK9: the image draw key; raster 0 for an owner-keyed image */
extern void pm_interp_copy(void* dst, const void* src); /* IMOV1: Mtx copy with interp leaf */
#if !defined(PM_GU_NO_SITE)
extern unsigned pm_interp_site;
#ifndef PM_SITE
#define PM_SITE ((unsigned)__LINE__ * 2654435761u ^ (unsigned)(unsigned long)__FILE__)
#endif
#define pm_interp_copy(d, s) (pm_interp_site = PM_SITE, pm_interp_copy(d, s))
#endif
/* PaperBoat TAG_ENTRY: object index and id packed in the key */
#define FI_ENTRY(id, idx) (((((unsigned)(idx)) << 16) & 0x0FFF0000u) | ((((unsigned)(id)) << 8) & 0x0000FF00u))
#define FI_TAG(kind, id, idx) ((unsigned)(kind) | FI_ENTRY(id, idx))
/* F06-4: texrect to quad anchor (PaperBoat ScreenAnchorPatches). Only with fps60. pm_anchor_rect returns 1 if it drew the quad. */
extern void pm_anchor_begin(const void* key, unsigned idx, int x, int y);
extern void pm_anchor_end(void);
extern int pm_anchor_rect(int ulx, int uly, int lrx, int lry, int tile, int s, int t, int dsdx, int dtdy);
extern int pm_anchor_on(void);
/* INTERP9: an anchor with the rectangle's own size (w, h) and pixel x, y: the key leaf is a scale and translate. */
extern void pm_anchor_begin_s(const void* key, unsigned idx, int x, int y, int w, int h);
#define PM_ARECT(key, idx, x, y, w, h, stmt) do { pm_anchor_begin_s((const void*)(key), (unsigned)(idx), (x), (y), (w), (h)); stmt; pm_anchor_end(); } while (0)
/* INTERP10: as PM_ARECT, the rectangle's texture s, t are a scroll value (s, t) that wraps at (ws, wt). stmt is the rectangle call. */
extern unsigned pm_scroll_rec(const void* key, unsigned idx, int s, int t, int ws, int wt);
extern unsigned nd_scroll_cur; /* INTERP10: the scroll slot of the rectangle being recorded (nd_rec.c) */
#define PM_ARECT_S(key, idx, x, y, w, h, s, t, ws, wt, stmt) do { nd_scroll_cur = pm_scroll_rec((const void*)(key), (unsigned)(idx), (s), (t), (ws), (wt)); PM_ARECT(key, idx, x, y, w, h, stmt); nd_scroll_cur = 0u; } while (0)
/* INTERP12: a scroll rectangle without a matrix leaf (the sky, background.c): as PM_ARECT_S, no anchor. stmt is the rectangle calls. */
#define PM_SCROLL_S(key, idx, s, t, ws, wt, stmt) do { nd_scroll_cur = pm_scroll_rec((const void*)(key), (unsigned)(idx), (s), (t), (ws), (wt)); stmt; nd_scroll_cur = 0u; } while (0)
#endif
