/* GENKEY: the read trace of a generator or a host test (LD_PRELOAD shim, built in the host image pm3ds-host:1, 32 and 64 bit).
 * Every successful open of a file (open, open64, openat, openat64, __open_2, __openat_2, fopen, fopen64, freopen, freopen64)
 * whose real path starts with RT_ROOT (default /work/) appends one line "<exe>\t<path below RT_ROOT>" to the file RT_LOG.
 * RT_KINDS=1 (the generator steps of 3ds/build.sh and the gfx table of nd_host_test.sh) adds two more kinds, so a key needs no
 * file list (3ds/tools/readkey.sh, build_key.py): a directory that was opened or listed (opendir, open of a directory) is logged
 * as "<path>/" ("./" for the root); a failed open, stat or access (ENOENT, ENOTDIR) of a path below RT_ROOT is logged as
 * "!<path>" (lexical path, not resolved). Without RT_KINDS only the successful regular files are logged (host unit keys).
 * glibc-internal opens do not pass the PLT, so each public entry point is wrapped on its own. Self-test:
 * 3ds/tests/host.d/readtrace.sh (each reader kind of the steps, folder reads and failed opens). */
#define _GNU_SOURCE
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static __thread int rt_busy;

static void rt_write(const char* tag, const char* rel)
{
    char exe[PATH_MAX], line[2 * PATH_MAX + 8];
    static int (*ropen)(const char*, int, ...);
    const char* log = getenv("RT_LOG");
    int n, lfd;
    if (!log) return;
    n = (int)readlink("/proc/self/exe", exe, sizeof exe - 1);
    exe[n > 0 ? n : 0] = 0;
    n = snprintf(line, sizeof line, "%s\t%s%s\n", strrchr(exe, '/') ? strrchr(exe, '/') + 1 : exe, tag, rel);
    if (n <= 0 || n >= (int)sizeof line) return;
    if (!ropen) ropen = (int (*)(const char*, int, ...))dlsym(RTLD_NEXT, "open");
    lfd = ropen(log, O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644);
    if (lfd >= 0) { if (write(lfd, line, (size_t)n) < 0) { } close(lfd); }
}

/* lexical path: "." and ".." and "//" removed, no symlink resolved (a failed probe has no real path) */
static void lex_norm(const char* in, char* out, size_t cap)
{
    size_t o = 0;
    const char* p = in;
    out[0] = 0;
    while (*p) {
        const char* q;
        size_t l;
        while (*p == '/') p++;
        if (!*p) break;
        q = p;
        while (*q && *q != '/') q++;
        l = (size_t)(q - p);
        if (l == 1 && p[0] == '.') { p = q; continue; }
        if (l == 2 && p[0] == '.' && p[1] == '.') {
            while (o > 0 && out[o - 1] != '/') o--;
            if (o > 0) o--;
            out[o] = 0;
            p = q;
            continue;
        }
        if (o + l + 2 >= cap) return;
        out[o++] = '/';
        memcpy(out + o, p, l);
        o += l;
        out[o] = 0;
        p = q;
    }
    if (!o) { out[0] = '/'; out[1] = 0; }
}

static int kinds_on(void)
{
    const char* k = getenv("RT_KINDS");
    return k && k[0] == '1';
}

/* the absolute form of <dfd>/<path> (the cwd for AT_FDCWD), or 0 */
static int abs_of(int dfd, const char* path, char* out, size_t cap)
{
    char base[PATH_MAX], tmp[2 * PATH_MAX + 4];
    size_t need;
    if (path[0] == '/') { lex_norm(path, out, cap); return 1; }
    if (dfd == AT_FDCWD) {
        if (!getcwd(base, sizeof base)) return 0;
    } else {
        char dp[64];
        ssize_t n;
        snprintf(dp, sizeof dp, "/proc/self/fd/%d", dfd);
        n = readlink(dp, base, sizeof base - 1);
        if (n <= 0) return 0;
        base[n] = 0;
    }
    need = strlen(base) + strlen(path) + 2;
    if (need >= sizeof tmp) return 0;
    memcpy(tmp, base, strlen(base));
    tmp[strlen(base)] = '/';
    strcpy(tmp + strlen(base) + 1, path);
    lex_norm(tmp, out, cap);
    return 1;
}

/* a call on <dfd>/<path> ended: ok = it succeeded; err = errno of a failure */
static void rt_note(int dfd, const char* path, int ok, int err, int is_open_write)
{
    const char* root = getenv("RT_ROOT");
    char rp[PATH_MAX], ap[PATH_MAX], tmp[PATH_MAX + 2];
    struct stat st;
    size_t rl;
    int saved = errno;
    if (rt_busy || !path || !getenv("RT_LOG")) { errno = saved; return; }
    rt_busy = 1;
    if (!root) root = "/work/";
    rl = strlen(root);
    if (!ok) {
        if (kinds_on() && !is_open_write && (err == ENOENT || err == ENOTDIR) && abs_of(dfd, path, ap, sizeof ap)) {
            if (strlen(ap) > rl && strncmp(ap, root, rl) == 0) rt_write("!", ap + rl);
        }
        goto out;
    }
    if (path[0] != '/' && dfd != AT_FDCWD) {
        if (!abs_of(dfd, path, ap, sizeof ap)) goto out;
        path = ap;
    }
    if (!realpath(path, rp)) goto out;
    if (strncmp(rp, root, rl) != 0) {
        /* HSDEP: RT_ROOT2 (a shared /tmp folder made outside the traced unit) is logged as "@<path below it>" */
        const char* r2 = getenv("RT_ROOT2");
        if (!r2 || strncmp(rp, r2, strlen(r2)) != 0) goto out;
        if (stat(rp, &st) != 0 || !S_ISREG(st.st_mode)) goto out;
        rt_write("@", rp + strlen(r2));
        goto out;
    }
    if (stat(rp, &st) != 0) goto out;
    if (S_ISREG(st.st_mode)) rt_write("", rp + rl);
    else if (S_ISDIR(st.st_mode) && kinds_on()) {
        if (rp[rl] == 0) rt_write("", "./");
        else { snprintf(tmp, sizeof tmp, "%s/", rp + rl); rt_write("", tmp); }
    }
out:
    rt_busy = 0;
    errno = saved;
}

#define WRFL (O_WRONLY | O_RDWR | O_CREAT | O_TRUNC)
#define MODE_ARG(fl) mode_t mode = 0; if ((fl) & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, fl); mode = va_arg(ap, mode_t); va_end(ap); }

#define WRAP_OPEN(name)                                                                     \
    int name(const char* p, int fl, ...)                                                    \
    {                                                                                       \
        static int (*f)(const char*, int, ...);                                             \
        int r;                                                                              \
        MODE_ARG(fl)                                                                        \
        if (!f) f = (int (*)(const char*, int, ...))dlsym(RTLD_NEXT, #name);                \
        r = f(p, fl, mode);                                                                 \
        rt_note(AT_FDCWD, p, r >= 0, errno, fl & WRFL);                                     \
        return r;                                                                           \
    }
WRAP_OPEN(open)
WRAP_OPEN(open64)

#define WRAP_OPENAT(name)                                                                   \
    int name(int d, const char* p, int fl, ...)                                             \
    {                                                                                       \
        static int (*f)(int, const char*, int, ...);                                        \
        int r;                                                                              \
        MODE_ARG(fl)                                                                        \
        if (!f) f = (int (*)(int, const char*, int, ...))dlsym(RTLD_NEXT, #name);           \
        r = f(d, p, fl, mode);                                                              \
        rt_note(d, p, r >= 0, errno, fl & WRFL);                                            \
        return r;                                                                           \
    }
WRAP_OPENAT(openat)
WRAP_OPENAT(openat64)

#define WRAP_OPEN2(name)                                                                    \
    int name(const char* p, int fl)                                                         \
    {                                                                                       \
        static int (*f)(const char*, int);                                                  \
        int r;                                                                              \
        if (!f) f = (int (*)(const char*, int))dlsym(RTLD_NEXT, #name);                     \
        r = f(p, fl);                                                                       \
        rt_note(AT_FDCWD, p, r >= 0, errno, fl & WRFL);                                     \
        return r;                                                                           \
    }
WRAP_OPEN2(__open_2)
WRAP_OPEN2(__open64_2)

#define WRAP_OPENAT2(name)                                                                  \
    int name(int d, const char* p, int fl)                                                  \
    {                                                                                       \
        static int (*f)(int, const char*, int);                                             \
        int r;                                                                              \
        if (!f) f = (int (*)(int, const char*, int))dlsym(RTLD_NEXT, #name);                \
        r = f(d, p, fl);                                                                    \
        rt_note(d, p, r >= 0, errno, fl & WRFL);                                            \
        return r;                                                                           \
    }
WRAP_OPENAT2(__openat_2)
WRAP_OPENAT2(__openat64_2)

static int mode_write(const char* m) { return m && (m[0] != 'r' || strchr(m, '+')); }

#define WRAP_FOPEN(name)                                                                    \
    FILE* name(const char* p, const char* m)                                                \
    {                                                                                       \
        static FILE* (*f)(const char*, const char*);                                        \
        FILE* r;                                                                            \
        if (!f) f = (FILE * (*)(const char*, const char*)) dlsym(RTLD_NEXT, #name);         \
        r = f(p, m);                                                                        \
        rt_note(AT_FDCWD, p, r != NULL, errno, mode_write(m));                              \
        return r;                                                                           \
    }
WRAP_FOPEN(fopen)
WRAP_FOPEN(fopen64)

#define WRAP_FREOPEN(name)                                                                  \
    FILE* name(const char* p, const char* m, FILE* s)                                       \
    {                                                                                       \
        static FILE* (*f)(const char*, const char*, FILE*);                                 \
        FILE* r;                                                                            \
        if (!f) f = (FILE * (*)(const char*, const char*, FILE*)) dlsym(RTLD_NEXT, #name);  \
        r = f(p, m, s);                                                                     \
        rt_note(AT_FDCWD, p, r != NULL, errno, mode_write(m));                              \
        return r;                                                                           \
    }
WRAP_FREOPEN(freopen)
WRAP_FREOPEN(freopen64)

/* RT_KINDS: a folder listing (opendir does not pass open in the process) and a failed probe by stat or access. */
#define WRAP_OPENDIR(name)                                                                  \
    DIR* name(const char* p)                                                                \
    {                                                                                       \
        static DIR* (*f)(const char*);                                                      \
        DIR* r;                                                                             \
        if (!f) f = (DIR * (*)(const char*)) dlsym(RTLD_NEXT, #name);                       \
        r = f(p);                                                                           \
        rt_note(AT_FDCWD, p, r != NULL, errno, 0);                                          \
        return r;                                                                           \
    }
WRAP_OPENDIR(opendir)
WRAP_OPENDIR(opendir64)

#define WRAP_STAT(name, ST)                                                                 \
    int name(const char* p, ST* b)                                                          \
    {                                                                                       \
        static int (*f)(const char*, ST*);                                                  \
        int r;                                                                              \
        if (!f) f = (int (*)(const char*, ST*))dlsym(RTLD_NEXT, #name);                     \
        r = f(p, b);                                                                        \
        if (r != 0) rt_note(AT_FDCWD, p, 0, errno, 0);                                      \
        return r;                                                                           \
    }
WRAP_STAT(stat, struct stat)
WRAP_STAT(lstat, struct stat)
WRAP_STAT(stat64, struct stat64)
WRAP_STAT(lstat64, struct stat64)

#define WRAP_FSTATAT(name, ST)                                                              \
    int name(int d, const char* p, ST* b, int fl)                                           \
    {                                                                                       \
        static int (*f)(int, const char*, ST*, int);                                        \
        int r;                                                                              \
        if (!f) f = (int (*)(int, const char*, ST*, int))dlsym(RTLD_NEXT, #name);           \
        r = f(d, p, b, fl);                                                                 \
        if (r != 0) rt_note(d, p, 0, errno, 0);                                             \
        return r;                                                                           \
    }
WRAP_FSTATAT(fstatat, struct stat)
WRAP_FSTATAT(fstatat64, struct stat64)

int access(const char* p, int m)
{
    static int (*f)(const char*, int);
    int r;
    if (!f) f = (int (*)(const char*, int))dlsym(RTLD_NEXT, "access");
    r = f(p, m);
    if (r != 0) rt_note(AT_FDCWD, p, 0, errno, 0);
    return r;
}
