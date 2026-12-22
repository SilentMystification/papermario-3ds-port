/* pm_crash_addr.h: the data address of a faulting ARM load or store, decoded from the instruction at the fault pc (CRASH2). */
#ifndef PM_CRASH_ADDR_H
#define PM_CRASH_ADDR_H
#include <stdint.h>

/* r[0..12] = r0..r12, r[13] = sp, r[14] = lr, r[15] = the pc of the access (the pc of the instruction + 8, the ARM read of r15).
 * Returns 1 with *addr, *op set for a single data transfer (LDR, STR, LDRB, STRB) or a halfword transfer (LDRH, STRH, LDRSB, LDRSH)
 * whose base is a register and whose offset is an immediate or an unshifted register. Returns 0 for anything else. */
int pm_crash_addr_decode(uint32_t insn, const uint32_t r[16], uint32_t* addr, const char** op);

/* One text line for the crash log: the decoded address and the instruction, or "not decoded". Returns the length (no more than size-1). */
int pm_crash_addr_text(char* buf, unsigned size, uint32_t insn, const uint32_t r[16]);

#endif
