/* INTERP9: nd_amap (nd_amap.h) on hand-set translates and sizes, and the fill word decode of an anchored rectangle.
 * Built by 3ds/tests/host.d/interp9.sh. -DAMAP_FAULT (the key translate in place of the L translate) must fail. */
#include <stdio.h>
#include <stdint.h>
#include "nd_amap.h"
#include "nd_nr.h"
#define FILL_SX10(v) ((int)(((v) & 0x3ffu) << 22) >> 22)
int main(void) {
    int bad = 0;
    if (nd_amap(12.f, 10.f, 20.f, 20.f, 10) != 12) { printf("interp9 FAIL translate v10\n"); bad = 1; }
    if (nd_amap(12.f, 10.f, 24.f, 20.f, 10) != 12) { printf("interp9 FAIL size v10\n"); bad = 1; }
    if (nd_amap(12.f, 10.f, 24.f, 20.f, 30) != 36) { printf("interp9 FAIL size v30\n"); bad = 1; }
    if (nd_amap(12.f, 10.f, 24.f, 0.f, 30) != 32) { printf("interp9 FAIL sK0 shift\n"); bad = 1; }
    {
        uint32_t w = ND_NR_XY10(-3, 7) | ND_NR_ANCHOR;
        if (FILL_SX10(w >> 14) != -3 || FILL_SX10(w >> 2) != 7) { printf("interp9 FAIL fill decode\n"); bad = 1; }
    }
    if (bad) return 1;
    printf("interp9 ok\n");
    return 0;
}
