/* MENUMEM host test: the few libctru names pm_options_ui.c uses (key bits, the chainloader, the sleep). Not the devkit header. */
#ifndef MENUMEM_3DS_STUB_H
#define MENUMEM_3DS_STUB_H
#include <stdint.h>
typedef int64_t s64;
typedef uint32_t u32;
#define KEY_A (1u << 0)
#define KEY_B (1u << 1)
#define KEY_SELECT (1u << 2)
#define KEY_START (1u << 3)
#define KEY_X (1u << 10)
#define KEY_L (1u << 9)
#define KEY_R (1u << 8)
int aptClearChainloader(void);
void svcSleepThread(s64 ns);
#endif
