/* CRASH2 host test: the decoded data address of the CRASH1 store (str r0,[r3,#0x444] with r3=0 gives 0x444), other forms, and refusals. */
#include <stdio.h>
#include <string.h>
#include "pm_crash_addr.h"

static int fails;
static void expect(const char* name, uint32_t insn, const uint32_t* r, int ok, uint32_t addr, const char* op) {
    uint32_t a = 0xdeadbeef;
    const char* o = "none";
    int got = pm_crash_addr_decode(insn, r, &a, &o);
    if (got != ok || (ok && (a != addr || strcmp(o, op) != 0))) {
        printf("crashaddr FAIL %s: got %d addr %08lx op %s\n", name, got, (unsigned long)a, o);
        fails++;
    }
}

int main(void) {
    uint32_t r[16];
    memset(r, 0, sizeof r);
    r[0] = 0x2017; r[3] = 0;
    /* CRASH1: e5830444 str r0,[r3,#0x444] */
    expect("crash store", 0xe5830444u, r, 1, 0x444u, "str");
    r[3] = 0x010a8ac0u;
    expect("ldr pre-indexed up", 0xe5930004u, r, 1, 0x010a8ac4u, "ldr");   /* ldr r0,[r3,#4] */
    expect("strb down", 0xe5430001u, r, 1, 0x010a8abfu, "strb");          /* strb r0,[r3,#-1] */
    r[5] = 0x10;
    expect("ldrh reg", 0xe19300b5u, r, 1, 0x010a8ad0u, "ldrh");           /* ldrh r0,[r3,r5] */
    expect("strh imm", 0xe1c300b2u, r, 1, 0x010a8ac2u, "strh");           /* strh r0,[r3,#2] */
    expect("bl not a load", 0xeb000010u, r, 0, 0, "");
    expect("ldm not a load", 0xe8bd4000u, r, 0, 0, "");
    expect("ldrd not decoded", 0xe1c300d0u, r, 0, 0, "");
    expect("unconditional", 0xf5d1f000u, r, 0, 0, "");
    {
        char buf[160];
        int n = pm_crash_addr_text(buf, sizeof buf, 0xe5830444u, r);
        r[3] = 0;
        n = pm_crash_addr_text(buf, sizeof buf, 0xe5830444u, r);
        if (strstr(buf, "decoded access 00000444 by str") == NULL) { printf("crashaddr FAIL text: %s", buf); fails++; }
        if (n <= 0 || n >= (int)sizeof buf) { printf("crashaddr FAIL length %d\n", n); fails++; }
    }
    if (fails) return 1;
    printf("crashaddr ok\n");
    return 0;
}
