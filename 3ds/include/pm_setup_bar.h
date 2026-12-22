/* pm_setup_bar.h: the progress math and the text bar of the first-time setup (pure C, host safe; see pm_setup_bar.c). */
#ifndef PM_SETUP_BAR_H
#define PM_SETUP_BAR_H

/* Fraction done in permille (0..1000) of the weight: done maps weighted by their bytes over the total weight. 0 when total is 0. */
unsigned pm_bar_permille(unsigned long long done_w, unsigned long long total_w);
/* Seconds left: elapsed_ms * (total - done) / done (the rate of the done part). 0 when nothing is done yet (unknown). */
unsigned pm_bar_eta_s(unsigned elapsed_ms, unsigned long long done_w, unsigned long long total_w);
/* "[####----]" with cells characters: the filled part is permille * cells / 1000, rounded down. out holds at least cells + 3 bytes. */
void pm_bar_text(char* out, unsigned n, unsigned cells, unsigned permille);
/* "m:ss" below an hour, "h:mm:ss" from it. out holds at least 12 bytes. */
void pm_fmt_hms(char* out, unsigned n, unsigned secs);

/* The worker count of the first-time setup (PARCONV rule): N3DS and O3DS with the core 1 limit set (cpu_ok) may use 2 workers
 * (N3DS cores 0 and 2, O3DS cores 0 and 1), when the free application memory minus a 12 MB reserve holds 2 workers of 10 MB each.
 * Otherwise 1. free_bytes: the application region size minus its used bytes at the setup start. */
unsigned pm_setup_pick_workers(int n3ds, int cpu_ok, unsigned long long free_bytes);
/* SETUP4: 1 when the top screen text must be drawn: last is the text drawn before (NULL: none yet), text the new one. */
int pm_setup_redraw_due(const char* last, const char* text);

#endif
