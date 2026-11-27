/* memscan: read, search and write the running game's memory from Linux (ticket 04).
 *
 * Under Proton the game is an ordinary Linux process, so its memory can be read and
 * written through /proc/PID/mem (needs ptrace access: kernel.yama.ptrace_scope 0, or
 * root). Runs on the HOST: from the VS Code Flatpak, call it through
 * flatpak-spawn --host. Analysis tool only; nothing here ships in the mod.
 *
 *   memscan pid                          the game's PID (the process mapping the exe)
 *   memscan base PID                     where the exe is mapped (its image base)
 *   memscan snap PID OUT                 save every private writable region to OUT
 *   memscan diff TYPE L:SNAP L:SNAP ...  addresses whose value is the same in every
 *                                        snapshot with the same label L, and different
 *                                        between different labels (TYPE f32 f64 i32 i16 i8)
 *   memscan read PID ADDR TYPE [N]       N values from ADDR
 *   memscan sread SNAP ADDR TYPE [N]     the same, from a snapshot file
 *   memscan write PID ADDR TYPE VALUE    write one value
 *   memscan hold PID ADDR TYPE VALUE SECS  keep writing VALUE every ms for SECS seconds
 *   memscan find PID HEXBYTES            addresses of a byte string in writable memory
 *   memscan scanexe PID "PATTERN"        matches of a mod/src/scan.h-style pattern ("??"
 *                                        wildcards) in the running exe's image, as RVAs
 *
 * ADDR is hex (0x optional). diff prints at most 2000 hits (MEMSCAN_MAX=N for more);
 * the count is always printed last.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define EXE_NAME "Tactics Ogre Reborn.exe"

static void die(const char *msg)
{
    fprintf(stderr, "memscan: %s%s%s\n", msg, errno ? ": " : "", errno ? strerror(errno) : "");
    exit(1);
}

/* ---- process ---------------------------------------------------------------- */

static int maps_has_exe(int pid)
{
    char path[64], line[4096];
    snprintf(path, sizeof path, "/proc/%d/maps", pid);
    FILE *f = fopen(path, "r");
    if (!f)
        return 0;
    int found = 0;
    while (!found && fgets(line, sizeof line, f))
        found = strstr(line, EXE_NAME) != NULL;
    fclose(f);
    return found;
}

static int find_pid(void)
{
    DIR *d = opendir("/proc");
    struct dirent *e;
    int pid = 0;
    while ((e = readdir(d))) {
        if (!isdigit((unsigned char)e->d_name[0]))
            continue;
        int p = atoi(e->d_name);
        char path[64], comm[256] = {0};
        snprintf(path, sizeof path, "/proc/%d/comm", p);
        FILE *f = fopen(path, "r");
        if (!f)
            continue;
        if (!fgets(comm, sizeof comm, f))
            comm[0] = 0;
        fclose(f);
        /* comm is truncated to 15 chars: "Tactics Ogre Re" */
        if (strncmp(comm, "Tactics Ogre", 12) == 0 && maps_has_exe(p)) {
            pid = p;
            break;
        }
    }
    closedir(d);
    return pid;
}

static uint64_t exe_base(int pid)
{
    char path[64], line[4096];
    snprintf(path, sizeof path, "/proc/%d/maps", pid);
    FILE *f = fopen(path, "r");
    if (!f)
        die("open maps");
    uint64_t base = 0;
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, EXE_NAME)) {
            base = strtoull(line, NULL, 16);
            break;
        }
    }
    fclose(f);
    return base;
}

static int open_mem(int pid, int flags)
{
    char path[64];
    snprintf(path, sizeof path, "/proc/%d/mem", pid);
    int fd = open(path, flags);
    if (fd < 0)
        die("open /proc/PID/mem");
    return fd;
}

typedef struct {
    uint64_t start, len;
} region;

/* Private writable regions worth scanning: skip device mappings (GPU memory) and
 * kernel pseudo-regions. */
static int writable_regions(int pid, region **out)
{
    char path[64], line[4096];
    snprintf(path, sizeof path, "/proc/%d/maps", pid);
    FILE *f = fopen(path, "r");
    if (!f)
        die("open maps");
    int n = 0, cap = 1024;
    region *r = malloc(cap * sizeof *r);
    while (fgets(line, sizeof line, f)) {
        uint64_t a, b;
        char perms[8] = {0};
        int pathpos = 0;
        if (sscanf(line, "%lx-%lx %7s %*s %*s %*s %n", &a, &b, perms, &pathpos) < 3)
            continue;
        const char *name = line + pathpos;
        if (perms[0] != 'r' || perms[1] != 'w' || perms[3] != 'p')
            continue;
        if (strncmp(name, "/dev/", 5) == 0 || strncmp(name, "[v", 2) == 0 ||
            strstr(name, "/memfd:") || strncmp(name, "/memfd", 6) == 0)
            continue;
        if (n == cap)
            r = realloc(r, (cap *= 2) * sizeof *r);
        r[n++] = (region){a, b - a};
    }
    fclose(f);
    *out = r;
    return n;
}

/* ---- snapshots ---------------------------------------------------------------- */
/* File: "MSNAP1\0\0", u64 count, then per region u64 start, u64 len, len bytes
 * (unreadable pages are stored as zeroes). */

static void cmd_snap(int pid, const char *out)
{
    region *r;
    int n = writable_regions(pid, &r);
    int fd = open_mem(pid, O_RDONLY);
    FILE *f = fopen(out, "wb");
    if (!f)
        die("create snapshot");
    uint64_t count = n, total = 0;
    fwrite("MSNAP1\0\0", 8, 1, f);
    fwrite(&count, 8, 1, f);
    size_t bufsz = 1 << 20;
    uint8_t *buf = malloc(bufsz);
    for (int i = 0; i < n; i++) {
        fwrite(&r[i].start, 8, 1, f);
        fwrite(&r[i].len, 8, 1, f);
        for (uint64_t off = 0; off < r[i].len; off += bufsz) {
            size_t want = r[i].len - off < bufsz ? r[i].len - off : bufsz;
            ssize_t got = pread(fd, buf, want, r[i].start + off);
            if (got < (ssize_t)want)
                memset(buf + (got > 0 ? got : 0), 0, want - (got > 0 ? got : 0));
            fwrite(buf, 1, want, f);
        }
        total += r[i].len;
    }
    fclose(f);
    close(fd);
    printf("%s: %d regions, %.1f MiB\n", out, n, total / 1048576.0);
}

typedef struct {
    uint64_t start, len;
    const uint8_t *data;
} sregion;

typedef struct {
    int label;
    int n;
    sregion *r;
} snapshot;

static void load_snap(const char *path, snapshot *s)
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
        die(path);
    struct stat st;
    fstat(fd, &st);
    const uint8_t *m = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (m == MAP_FAILED)
        die("mmap snapshot");
    if (memcmp(m, "MSNAP1", 6) != 0)
        die("not a snapshot");
    uint64_t count;
    memcpy(&count, m + 8, 8);
    s->n = count;
    s->r = malloc(count * sizeof *s->r);
    const uint8_t *p = m + 16;
    for (uint64_t i = 0; i < count; i++) {
        memcpy(&s->r[i].start, p, 8);
        memcpy(&s->r[i].len, p + 8, 8);
        s->r[i].data = p + 16;
        p += 16 + s->r[i].len;
    }
}

/* Pointer to address a (with sz bytes) in snapshot s, or NULL. Regions are sorted. */
static const uint8_t *snap_at(const snapshot *s, uint64_t a, int sz)
{
    int lo = 0, hi = s->n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        const sregion *r = &s->r[mid];
        if (a < r->start)
            hi = mid - 1;
        else if (a + sz > r->start + r->len)
            lo = mid + 1;
        else
            return r->data + (a - r->start);
    }
    return NULL;
}

enum { T_F32, T_F64, T_I32, T_I16, T_I8 };

static int type_of(const char *t, int *size)
{
    static const struct { const char *n; int t, s; } types[] = {
        {"f32", T_F32, 4}, {"f64", T_F64, 8}, {"i32", T_I32, 4}, {"i16", T_I16, 2}, {"i8", T_I8, 1}};
    for (size_t i = 0; i < sizeof types / sizeof *types; i++)
        if (strcmp(t, types[i].n) == 0) {
            *size = types[i].s;
            return types[i].t;
        }
    die("type must be f32, f64, i32, i16 or i8");
    return 0;
}

static double value(int type, const uint8_t *p)
{
    switch (type) {
    case T_F32: { float v; memcpy(&v, p, 4); return v; }
    case T_F64: { double v; memcpy(&v, p, 8); return v; }
    case T_I32: { int32_t v; memcpy(&v, p, 4); return v; }
    case T_I16: { int16_t v; memcpy(&v, p, 2); return v; }
    default: return (int8_t)*p;
    }
}

static void print_value(int type, double v)
{
    if (type == T_F32 || type == T_F64)
        printf(" %.6g", v);
    else
        printf(" %lld", (long long)v);
}

static void cmd_diff(int type, int size, int nsnap, char **specs)
{
    snapshot *s = calloc(nsnap, sizeof *s);
    int maxlabel = 0;
    for (int i = 0; i < nsnap; i++) {
        char *colon = strchr(specs[i], ':');
        if (!colon)
            die("snapshots are given as LABEL:FILE");
        s[i].label = atoi(specs[i]);
        if (s[i].label < 0 || s[i].label > 31)
            die("labels are 0-31");
        if (s[i].label > maxlabel)
            maxlabel = s[i].label;
        load_snap(colon + 1, &s[i]);
    }
    int first_of[32];
    for (int l = 0; l <= maxlabel; l++) {
        first_of[l] = -1;
        for (int i = 0; i < nsnap; i++)
            if (s[i].label == l) {
                first_of[l] = i;
                break;
            }
        if (first_of[l] < 0)
            die("labels must be 0..N with none missing");
    }
    int isfloat = type == T_F32 || type == T_F64;
    long hits = 0, max_print = getenv("MEMSCAN_MAX") ? atol(getenv("MEMSCAN_MAX")) : 2000;
    const uint8_t **p = malloc(nsnap * sizeof *p);
    double *v = malloc(nsnap * sizeof *v);
    for (int ri = 0; ri < s[0].n; ri++) {
        const sregion *r0 = &s[0].r[ri];
        for (uint64_t off = 0; off + size <= r0->len; off += size) {
            uint64_t a = r0->start + off;
            int ok = 1;
            for (int i = 0; i < nsnap && ok; i++) {
                p[i] = i == 0 ? r0->data + off : snap_at(&s[i], a, size);
                if (!p[i])
                    ok = 0;
            }
            if (!ok)
                continue;
            /* same label: same bits */
            for (int i = 0; i < nsnap && ok; i++)
                ok = memcmp(p[i], p[first_of[s[i].label]], size) == 0;
            if (!ok)
                continue;
            for (int l = 0; l <= maxlabel; l++)
                v[l] = value(type, p[first_of[l]]);
            if (isfloat)
                for (int l = 0; l <= maxlabel && ok; l++)
                    ok = isfinite(v[l]) && fabs(v[l]) < 1e7 && (v[l] == 0 || fabs(v[l]) > 1e-20);
            for (int l = 0; l <= maxlabel && ok; l++)
                for (int m = l + 1; m <= maxlabel && ok; m++)
                    ok = isfloat ? fabs(v[l] - v[m]) > 1e-4 * (1 + fabs(v[l])) : v[l] != v[m];
            if (!ok)
                continue;
            if (hits < max_print) {
                printf("%012lx", a);
                for (int l = 0; l <= maxlabel; l++)
                    print_value(type, v[l]);
                printf("\n");
            }
            hits++;
        }
    }
    printf("%ld hits\n", hits);
}

/* ---- live reads and writes ------------------------------------------------------ */

static uint64_t parse_addr(const char *s) { return strtoull(s, NULL, 16); }

static void encode(int type, const char *text, uint8_t *out)
{
    double d = strtod(text, NULL);
    switch (type) {
    case T_F32: { float f = d; memcpy(out, &f, 4); break; }
    case T_F64: memcpy(out, &d, 8); break;
    case T_I32: { int32_t i = strtol(text, NULL, 0); memcpy(out, &i, 4); break; }
    case T_I16: { int16_t i = strtol(text, NULL, 0); memcpy(out, &i, 2); break; }
    default: out[0] = (uint8_t)strtol(text, NULL, 0);
    }
}

static void cmd_find(int pid, const char *hex)
{
    uint8_t pat[256];
    int n = 0;
    for (const char *h = hex; *h && n < 256;) {
        while (*h == ' ')
            h++;
        if (!*h)
            break;
        pat[n++] = strtoul((char[]){h[0], h[1], 0}, NULL, 16);
        h += 2;
    }
    region *r;
    int nr = writable_regions(pid, &r);
    int fd = open_mem(pid, O_RDONLY);
    long hits = 0;
    for (int i = 0; i < nr; i++) {
        uint8_t *buf = malloc(r[i].len);
        ssize_t got = pread(fd, buf, r[i].len, r[i].start);
        for (ssize_t o = 0; got > 0 && o + n <= got; o++)
            if (buf[o] == pat[0] && memcmp(buf + o, pat, n) == 0) {
                if (hits++ < 200)
                    printf("%012lx\n", r[i].start + o);
            }
        free(buf);
    }
    printf("%ld hits\n", hits);
}

/* The exe's image as loaded: from its base, SizeOfImage bytes (read from its PE header
 * in memory). Unreadable pages read as zero. */
static void cmd_scanexe(int pid, const char *pattern)
{
    uint8_t pat[512];
    int wild[512], n = 0;
    for (const char *h = pattern; *h && n < 512;) {
        while (*h == ' ')
            h++;
        if (!*h)
            break;
        wild[n] = h[0] == '?';
        pat[n] = wild[n] ? 0 : strtoul((char[]){h[0], h[1], 0}, NULL, 16);
        n++;
        h += 2;
    }
    uint64_t base = exe_base(pid);
    int fd = open_mem(pid, O_RDONLY);
    uint8_t hdr[0x400];
    if (pread(fd, hdr, sizeof hdr, base) != sizeof hdr)
        die("read PE header");
    uint32_t pe;
    memcpy(&pe, hdr + 0x3c, 4);
    uint32_t size;
    memcpy(&size, hdr + pe + 24 + 56, 4); /* OptionalHeader.SizeOfImage */
    uint8_t *img = calloc(size, 1);
    for (uint64_t o = 0; o < size; o += 4096)
        if (pread(fd, img + o, 4096, base + o) != 4096)
            memset(img + o, 0, 4096);
    long hits = 0;
    for (uint64_t o = 0; o + n <= size; o++) {
        int i = 0;
        while (i < n && (wild[i] || img[o + i] == pat[i]))
            i++;
        if (i == n && hits++ < 20)
            printf("match at %#lx (RVA %#lx)\n", base + o, o);
    }
    printf("%ld matches in %#x bytes from base %#lx\n", hits, size, base);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "see the comment at the top of memscan.c\n");
        return 1;
    }
    const char *cmd = argv[1];
    if (strcmp(cmd, "pid") == 0) {
        int pid = find_pid();
        if (!pid)
            die("game not running");
        printf("%d\n", pid);
        return 0;
    }
    if (strcmp(cmd, "diff") == 0 && argc >= 5) {
        int size, type = type_of(argv[2], &size);
        cmd_diff(type, size, argc - 3, argv + 3);
        return 0;
    }
    if (strcmp(cmd, "sread") == 0 && argc >= 5) {
        snapshot s;
        load_snap(argv[2], &s);
        int size, type = type_of(argv[4], &size);
        int count = argc > 5 ? atoi(argv[5]) : 1;
        uint64_t a = parse_addr(argv[3]);
        for (int i = 0; i < count; i++) {
            const uint8_t *p = snap_at(&s, a + (uint64_t)i * size, size);
            if (!p)
                die("address not in snapshot");
            if (i % 8 == 0)
                printf("%s%012lx:", i ? "\n" : "", a + (uint64_t)i * size);
            print_value(type, value(type, p));
        }
        printf("\n");
        return 0;
    }
    if (argc < 3)
        die("missing PID");
    int pid = atoi(argv[2]);
    if (strcmp(cmd, "base") == 0) {
        printf("%#lx\n", exe_base(pid));
    } else if (strcmp(cmd, "snap") == 0 && argc == 4) {
        cmd_snap(pid, argv[3]);
    } else if (strcmp(cmd, "scanexe") == 0 && argc == 4) {
        cmd_scanexe(pid, argv[3]);
    } else if (strcmp(cmd, "find") == 0 && argc == 4) {
        cmd_find(pid, argv[3]);
    } else if (strcmp(cmd, "read") == 0 && argc >= 5) {
        int size, type = type_of(argv[4], &size);
        int count = argc > 5 ? atoi(argv[5]) : 1;
        uint64_t a = parse_addr(argv[3]);
        int fd = open_mem(pid, O_RDONLY);
        uint8_t buf[8];
        for (int i = 0; i < count; i++) {
            if (pread(fd, buf, size, a + (uint64_t)i * size) != size)
                die("read");
            if (i % 8 == 0)
                printf("%s%012lx:", i ? "\n" : "", a + (uint64_t)i * size);
            print_value(type, value(type, buf));
        }
        printf("\n");
    } else if ((strcmp(cmd, "write") == 0 && argc == 6) || (strcmp(cmd, "hold") == 0 && argc == 7)) {
        int size, type = type_of(argv[4], &size);
        uint64_t a = parse_addr(argv[3]);
        uint8_t buf[8];
        encode(type, argv[5], buf);
        int fd = open_mem(pid, O_RDWR);
        double secs = argc == 7 ? atof(argv[6]) : 0;
        struct timespec t0, now;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        do {
            if (pwrite(fd, buf, size, a) != size)
                die("write");
            if (secs > 0)
                usleep(1000);
            clock_gettime(CLOCK_MONOTONIC, &now);
        } while ((now.tv_sec - t0.tv_sec) + (now.tv_nsec - t0.tv_nsec) / 1e9 < secs);
    } else {
        die("bad command; see the comment at the top of memscan.c");
    }
    return 0;
}
