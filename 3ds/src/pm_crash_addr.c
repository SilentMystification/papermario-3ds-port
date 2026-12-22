/* pm_crash_addr.c: see pm_crash_addr.h. Pure C (the host unit 3ds/tests/host.d/crashaddr.sh builds it). */
#include <stdio.h>
#include "pm_crash_addr.h"

int pm_crash_addr_decode(uint32_t insn, const uint32_t r[16], uint32_t* addr, const char** op) {
    uint32_t rn = (insn >> 16) & 15u, p = (insn >> 24) & 1u, u = (insn >> 23) & 1u, b = (insn >> 22) & 1u, l = (insn >> 20) & 1u;
    uint32_t off, base;
    if (((insn >> 28) & 15u) == 15u) return 0; /* unconditional space: not a load or store */
    if (((insn >> 26) & 3u) == 1u) { /* single data transfer: LDR, STR, LDRB, STRB */
        if ((insn >> 25) & 1u) {
            if (((insn >> 4) & 0xffu) != 0) return 0; /* a shifted register offset: not decoded */
            off = r[insn & 15u];
        } else {
            off = insn & 0xfffu;
        }
        const char* name = l ? (b ? "ldrb" : "ldr") : (b ? "strb" : "str");
        base = r[rn];
        *addr = p ? (u ? base + off : base - off) : base;
        *op = name;
        return 1;
    }
    if (((insn >> 25) & 7u) == 0 && ((insn >> 7) & 1u) && ((insn >> 4) & 1u)) { /* halfword and signed transfer */
        uint32_t sh = (insn >> 5) & 3u;
        const char* name;
        if (sh == 0) return 0; /* multiply and swap space */
        if (l) name = sh == 1 ? "ldrh" : sh == 2 ? "ldrsb" : "ldrsh";
        else if (sh == 1) name = "strh";
        else return 0; /* LDRD and STRD: not decoded */
        if (b) { /* immediate offset (bit 22) */
            off = (((insn >> 8) & 15u) << 4) | (insn & 15u);
        } else {
            if (((insn >> 8) & 15u) != 0) return 0;
            off = r[insn & 15u];
        }
        base = r[rn];
        *addr = p ? (u ? base + off : base - off) : base;
        *op = name;
        return 1;
    }
    return 0;
}

int pm_crash_addr_text(char* buf, unsigned size, uint32_t insn, const uint32_t r[16]) {
    uint32_t addr = 0;
    const char* op = "";
    int n;
    if (size == 0) return 0;
    if (pm_crash_addr_decode(insn, r, &addr, &op))
        n = snprintf(buf, size, "[CRASH] decoded access %08lx by %s (insn %08lx)\n", (unsigned long)addr, op, (unsigned long)insn);
    else
        n = snprintf(buf, size, "[CRASH] insn %08lx at the fault: not a load or store, access not decoded\n", (unsigned long)insn);
    if (n < 0) return 0;
    return (unsigned)n < size ? n : (int)size - 1;
}
