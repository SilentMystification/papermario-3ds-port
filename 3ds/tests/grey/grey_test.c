/* GREYSTEREO: pm_grey_bgr8 and pm_grey_eyes (3ds/include/pm_grey.h) on a recorded 16 x 16 BGR8 buffer.
 * old_loop is the loop that pm_gpu_menu_grey had before the move (copied here): mono must match it byte for byte.
 * Exit 0 and prints "grey ok 6". Each failed check adds 1 to the exit code and prints "grey FAIL <check>". */
#include <stdio.h>
#include <string.h>
#include "pm_grey.h"

#define W 16
#define H 16
#define N (W * H * 3)

static unsigned char rec[N]; /* the recorded input: byte i = (i * 37 + 11) & 255 */

static void old_loop(unsigned char* fb, size_t n) { /* the pre-move loop of pm_gpu_menu_grey */
    size_t i;
    for (i = 0; i + 2 < n; i += 3) {
        unsigned y = (77u * fb[i + 2] + 150u * fb[i + 1] + 29u * fb[i]) >> 9;
        fb[i] = (unsigned char)y; fb[i + 1] = (unsigned char)y; fb[i + 2] = (unsigned char)y;
    }
}

int main(void) {
    unsigned char a[N], b[N], r[N], ro[N];
    int fails = 0;
    size_t i;
    for (i = 0; i < N; i++) rec[i] = (unsigned char)((i * 37u + 11u) & 255u);

    /* 1: the new loop equals the old loop on the recorded buffer */
    memcpy(a, rec, N); memcpy(b, rec, N);
    pm_grey_bgr8(a, N); old_loop(b, N);
    if (memcmp(a, b, N) != 0) { printf("grey FAIL bgr8 differs from the old loop\n"); fails++; }

    /* 2: first pixel: B 11, G 48, R 85 -> (77*85 + 150*48 + 29*11) >> 9 = 14064 >> 9 = 27 */
    if (a[0] != 27 || a[1] != 27 || a[2] != 27) { printf("grey FAIL pixel 0 is %d %d %d, want 27\n", a[0], a[1], a[2]); fails++; }

    /* 3: mono: the left buffer greyed as the old loop, the right buffer not touched */
    memcpy(a, rec, N); memcpy(r, rec, N); memcpy(ro, rec, N);
    if (pm_grey_eyes(0, a, r, N) != 1) { printf("grey FAIL mono count\n"); fails++; }
    if (memcmp(a, b, N) != 0) { printf("grey FAIL mono left differs\n"); fails++; }
    if (memcmp(r, ro, N) != 0) { printf("grey FAIL mono right changed\n"); fails++; }

    /* 4: stereo: both buffers greyed as the old loop */
    memcpy(a, rec, N); memcpy(r, rec, N);
    if (pm_grey_eyes(1, a, r, N) != 2) { printf("grey FAIL stereo count\n"); fails++; }
    if (memcmp(a, b, N) != 0) { printf("grey FAIL stereo left differs\n"); fails++; }
    if (memcmp(r, b, N) != 0) { printf("grey FAIL stereo right differs (right eye left out?)\n"); fails++; }

    /* 5: stereo with no right buffer: the left only */
    memcpy(a, rec, N);
    if (pm_grey_eyes(1, a, NULL, N) != 1) { printf("grey FAIL stereo no-right count\n"); fails++; }

    /* 6: a 16 x 16 buffer of 0 stays 0, 255 white stays 127 (255 * 256 >> 9) */
    memset(a, 0, N); pm_grey_bgr8(a, N);
    if (a[0] != 0 || a[N - 1] != 0) { printf("grey FAIL black\n"); fails++; }
    memset(a, 255, N); pm_grey_bgr8(a, N);
    if (a[0] != 127 || a[N - 1] != 127) { printf("grey FAIL white\n"); fails++; }

    if (fails == 0) printf("grey ok 6\n");
    return fails;
}
