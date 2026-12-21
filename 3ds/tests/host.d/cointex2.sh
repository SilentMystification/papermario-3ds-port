#!/bin/sh
# HOSTTIER: fast
# COINTEX2: the texture warm (3ds/src/nd_warm.c, the real file). It records the exact pm_tex_load arguments of the first real bind of each noted
# source (nd_warm_record) and replays them as warm loads (set_wrap, load, pin) with the same arguments, a few a step (nd_warm_step).
# COINTEX2b: one pm_gpu_flush per slice (not per record). Event layout of one slice: flush, then wrap, load, pin per record.
# Checks: a record of a noted source with a new palette or window is a new entry; a repeat and an un-noted source are not; the replay of every
# record equals its first bind (args and order); one flush per slice; the step budget splits 5 records as 2+2+1 and ends idle; reset clears.
# Prints `cointex2 ok`.
# Seeded faults (each must print FAIL): the replay skips the last record; the replay swaps width and height; the replay does not pin;
# the record keeps un-noted sources; the flush is per record (the COINTEX2b fix reverted).
N=/tmp/cointex2; rm -rf $N; mkdir -p $N/inc
cat > $N/inc/nd_api.h <<'EOT'
typedef struct NdBindDesc { const void* src; const void* pal; int pal_n; unsigned fmt, siz; int stride, x0, y0, w, h; unsigned wrap[4]; int sz[4]; } NdBindDesc;
EOT
echo 'void pm_gpu_flush(void);' > $N/inc/pm_gpu.h
printf '%s\n' 'void pm_tex_set_wrap(unsigned, unsigned, unsigned, unsigned);' 'int pm_tex_load(const void*, unsigned, unsigned, int, int, const void*, int, int);' 'void pm_tex_pin_cur(unsigned);' > $N/inc/pm_tex.h
echo 'void pm_wq_post_reader(void (*fn)(void*), void* arg, unsigned size);' > $N/inc/pm_port.h
cp 3ds/src/nd_warm.c $N/warm.c
cat > $N/main.c <<'EOT'
#include <stdio.h>
#include <string.h>
#include "nd_api.h"
void pm_gpu_flush(void); void pm_tex_set_wrap(unsigned, unsigned, unsigned, unsigned);
int pm_tex_load(const void*, unsigned, unsigned, int, int, const void*, int, int); void pm_tex_pin_cur(unsigned);
void pm_wq_post_reader(void (*fn)(void*), void* arg, unsigned size);
typedef struct { int k; const void* src; const void* pal; unsigned fmt, siz; int w, h, pal_n, stride; unsigned wr[4]; unsigned pin; } Ev; /* k: 1 flush, 2 wrap, 3 load, 4 pin */
static Ev ev[256]; static int nev; static Ev wrapev;
void pm_gpu_flush(void) { ev[nev++].k = 1; }
void pm_tex_set_wrap(unsigned a, unsigned b, unsigned c, unsigned d) { Ev e = {0}; e.k = 2; e.wr[0] = a; e.wr[1] = b; e.wr[2] = c; e.wr[3] = d; ev[nev++] = e; }
int pm_tex_load(const void* s, unsigned f, unsigned z, int w, int h, const void* p, int pn, int st) { Ev e = {0}; e.k = 3; e.src = s; e.fmt = f; e.siz = z; e.w = w; e.h = h; e.pal = p; e.pal_n = pn; e.stride = st; ev[nev++] = e; return 1; }
void pm_tex_pin_cur(unsigned fr) { ev[nev].k = 4; ev[nev++].pin = fr; }
void pm_wq_post_reader(void (*fn)(void*), void* arg, unsigned size) { (void)size; fn(arg); }
void nd_warm_note_src(const void*); void nd_warm_record(const NdBindDesc*); void nd_warm_reset(void); void nd_warm_begin(void); void nd_warm_step(int);
int nd_warm_count(void); int nd_warm_pending(void); void nd_warm_replay(int, int);
static char A[8], B[8], C[8], P1[32], P2[32];
static NdBindDesc mk(const void* s, const void* p, int w, int h, int st, unsigned w0) { NdBindDesc d; memset(&d, 0, sizeof d); d.src = s; d.pal = p; d.pal_n = 16; d.fmt = 2; d.siz = 0; d.stride = st; d.w = w; d.h = h; d.wrap[0] = w0; d.wrap[1] = 1; d.wrap[2] = 8; d.wrap[3] = 8; return d; }
static int chk(int cond, const char* what) { if (!cond) printf("cointex2 FAIL %s\n", what); return cond; }
int main(void) {
    int ok = 1;
    NdBindDesc r[6];
    r[0] = mk(A, P1, 24, 24, 32, 2); r[1] = mk(A, P2, 24, 24, 32, 2); r[2] = mk(B, P1, 32, 32, 40, 2); r[3] = mk(B, P1, 24, 16, 32, 0); r[4] = mk(A, P1, 24, 24, 32, 3);
    r[5] = mk(C, P1, 24, 24, 32, 2); /* never noted */
    nd_warm_note_src(A); nd_warm_note_src(B); nd_warm_note_src(A);
    for (int i = 0; i < 6; i++) nd_warm_record(&r[i]);
    nd_warm_record(&r[0]); nd_warm_record(&r[3]); /* repeats */
    ok &= chk(nd_warm_count() == 5, "count");
    nd_warm_replay(0, 5);
    ok &= chk(nev == 16, "event count");
    ok &= chk(ev[0].k == 1, "one flush first");
    for (int i = 0; i < 5 && nev == 16; i++) {
        const Ev* f = &ev[1 + i * 3]; const NdBindDesc* d = &r[i];
        ok &= chk(f[0].k == 2 && f[1].k == 3 && f[2].k == 4, "order");
        ok &= chk(f[0].wr[0] == d->wrap[0] && f[0].wr[1] == d->wrap[1] && f[0].wr[2] == d->wrap[2] && f[0].wr[3] == d->wrap[3], "wrap");
        ok &= chk(f[1].src == d->src && f[1].pal == d->pal && f[1].fmt == d->fmt && f[1].siz == d->siz && f[1].w == d->w && f[1].h == d->h && f[1].pal_n == d->pal_n && f[1].stride == d->stride, "load args");
        ok &= chk(f[2].pin > 0, "pin");
    }
    nev = 0;
    nd_warm_begin();
    ok &= chk(nd_warm_pending(), "pending");
    nd_warm_step(2); ok &= chk(nev == 7 && nd_warm_pending(), "step 1");
    nd_warm_step(2); ok &= chk(nev == 14 && nd_warm_pending(), "step 2");
    nd_warm_step(2); ok &= chk(nev == 18 && !nd_warm_pending(), "step 3");
    nd_warm_step(2); ok &= chk(nev == 18, "idle");
    nd_warm_reset();
    ok &= chk(nd_warm_count() == 0 && !nd_warm_pending(), "reset");
    printf(ok ? "cointex2 ok\n" : "cointex2 FAIL\n");
    return !ok;
}
EOT
cp $N/warm.c $N/w0.c
sed 's/int end = w->from + w->n < warm_n ? w->from + w->n : warm_n;/int end = w->from + w->n < warm_n ? w->from + w->n - 1 : warm_n - 1;/' $N/warm.c > $N/w1.c
sed 's/pm_tex_load(d->src, d->fmt, d->siz, d->w, d->h,/pm_tex_load(d->src, d->fmt, d->siz, d->h, d->w,/' $N/warm.c > $N/w2.c
sed 's/^    pm_tex_pin_cur(WARM_PIN_FRAMES);//' $N/warm.c > $N/w3.c
sed 's/if (i == warm_src_n) return;//' $N/warm.c > $N/w4.c
sed -e 's/^    pm_tex_set_wrap(d->wrap\[0\]/    pm_gpu_flush();\n&/' -e '/the flush of the first record/d' $N/warm.c > $N/w5.c
for k in 1 2 3 4 5; do cmp -s $N/w$k.c $N/warm.c && { echo "cointex2 seed$k not made"; exit 1; }; done
for k in 0 1 2 3 4 5; do
  sh 3ds/tools/hostlink.sh -w -I$N/inc -o $N/t$k $N/main.c $N/w$k.c || { echo "cointex2 FAIL build $k"; exit 1; }
  if [ $k = 0 ]; then continue; fi
  got=$($N/t$k | tail -1)
  case "$got" in "cointex2 FAIL"*) ;; *) echo "cointex2 seed$k fault not seen: [$got]"; exit 1;; esac
done
$N/t0
