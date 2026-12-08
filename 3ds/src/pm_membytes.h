/* pm_membytes.h: switch membytes (debug tool). Bytes per buffer that the CPU writes and the PICA reads, per frame. See pm_membytes.c. */
#pragma once
enum { MB_W_RINGV, MB_W_RINGI, MB_W_STATV, MB_W_STATI, MB_W_CMD, MB_W_KC, MB_W_TEXUP,
       MB_R_RINGV, MB_R_RINGI, MB_R_STATV, MB_R_STATI, MB_R_CMD, MB_R_KC, MB_R_TEXLIN, MB_R_TEXVRAM, MB_R_OTHER, MB_N };
extern int pm_mb_on;
extern unsigned pm_mb_b[MB_N];
#define MB_ADD(k, n) do { if (__builtin_expect(pm_mb_on, 0)) pm_mb_b[k] += (unsigned)(n); } while (0)
/* the L frame end: cb[0, words) is every command list of the frame; sidx is the static index area; kcw the words copied to kc_buf (0 none) */
void pm_mb_frame(const unsigned* cb, unsigned words, const unsigned short* sidx, unsigned nsidx, unsigned kcw);
/* the key frame shown from the copy: the PICA reads the copy (kcw words) and the buffers of the L frame again */
void pm_mb_key(unsigned kcw);
