/* GREYSTEREO: the Select menu grey pass (pm_gpu.c pm_gpu_menu_grey) as plain code, so the host test (3ds/tests/grey) runs it.
 * BGR8 buffer: fb[i] = B, fb[i + 1] = G, fb[i + 2] = R. Luma y = (77 R + 150 G + 29 B) >> 9 (the coefficients sum to 256: half
 * brightness, greyscale), written into all three bytes of the pixel. */
#ifndef PM_GREY_H
#define PM_GREY_H
#include <stddef.h>

static inline void pm_grey_bgr8(unsigned char* fb, size_t n) {
    size_t i;
    for (i = 0; i + 2 < n; i += 3) {
        unsigned y = (77u * fb[i + 2] + 150u * fb[i + 1] + 29u * fb[i]) >> 9;
        fb[i] = (unsigned char)y; fb[i + 1] = (unsigned char)y; fb[i + 2] = (unsigned char)y;
    }
}

/* The left buffer always (when given). The right buffer too, only in a stereo frame. Returns the number of buffers greyed. */
static inline int pm_grey_eyes(int stereo, unsigned char* left, unsigned char* right, size_t n) {
    int k = 0;
    if (left) { pm_grey_bgr8(left, n); k++; }
    if (stereo && right) { pm_grey_bgr8(right, n); k++; }
    return k;
}

#endif
