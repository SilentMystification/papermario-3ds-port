/* SRMAP host test: the pure range mapping of nd_srmap.h. Exit 1 on any failure. */
#include <stdio.h>
#include "nd_srmap.h"

static int fails;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL %s\n", what); fails++; } } while (0)

int main(void) {
    const uint32_t n = 240u * 400u * 4u;
    const uint32_t cv = 0x1F000000u, dv = cv + n; /* the depth buffer right after the colour buffer */
    const uint32_t rcv = 0x1F800000u, rdv = rcv + n;
    const uint32_t cp = 0x0A000000u, dp = cp + n, rcp = 0x0C000000u, rdp = rcp + n;
    const uint32_t from[4] = { cv, dv, cp, dp }, to[4] = { rcv, rdv, rcp, rdp };
    uint32_t s, e;

    s = cv; e = cv + n;
    CHECK(sr_map_span(&s, &e, n, from, to) == 1 && s == rcv && e == rcv + n, "colour block [cv, cv+n) -> [rcv, rcv+n)");

    s = dv; e = dv + n;
    CHECK(sr_map_span(&s, &e, n, from, to) == 1 && s == rdv && e == rdv + n, "depth block [dv, dv+n) -> [rdv, rdv+n) with dv == cv+n");

    s = cv - 64u; e = cv;
    CHECK(sr_map_span(&s, &e, n, from, to) == 1 && s == cv - 64u && e == cv, "block ending at cv stays");

    s = cv + 1000u; e = cv + n;
    CHECK(sr_map_span(&s, &e, n, from, to) == 1 && s == rcv + 1000u && e == rcv + n, "band [cv+a, cv+n) -> [rcv+a, rcv+n)");

    s = 0u; e = 0u;
    CHECK(sr_map_span(&s, &e, n, from, to) == 1 && s == 0u && e == 0u, "buffer 0 stays 0");

    s = 0x30000000u; e = 0x30000100u;
    CHECK(sr_map_span(&s, &e, n, from, to) == 1 && s == 0x30000000u && e == 0x30000100u, "unrelated VRAM range stays");

    s = cv + 100u; e = cv + 50u;
    CHECK(sr_map_span(&s, &e, n, from, to) == 0, "end below start is refused");

    CHECK(sr_map_addr(cv, n, from, to) == rcv, "single colour address maps");
    CHECK(sr_map_addr(dv + 4u, n, from, to) == rdv + 4u, "single depth address maps");
    CHECK(sr_map_addr(cv + n, n, from, to) == rdv, "address at the end of colour is the depth start, maps to targetR depth");
    CHECK(sr_map_addr(cp + 8u, n, from, to) == rcp + 8u, "physical colour address maps");
    CHECK(sr_map_addr(0u, n, from, to) == 0u, "address 0 stays");

    if (fails) return 1;
    printf("srmap1 PASS\n");
    return 0;
}
