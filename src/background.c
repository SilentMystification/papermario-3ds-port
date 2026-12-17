#include "common.h"
#include "model.h"
#include "gcc/string.h"
#include "nd_st.h"
void nd_sky_ds_get(uint32_t o[5]); /* STATELEAK-SV: nd_ds.c (nd_ds.h cannot be included here: it clashes with nusys.h) */
#include "nd_tx.h"
#include "pm_roomwin.h"
#include "pm_interp_fi.h" /* INTERP12: PM_SCROLL_S */

char gCloudyFlowerFieldsBg[] = "fla_bg";
char gSunnyFlowerFieldsBg[] = "flb_bg";
s8 gBackroundWaveEnabled = false;
s16 gBackroundTextureYOffset = 0;
f32 gBackroundWavePhase = 0.0f;

// Palettes are big-endian in the ROM asset and the GBI reads them big-endian, so C code swaps on access.
#define BG_PAL(x) ((u16)__builtin_bswap16((u16)(x)))
BSS PAL_BIN gBackgroundPalette[256];
BSS f32 gBackroundLastScrollValue;
BSS s32 D_801595A4[3];
#if !VERSION_PAL
BSS s32 D_801595AC;
#endif

void load_map_bg(char* optAssetName) {
    if (optAssetName != nullptr) {
        UNK_PTR compressedData;
        u32 assetSize;
        char* assetName = optAssetName;

        if (evt_get_variable(nullptr, GB_StoryProgress) >= STORY_CH6_DESTROYED_PUFF_PUFF_MACHINE) {
            // Use sunny Flower Fields bg rather than cloudy
            if (strcmp(assetName, gCloudyFlowerFieldsBg) == 0) {
                assetName = gSunnyFlowerFieldsBg;
            }
        }

        compressedData = load_asset_by_name(assetName, &assetSize);
        decode_yay0(compressedData, &gBackgroundImage);
        {
            // The asset header holds big-endian N64 pointers relative to 0x80200000 (the address of gBackgroundImage).
            u32 raster = __builtin_bswap32(*(u32*)&gBackgroundImage.raster);
            u32 palette = __builtin_bswap32(*(u32*)&gBackgroundImage.palette);
            gBackgroundImage.raster = (u8*)&gBackgroundImage + (raster - 0x80200000);
            gBackgroundImage.palette = (u16*)((u8*)&gBackgroundImage + (palette - 0x80200000));
            gBackgroundImage.startX = __builtin_bswap16(gBackgroundImage.startX);
            gBackgroundImage.startY = __builtin_bswap16(gBackgroundImage.startY);
            gBackgroundImage.width = __builtin_bswap16(gBackgroundImage.width);
            gBackgroundImage.height = __builtin_bswap16(gBackgroundImage.height);
        }
        general_heap_free(compressedData);
    }
}

void reset_background_settings(void) {
    gBackroundLastScrollValue = 0;
    gBackroundWaveEnabled = false;
    gGameStatusPtr->backgroundDarkness = 180;
    gGameStatusPtr->backgroundFlags &= BACKGROUND_RENDER_STATE_MASK;
}

void set_background(BackgroundHeader* bg) {
    gGameStatusPtr->backgroundMaxX = bg->width;
    gGameStatusPtr->backgroundMaxY = bg->height;
    gGameStatusPtr->backgroundMinX = bg->startX;
    gGameStatusPtr->backgroundMinY = bg->startY;
    gGameStatusPtr->backgroundRaster = bg->raster;
    gGameStatusPtr->backgroundPalette = bg->palette;
    gGameStatusPtr->backgroundFlags |= BACKGROUND_FLAG_TEXTURE;
}

void set_background_size(s16 startX, s16 startY, s16 sizeX, s16 sizeY) {
    gGameStatusPtr->backgroundFlags &= ~BACKGROUND_FLAG_TEXTURE;
    gGameStatusPtr->backgroundMaxX = startX;
    gGameStatusPtr->backgroundMaxY = startY;
    gGameStatusPtr->backgroundMinX = sizeX;
    gGameStatusPtr->backgroundMinY = sizeY;
}

u16 blend_background_channel(u16 arg0, s32 arg1, s32 alpha) {
    return arg0 + (arg1 - arg0) * alpha / 256;
}

extern int pm_wide;
extern s32 pm_wide_cam(Camera* c);
/* F07-4: with wide the 296 px sky tiles over the 400 px screen. The pattern repeats every 296 px.
 * ZOOM: with the wide camera the 296 x 200 view is zoomed by 6 / 5 about game (160, 20), so the 200 sky rows fill the 240 screen rows. bg_zoom is set once per sky draw.
 * The rectangles are made in the unzoomed frame and mapped when they are emitted. An edge maps as an exclusive edge (+4 quarter pixels), so neighbouring rectangles stay seamless. */
static s32 bg_zoom;
/* DOORSKY: set while a fully shrouded sky (fogA 255: every palette entry is black) is drawn. Each sky rectangle becomes a
 * fill of the same pixels: the 296 x 200 CI8 sky with an all-black palette was a new full-size sky texture on the first map entry (xfer2 tex 313 -> 57 KB). */
static s32 bg_fill;
/* SKYTINT: set while a remap tinted sky is drawn in the 1-cycle mode (the GPU applies the tint). The rectangles are made for the
 * COPY cycle, so bg_emit changes each one into a 1-cycle rectangle over the same pixels. */
static s32 bg_tint;
/* BG1/BG2 oracle plan 2, fix 2: floor division by 5 (C division rounds toward zero, which moved the negative zoomed edges). */
static s32 fdiv5(s32 v) { return v >= 0 ? v / 5 : -((-v + 4) / 5); }
static void bg_emit(s32 xl, s32 yl, s32 xh, s32 yh, s32 tile, s32 s, s32 t, s32 dsdx, s32 dtdy) {
    if (bg_zoom) {
        /* The inclusive last quarter pixel is the exclusive zoomed edge minus 1: minus 4 left a one pixel gap between a zoomed group and the next (the BG2 row). */
        xl = fdiv5((xl - 640) * 6) + 640;
        xh = fdiv5((xh + 4 - 640) * 6) + 640 - 1;
        yl = fdiv5((yl - 80) * 6);
        yh = fdiv5((yh + 4 - 80) * 6) - 1;
        dsdx = dsdx * 5 / 6;
        dtdy = dtdy * 5 / 6;
    }
    if (bg_fill) { /* DOORSKY: the pixels of a COPY texrect, first pixel at or after xl, last at or before xh (nd_rect.c COPY rule) */
        s32 fx0 = (xl + 3) >> 2, fy0 = (yl + 3) >> 2, fx1 = xh >> 2, fy1 = yh >> 2;
        if (fx1 >= fx0 && fy1 >= fy0) {
            nd_rect_fill(fx0, fy0, fx1, fy1);
        }
        return;
    }
    { /* BG1 debug switch bgrect: one line per sky texrect as the game emits it (raw 10.2 and 10.5 values) */
        extern void pm_log_d(const char* fmt, ...);
        extern int pm_debug_has(const char* word);
        extern unsigned pm_frame_count(void);
        static int bgl = -1;
        if (bgl < 0) bgl = pm_debug_has("bgrect");
        if (bgl) pm_log_d("bgrect f%u xl %d yl %d xh %d yh %d s %d t %d dsdx %d dtdy %d zoom %d", pm_frame_count(), xl, yl, xh, yh, s, t, dsdx, dtdy, bg_zoom);
    }
    if (bg_tint) { /* SKYTINT: the COPY pixel span (as bg_fill), exclusive lower right, 1 texel per pixel is 1024, not 4096 */
        s32 fx0 = (xl + 3) >> 2, fy0 = (yl + 3) >> 2, fx1 = xh >> 2, fy1 = yh >> 2;
        if (fx1 >= fx0 && fy1 >= fy0) {
            s += dsdx * (fx0 * 4 - xl) / 512;
            t += dtdy * (fy0 * 4 - yl) / 128;
            nd_rect_tex(fx0 * 4, fy0 * 4, (fx1 + 1) * 4, (fy1 + 1) * 4, tile, s, t, dsdx / 4, dtdy);
        }
        return;
    }
    nd_rect_tex(xl, yl, xh, yh, tile, s, t, dsdx, dtdy);
}
static void bg_texrect(s32 xl, s32 yl, s32 xh, s32 yh, s32 tile, s32 s, s32 t, s32 dsdx, s32 dtdy) {
    s32 shift;
    s32 lo = bg_zoom ? -8 * 4 : -40 * 4; /* the screen edges in the frame of the rectangles: game -40 and 360, zoomed -7 and 327 */
    s32 hi = bg_zoom ? 328 * 4 : 360 * 4;
    bg_emit(xl, yl, xh, yh, tile, s, t, dsdx, dtdy);
    if (pm_wide) {
        for (shift = -296 * 4; shift <= 296 * 4; shift += 592 * 4) {
            if (xh + shift >= lo && xl + shift <= hi) {
                bg_emit(xl + shift, yl, xh + shift > hi - 1 ? hi - 1 : xh + shift, yh, tile, s, t, dsdx, dtdy); /* F07-8: the 12 bit field is signed, 512 px and more wrap negative, so the right copy was lost */
            }
        }
    }
}

/* BG (port): rows row0..row0+rows-1 of the screen, sampled from the bound sky from source row t/32. */
static void bg_sky_rows(s32 minX, s32 minY, s32 xOff, s32 maxX, s32 row0, s32 rows, s32 t) {
    s32 yl, yh;
    if (rows <= 0) {
        return;
    }
    yl = (minY + row0) * 4;
    yh = (minY + row0 + rows - 1) * 4;
    bg_texrect(minX * 4, yl, (xOff + minX - 1) * 4, yh, G_TX_RENDERTILE, (maxX - xOff) * 32, t, 4096, 1024);
    bg_texrect((xOff + minX) * 4, yl, (maxX + minX - 1) * 4, yh, G_TX_RENDERTILE, 0, t, 4096, 1024);
}

void appendGfx_background_texture(void) {
    Camera* cam = &gCameras[gCurrentCameraID];
    u16 flags = 0;
    s32 fogR, fogG, fogB, fogA;
    u8 r1, g1, b1, a1;
    u8 r2, g2, b2;
    u16 blendedR, blendedG, blendedB;
    s32 i;
    s32 bgMix = 0; /* BTLDIM: the shroud fade is mixed by the GPU (PM_RM_SHROUD) instead of a palette lerp */
    s32 bgRoom = 0; /* WINDOWS: room mode, the sky is plain and the black comes from the fill after the opaque models */
    s32 bgRemap = 0; /* SKYTINT: the remap tint is applied by the GPU (PM_CC_BG_REMAP) */

    f32 theta, sinTheta, cosTheta, scrollValue, f5, waveOffset;

    s32 bgMinX;
    s32 bgMinY;
    s32 bgMaxX;
    s32 bgMaxY;
    s32 lineHeight;
    s32 numLines;
    s32 extraHeight;

    s32 bgXOffset;
    s16 texOffsetY;

    u8* newvar;

    enum {
        BG_BLEND_NONE           = 0,
        BG_BLEND_HAS_FOG        = 1,
        BG_BLEND_SHOULD_LERP    = 2,
        BG_BLEND_SHOULD_BLEND   = 4,
    };

    pm_roomwin_a = 0; /* WINDOWS: set below in room mode */
    if (is_world_fog_enabled()) {
        get_world_fog_color(&fogR, &fogG, &fogB, &fogA);
        flags = BG_BLEND_HAS_FOG;
        fogA = gGameStatusPtr->backgroundDarkness;
    }

    switch (*gBackgroundTintModePtr) {
        case ENV_TINT_NONE:
        case ENV_TINT_SHROUD:
            mdl_get_shroud_tint_params(&r1, &g1, &b1, &a1);
            if (a1 != 0) {
                flags |= BG_BLEND_SHOULD_LERP;
            }
            break;
        case ENV_TINT_DEPTH:
        case ENV_TINT_REMAP:
        default:
            mdl_get_remap_tint_params(&r1, &g1, &b1, &r2, &g2, &b2);
            if (!(r1 == 255 && g1 == 255 && b1 == 255 && r2 == 0 && g2 == 0 && b2 == 0)) {
                flags |= BG_BLEND_SHOULD_BLEND;
            }
            break;
    }

    switch (flags) {
        case BG_BLEND_NONE:
            gGameStatusPtr->backgroundFlags &= ~BACKGROUND_FLAG_FOG;
            break;
        case BG_BLEND_HAS_FOG:
            gGameStatusPtr->backgroundFlags |= BACKGROUND_FLAG_FOG;
            break;
        case BG_BLEND_SHOULD_LERP:
            gGameStatusPtr->backgroundFlags |= BACKGROUND_FLAG_FOG;
            fogR = r1;
            fogG = g1;
            fogB = b1;
            fogA = a1;
            break;
        case BG_BLEND_HAS_FOG | BG_BLEND_SHOULD_LERP:
            gGameStatusPtr->backgroundFlags |= BACKGROUND_FLAG_FOG;
            fogR = (fogR * (255 - a1) + r1 * a1) / 255;
            fogG = (fogG * (255 - a1) + g1 * a1) / 255;
            fogB = (fogB * (255 - a1) + b1 * a1) / 255;
            fogA = (fogA * (255 - a1) + a1 * a1) / 255;
            break;
        case BG_BLEND_SHOULD_BLEND:
            gGameStatusPtr->backgroundFlags |= BACKGROUND_FLAG_FOG;
            break;
    }

    if (gGameStatusPtr->backgroundFlags & BACKGROUND_FLAG_FOG) {
        switch (*gBackgroundTintModePtr) {
            case ENV_TINT_NONE:
            case ENV_TINT_SHROUD:
                /* BTLDIM: a shroud fade (Shooting Star, Merlee) is mixed on the GPU over the source palette. The palette lerp
                 * rewrote 256 entries and forced a new CI8 decode, VRAM slot and copy per fade step (pm_tex.c load_miss).
                 * Here only the mix colour is set (4 GBI words below). The full black case (fogA 255) stays a palette fill. */
                if (pm_roomwin_on(flags, gGameStatusPtr->context, gGameStatusPtr->backgroundRaster != nullptr)) {
                    pm_roomwin_a = fogA; /* WINDOWS: the fill alpha; the glass of the windows keeps the plain sky */
                    bgRoom = 1;
                    break;
                }
                if (fogA != 255 && (flags & BG_BLEND_SHOULD_LERP)) {
                    bgMix = 1;
                    break;
                }
                /* DOORSKY: the full black case is drawn as fills (bg_fill), not as a palette fill of a new sky texture */
                if (fogA == 255 && !gBackroundWaveEnabled) {
                    bg_fill = 1;
                    break;
                }
                if (fogA == 255) {
                    for (i = 0; i < ARRAY_COUNT(gBackgroundPalette); i++) {
                        gBackgroundPalette[i] = BG_PAL(1);
                    }
                } else {
                    // lerp from background palette color to fog color based on fog alpha
                    for (i = 0; i < ARRAY_COUNT(gBackgroundPalette); i++) {
                        // NOTE: values after UNPACK range from [0,31], so we need to shift fog color into that range
                        u16 palColor = BG_PAL(gGameStatusPtr->backgroundPalette[i]);
                        blendedB = blend_background_channel(UNPACK_PAL_B(palColor), fogB >> 3, fogA);
                        blendedG = blend_background_channel(UNPACK_PAL_G(palColor), fogG >> 3, fogA);
                        blendedR = blend_background_channel(UNPACK_PAL_R(palColor), fogR >> 3, fogA);
                        gBackgroundPalette[i] = BG_PAL(blendedB << 1 | blendedG << 6 | blendedR << 11 | 1);
                    }
                }
                break;
            case ENV_TINT_DEPTH:
            case ENV_TINT_REMAP:
            default:
                /* SKYTINT: the channels are remapped from [0,255] to [c2, c2 + c1] by the GPU over the source palette. The palette
                 * rewrite made a new sky texture at each fade step, as in the BTLDIM case above. */
                bgRemap = 1;
                break;
        }
    }

    theta = clamp_angle(-cam->curBoomYaw);
    sinTheta = sin_deg(theta);
    cosTheta = cos_deg(theta);
    f5 = cosTheta * cam->lookAt_obj.x - sinTheta * cam->lookAt_obj.z + cam->leadAmount;
    scrollValue = -f5 * 0.25f;
    scrollValue += gGameStatusPtr->backgroundMaxX * theta * (1 / 90.0f);

    if (fabsf(scrollValue - gBackroundLastScrollValue) < 0.3f) {
        scrollValue = gBackroundLastScrollValue;
    } else {
        gBackroundLastScrollValue = scrollValue;
    }

    while (scrollValue < 0.0f) {
        scrollValue += gGameStatusPtr->backgroundMaxX * 32;
    }

    bgXOffset = gGameStatusPtr->backgroundXOffset = ((s32)scrollValue) % gGameStatusPtr->backgroundMaxX;
    bgMaxX = gGameStatusPtr->backgroundMaxX;
    bgMaxY = gGameStatusPtr->backgroundMaxY;
    bgMinX = gGameStatusPtr->backgroundMinX;
    bgMinY = gGameStatusPtr->backgroundMinY;
    bg_zoom = pm_wide_cam(cam) && bgMinY == 20 && bgMaxY == 200 && bgMaxX == 296;

    uint32_t sv_[5]; void nd_uq_sync(void); nd_uq_sync(); nd_sky_ds_get(sv_); const uint32_t svf = sv_[0], svb = sv_[1], svp = sv_[2], svl = sv_[3], sve = sv_[4]; /* STATELEAK-SV: the sky's fog, blend, prim, env as the record left them */
    nd_pso_cyc(G_CYC_COPY);
    nd_pso_persp(G_TP_NONE);
    nd_pso_lut(G_TT_RGBA16);
    nd_pso_cc(G_CC_DECALRGB, G_CC_DECALRGB);
    nd_pso_rm(G_RM_NOOP, G_RM_NOOP2);
    if (bgMix) { /* BTLDIM: the mix stage gets P = shroud colour, A = fogA: P * A + M * (1 - A) per sky texel */
        nd_val_fog(fogR, fogG, fogB, fogA);
        nd_val_blend(fogR, fogG, fogB, 255);
        nd_pso_rm(PM_RM_SHROUD, G_RM_NOOP2);
    }
    if (bgRemap) { /* SKYTINT: out = texel * c1 + c2 */
        nd_pso_cyc(G_CYC_1CYCLE);
        nd_pso_cc(PM_CC_BG_REMAP, PM_CC_BG_REMAP);
        nd_pso_rm(G_RM_OPA_SURF, G_RM_OPA_SURF2);
        nd_val_prim(0, 0, r1, g1, b1, 255);
        nd_val_env(r2, g2, b2, 255);
        bg_tint = 1;
    }
    nd_pso_filt(G_TF_POINT);

    if (bg_fill) {
        nd_pso_cyc(G_CYC_FILL);
        nd_val_fill(PACK_FILL_COLOR(0, 0, 0, 1)); /* BG_PAL(1): the colour of every entry of the full black palette */
    } else if (!(gGameStatusPtr->backgroundFlags & BACKGROUND_FLAG_FOG) || bgMix || bgRemap || bgRoom) {
        nd_tex_load_tlut256(gGameStatusPtr->backgroundPalette);
    } else {
        nd_tex_load_tlut256(gBackgroundPalette);
    }

    if (!gBackroundWaveEnabled) {
        /* BG (port): no TMEM limit, so the whole sky is one bind. The screen rows come from source rows y0.. and then 0..y0-1. */
        {
            s32 h = gGameStatusPtr->backgroundMaxY;
            s32 y0 = gBackroundTextureYOffset;
            if (y0 >= h) {
                y0 -= h;
            }
            { /* BG1 debug switch bgrect: the sky bind and the source row offset of this frame */
                extern void pm_log_d(const char* fmt, ...);
                extern int pm_debug_has(const char* word);
                extern unsigned pm_frame_count(void);
                static int bgl = -1;
                if (bgl < 0) bgl = pm_debug_has("bgrect");
                if (bgl) pm_log_d("bgsky f%u w %d h %d y0 %d xoff %d minx %d miny %d", pm_frame_count(), bgMaxX, h, y0, bgXOffset, bgMinX, bgMinY);
            }
            if (!bg_fill) {
                nd_tex_load_tile(gGameStatusPtr->backgroundRaster, G_IM_FMT_CI, G_IM_SIZ_8b, bgMaxX, h, 0, 0, 295, h - 1, 0, G_TX_WRAP, G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            }
            /* INTERP12: the sky scroll slot. Texel of a screen x is x - minX - xOff (mod maxX), so the value is -xOff (in 1/32 texel) and the
             * wrap is maxX; the t value is the row offset y0 with wrap h. The t = 0.5 pass shifts both bands by the short way step change. */
            PM_SCROLL_S(appendGfx_background_texture, 1, -bgXOffset * 32, y0 * 32, bgMaxX * 32, h * 32,
                bg_sky_rows(bgMinX, bgMinY, bgXOffset, bgMaxX, 0, h - y0, y0 * 32);
                bg_sky_rows(bgMinX, bgMinY, bgXOffset, bgMaxX, h - y0, y0, 0));
            if (bg_fill) { /* DOORSKY: back to the COPY cycle the texture path leaves for the rest of the frame */
                bg_fill = 0;
                nd_pso_cyc(G_CYC_COPY);
            }
        }
    } else {
        lineHeight = 6;
        numLines = gGameStatusPtr->backgroundMaxY / lineHeight;
        extraHeight = gGameStatusPtr->backgroundMaxY % lineHeight;
        gBackroundWavePhase += TAU / 60; // 60 frames period
        for (i = 0; i < numLines; i++) {
            waveOffset = sin_rad(gBackroundWavePhase + i * (TAU / 15)) * 3.0f;
            bgXOffset = 2.0f * (gGameStatusPtr->backgroundXOffset + waveOffset);
            texOffsetY = gBackroundTextureYOffset + lineHeight * i;
            if (texOffsetY > gGameStatusPtr->backgroundMaxY) {
                texOffsetY -= gGameStatusPtr->backgroundMaxY;
            }
            nd_tex_load_tile(gGameStatusPtr->backgroundRaster + bgMaxX * texOffsetY, G_IM_FMT_CI, G_IM_SIZ_8b, bgMaxX, 6, 0, 0, 295, 5, 0, G_TX_WRAP, G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);

            bg_texrect( bgMinX * 4, (lineHeight * i + bgMinY) * 4,
                                                 (2 * bgXOffset + (bgMinX - 1)) * 4, (lineHeight * i + lineHeight - 1 + bgMinY) * 4,
                                                 G_TX_RENDERTILE, bgMaxX * 32 - bgXOffset * 16, 0, 4096, 1024);
            bg_texrect( bgXOffset * 2 + bgMinX * 4, (lineHeight * i + bgMinY) * 4,
                                                 (bgMaxX + bgMinX - 1) * 4, (lineHeight * i + lineHeight - 1 + bgMinY) * 4,
                                                 G_TX_RENDERTILE, 0, 0, 4096, 1024);
        }
        if (extraHeight != 0) {
            waveOffset = sin_rad(gBackroundWavePhase + i * (TAU / 15)) * 3.0f;
            bgXOffset = 2.0f * (gGameStatusPtr->backgroundXOffset + waveOffset);
            texOffsetY = gBackroundTextureYOffset + lineHeight * i;
            if (texOffsetY > gGameStatusPtr->backgroundMaxY) {
                texOffsetY -= gGameStatusPtr->backgroundMaxY;
            }
            nd_tex_load_tile(gGameStatusPtr->backgroundRaster + bgMaxX * texOffsetY, G_IM_FMT_CI, G_IM_SIZ_8b, bgMaxX, extraHeight, 0, 0, 295, extraHeight - 1, 0, G_TX_WRAP, G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
            bg_texrect( bgMinX * 4, (lineHeight * i + bgMinY) * 4,
                                                 (2 * bgXOffset + (bgMinX - 1)) * 4, (bgMaxY - 1 + bgMinY) * 4, /// @bug xh = 2 * bgXOffset + (bgMinX - 1) * 4
                                                 G_TX_RENDERTILE, bgMaxX * 32 - bgXOffset * 16, 0, 4096, 1024);
            bg_texrect( bgXOffset * 2  + bgMinX * 4, (lineHeight * i + bgMinY) * 4,
                                                 (bgMaxX + bgMinX - 1) * 4, (bgMaxY - 1 + bgMinY) * 4, /// @bug xh = 2 * bgXOffset + (bgMinX - 1) * 4
                                                 G_TX_RENDERTILE, 0, 0, 4096, 1024);
        }
    }
    if (bgMix) nd_pso_rm(G_RM_NOOP, G_RM_NOOP2); /* BTLDIM: back to the plain mode for the rest of the frame */
    if (bgRemap) { /* SKYTINT: back to the modes of the plain sky */
        bg_tint = 0;
        nd_pso_cyc(G_CYC_COPY);
        nd_pso_cc(G_CC_DECALRGB, G_CC_DECALRGB);
        nd_pso_rm(G_RM_NOOP, G_RM_NOOP2);
    }
    if (bgMix) { nd_nr(ND_FS_W0(ND_FS_FOG, 0u), svf); nd_nr(ND_FS_W0(ND_FS_BLEND, 0u), svb); } if (bgRemap) { nd_nr(ND_FS_W0(ND_FS_PRIM, svl), svp); nd_nr(ND_FS_W0(ND_FS_ENV, 0u), sve); } /* STATELEAK-RS */
}

void enable_background_wave(void) {
    gBackroundWaveEnabled = true;
}

void disable_background_wave(void) {
    gBackroundWaveEnabled = false;
}

// TODO figure out why it is needed
static const f32 rodata_padding[] = { 0.0f, 0.0f };
