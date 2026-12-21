/* nd_shape_conv_main.c: host command line of the shape converter (ASSETS S5: the converter itself is the library 3ds/src/nd_shape_conv.c).
 *
 * Usage: nd_shape_conv <asset_base> <out_dir> [bin|rom] [workers] [parts_dir]
 * parts_dir (SDPACK1, host test): also writes <name>.nds, .seam, .dlc there (the parts of each pack).
 *   default: reads <asset_base>/ver/us/baserom.z64
 *   bin: reads <asset_base>/assets/us/mapfs/geom/<name>_shape.bin instead of the ROM
 *   workers: 1..4 threads (PARCONV, the pthreads of this file; default 1). The output bytes do not depend on it.
 * Prints "shapeconv maps N bytes B reloc R nop P dlc sections S bytes D" and "dlc lists ..." on stdout; the timing line goes to stderr. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sys/time.h>
#include <unistd.h>
#include "nd_shape_conv.h"

typedef struct { void (*fn)(void*); void* arg; } HostThr;

static void* host_entry(void* p) {
    HostThr* h = (HostThr*)p;
    void (*fn)(void*) = h->fn;
    void* a = h->arg;
    free(h);
    fn(a);
    return NULL;
}

static void* host_spawn(void (*fn)(void*), void* arg, unsigned idx) {
    HostThr* h;
    pthread_t* t;
    (void)idx;
    h = (HostThr*)malloc(sizeof *h);
    t = (pthread_t*)malloc(sizeof *t);
    if (!h || !t) { free(h); free(t); return NULL; }
    h->fn = fn;
    h->arg = arg;
    if (pthread_create(t, NULL, host_entry, h) != 0) { free(h); free(t); return NULL; }
    return t;
}

static void host_join(void* handle) {
    pthread_t* t = (pthread_t*)handle;
    pthread_join(*t, NULL);
    free(t);
}

static unsigned host_ms(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (unsigned)(tv.tv_sec * 1000u + tv.tv_usec / 1000u);
}

static void host_sleep(unsigned ms) { usleep(ms * 1000u); }

int main(int argc, char** argv) {
    char rom[4096];
    char geom[4096];
    NdShapeConvStats st;
    NdShapeThr thr;
    const int bin = argc >= 4 && strcmp(argv[3], "bin") == 0;
    const unsigned workers = argc >= 5 ? (unsigned)atoi(argv[4]) : 1u;
    if (argc < 3 || argc > 6 || (argc >= 4 && !bin && strcmp(argv[3], "rom") != 0) || workers < 1u || workers > 4u) {
        fprintf(stderr, "usage: nd_shape_conv <asset_base> <out_dir> [bin|rom] [workers 1..4]\n  bin: read <asset_base>/assets/us/mapfs/geom/*_shape.bin instead of the ROM\n");
        return 2;
    }
    memset(&st, 0, sizeof st);
    memset(&thr, 0, sizeof thr);
    thr.spawn = host_spawn;
    thr.join = host_join;
    thr.ms = host_ms;
    thr.sleep_ms = host_sleep;
    snprintf(rom, sizeof rom, "%s/ver/us/baserom.z64", argv[1]);
    if (bin) {
        snprintf(geom, sizeof geom, "%s/assets/us/mapfs/geom", argv[1]);
        st.bin_dir = geom;
    }
    st.workers = workers;
    st.parts_dir = argc >= 6 ? argv[5] : NULL;
    st.thr = &thr;
    if (nd_shape_conv_run(rom, argv[2], &st) != 0) return 1;
    printf("shapeconv maps %u bytes %u reloc %u nop %u dlc sections %u bytes %u\n", st.maps, st.bytes, st.reloc, st.nop, st.dlc_secs, st.dlc_bytes);
    printf("dlc lists %u sections %u refused %u missing %u fullbad %u maxkb %u maxlists %u\n", st.dlc_lists, st.dlc_secs, st.dlc_refused, st.dlc_missing, st.dlc_fullbad, (st.dlc_maxb + 1023u) >> 10, st.dlc_maxl);
    fprintf(stderr, "shapeconv time conv_ms %u write_ms %u workers %u\n", st.conv_ms, st.write_ms, workers); /* stderr: the stdout summary is compared by the tests */
    return 0;
}
