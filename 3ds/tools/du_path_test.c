/* du_path_test.c: host test of the devupdate name mapping (files.c du_files_path, ASSETS10 choice C).
 * Compiled with the kit's files.c and the stubs below (no SD, no network). The names:
 *   "data" and "data/<path>" go to files_data_dir when the app set one;
 *   every other name stays under files_dir (queue/);
 *   "..", "." parts, a leading "/", an empty part, a trailing "/" and an empty name are refused.
 * Usage: du_path_test (no arguments). Exit 1 on any fail.
 * Build: sh 3ds/tools/du_path_test.sh (it also runs a seeded fault: a copy of files.c without the ".." check must fail). */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

static DevUpdateConfig s_test;
static int fails;

const DevUpdateConfig* du_cfg(void) { return &s_test; }
void du_log(int level, const char* fmt, ...) { (void)level; (void)fmt; }
void du_send_line(int fd, const char* fmt, ...) { (void)fd; (void)fmt; }
void du_send_all(int fd, const char* s, size_t n) { (void)fd; (void)s; (void)n; }
int du_recv_some(int fd, void* buf, size_t n, int timeout_ms) { (void)fd; (void)buf; (void)n; (void)timeout_ms; return 0; }
static uint8_t s_chunk[16];
uint8_t* du_buf(void) { return s_chunk; }
uint32_t du_crc_update(uint32_t crc, const uint8_t* p, uint32_t n) { (void)p; (void)n; return crc; }

#define DATA "sdmc:/3ds/PaperMario/data"
#define QUEUE "queue"

static void expect_path(const char* rel, const char* want, const char* what) {
    char out[256];
    int ok = du_files_path(out, sizeof out, rel);
    if (!ok || strcmp(out, want) != 0) {
        printf("FAIL %s: rel '%s' -> %s '%s', want '%s'\n", what, rel, ok ? "ok" : "refused", out, want);
        fails++;
    }
}

static void expect_refused(const char* rel, const char* what) {
    char out[256];
    if (du_files_path(out, sizeof out, rel)) {
        printf("FAIL %s: rel '%s' accepted as '%s'\n", what, rel, out);
        fails++;
    }
}

int main(void) {
    s_test.files_dir = QUEUE;
    s_test.files_data_dir = DATA;
    expect_path("data/shape/x.bin", DATA "/shape/x.bin", "data subfolder");
    expect_path("data/manifest.txt", DATA "/manifest.txt", "data manifest");
    expect_path("data", DATA, "data folder itself");
    expect_path("walk.tpad", QUEUE "/walk.tpad", "queue name");
    expect_path("out/x.bin", QUEUE "/out/x.bin", "queue subfolder");
    expect_refused("data/../x", "dot dot below data");
    expect_refused("data/../../x", "two dot dots below data");
    expect_refused("data/./x", "dot part below data");
    expect_refused("/x", "absolute name");
    expect_refused("data//x", "empty part below data");
    expect_refused("data/", "trailing slash below data");
    expect_path("", QUEUE, "empty name is the files folder (ls with no path)");
    expect_refused("../x", "dot dot at the top");
    expect_path("dataX/x", QUEUE "/dataX/x", "not the data folder: queue name");

    /* an app without files_data_dir: "data/..." keeps the old rule (under files_dir) */
    s_test.files_data_dir = NULL;
    expect_path("data/shape/x.bin", QUEUE "/data/shape/x.bin", "no data folder: old rule");
    expect_refused("data/../x", "no data folder: dot dot still refused");

    if (fails == 0) printf("du_path_test ok (data/ accepted, .. / absolute / trailing slash refused, queue names unchanged)\n");
    return fails ? 1 : 0;
}
