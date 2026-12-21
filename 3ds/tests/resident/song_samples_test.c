/* STREAM8 host unit: replays the sound start rule per song on a cache of a given size (48 MB, 64 MB), from the committed
 * 3ds/tests/resident/song_samples.tsv (made by 3ds/tools/song_samples_from_log.py from the songscan log).
 *
 * Model of the rule in pm_dspaud.c (cache_room, pre_drain, cache_get, pm_dspa_predecode) and pm_os.c pm_rom_pin_set:
 *  - a song change unpins the previous song's entries; the new song's samples are predecoded (the entry needs room:
 *    evict the oldest unpinned entry until it fits; no room = not warmed) and pinned;
 *  - a sound start of a sample of the song is a hit (no read) or a miss. A miss on the render thread is a render SD read
 *    (streamed sample) and a dropped voice when no room can be made.
 * Stub reader: every copy returns the tsv byte count (the ROM is not on the host; the byte equality is OPEN, see the handback).
 * Usage: song_samples_test <song_samples.tsv> [cache MB ...]  (default 48 and 64). Exit 1 when a drop or a render read occurs. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXROW 8192
#define MAXSONG 512
#define ALIGN 128u

typedef struct { int song; unsigned off, bytes; } Row;
typedef struct { unsigned off, bytes; int pins; unsigned stamp; int used; } Ent;

static Row rows[MAXROW];
static int nrows;
static Ent ents[MAXROW];
static unsigned cache_used, cache_budget, clock_;
static unsigned render_sd_reads, drops, predec_fail;

static int find(unsigned off) {
    for (int i = 0; i < MAXROW; i++) if (ents[i].used && ents[i].off == off) return i;
    return -1;
}
/* make room for need bytes: evict the oldest unpinned entry until it fits. 1 = room made. */
static int room(unsigned need) {
    while (cache_used + need > cache_budget) {
        int old = -1;
        for (int i = 0; i < MAXROW; i++)
            if (ents[i].used && ents[i].pins == 0 && (old < 0 || ents[i].stamp < ents[old].stamp)) old = i;
        if (old < 0) return 0;
        cache_used -= ents[old].bytes;
        ents[old].used = 0;
    }
    return 1;
}
static int slot(void) {
    for (int i = 0; i < MAXROW; i++) if (!ents[i].used) return i;
    return -1;
}
static unsigned rnd_(unsigned b) { return (b + ALIGN - 1) & ~(ALIGN - 1); }

/* one entry of the song: the copy of the stub reader (bytes returned = tsv bytes) */
static int add_entry(const Row* r) {
    int f = find(r->off);
    if (f >= 0) return 1;
    unsigned need = rnd_(r->bytes);
    if (need > cache_budget || !room(need)) return 0;
    int s = slot();
    if (s < 0) return 0;
    ents[s].used = 1; ents[s].off = r->off; ents[s].bytes = need; ents[s].pins = 0; ents[s].stamp = clock_;
    cache_used += need;
    return 1;
}

static int load(const char* path) {
    FILE* f = fopen(path, "r");
    char line[512];
    if (!f) { fprintf(stderr, "song_samples_test: no %s (run song_samples_from_log.py on the songscan log)\n", path); return 0; }
    if (!fgets(line, sizeof line, f)) { fclose(f); return 0; }
    while (fgets(line, sizeof line, f)) {
        Row r;
        if (sscanf(line, "%d\t%x\t%u", &r.song, &r.off, &r.bytes) != 3) continue;
        if (nrows < MAXROW) rows[nrows++] = r;
    }
    fclose(f);
    return nrows > 0;
}

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: song_samples_test <song_samples.tsv> [MB ...]\n"); return 2; }
    if (!load(argv[1])) return 2;
    unsigned mbs[2] = { 48, 64 };
    int nmb = 2;
    if (argc > 2) { nmb = argc - 2; for (int k = 0; k < nmb && k < 2; k++) mbs[k] = (unsigned)atoi(argv[2 + k]); }
    int fails = 0;
    for (int k = 0; k < nmb; k++) {
        cache_budget = mbs[k] * 1024u * 1024u;
        memset(ents, 0, sizeof ents);
        cache_used = 0; clock_ = 0; render_sd_reads = 0; drops = 0; predec_fail = 0;
        unsigned best_kb = 0; int best_song = -1, nonfit = 0, nsongs = 0;
        int prev_song = -1000;
        static int seen[MAXSONG];
        memset(seen, 0, sizeof seen);
        for (int i = 0; i < nrows; i++) {
            int song = rows[i].song;
            if (song < 0 || song >= MAXSONG || seen[song]) continue;
            seen[song] = 1; nsongs++;
            /* song union: unique offsets of this song */
            unsigned uni = 0;
            for (int j = 0; j < nrows; j++) {
                if (rows[j].song != song) continue;
                int dup = 0;
                for (int q = 0; q < j && !dup; q++) if (rows[q].song == song && rows[q].off == rows[j].off) dup = 1;
                if (!dup) uni += rnd_(rows[j].bytes);
            }
            if (uni / 1024u > best_kb) { best_kb = uni / 1024u; best_song = song; }
            /* song change: unpin the previous song's entries */
            for (int e = 0; e < MAXROW; e++) if (ents[e].used) ents[e].pins = 0;
            clock_++;
            /* predecode warm and pin */
            int song_fit = 1;
            for (int j = 0; j < nrows; j++) {
                if (rows[j].song != song) continue;
                clock_++;
                if (!add_entry(&rows[j])) { predec_fail++; song_fit = 0; continue; }
                int e = find(rows[j].off);
                if (e >= 0) { ents[e].pins++; ents[e].stamp = clock_; }
            }
            if (!song_fit) nonfit++;
            /* the voice starts of this song: a hit reads nothing; a miss is a render SD read and a drop */
            for (int j = 0; j < nrows; j++) {
                if (rows[j].song != song) continue;
                int e = find(rows[j].off);
                if (e >= 0) { ents[e].stamp = clock_; continue; }
                render_sd_reads++;
                if (!add_entry(&rows[j])) drops++;
            }
            prev_song = song;
        }
        printf("cache %u MB: songs %d, dropped voices %u, render SD reads %u, predecode not warmed %u, songs not fitting %d\n",
               mbs[k], nsongs, drops, render_sd_reads, predec_fail, nonfit);
        printf("cache %u MB: largest song union %u KB (song %d) of %u KB cache\n", mbs[k], best_kb, best_song, (unsigned)(cache_budget / 1024u));
        if (drops || render_sd_reads) fails++;
        (void)prev_song;
    }
    printf("song_samples_test: %s\n", fails ? "FAIL" : "ok");
    return fails ? 1 : 0;
}
