/* lib3tool - command line front end for the Lost in Blue 3 file-format library. */
#include "lib3_ssam.h"
#include "lib3_msd.h"
#include "lib3_nmdp.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "lib3_compat.h"

static uint8_t *slurp(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s: %s\n", path, strerror(errno)); return NULL; }
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(l > 0 ? (size_t)l : 1);
    if (fread(b, 1, (size_t)l, f) != (size_t)l) { fclose(f); free(b); return NULL; }
    fclose(f); *n = (size_t)l; return b;
}
static int spit(const char *path, const void *b, size_t n)
{
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s: %s\n", path, strerror(errno)); return -1; }
    fwrite(b, 1, n, f); return fclose(f);
}
static int ends(const char *s, const char *suf) { size_t a = strlen(s), b = strlen(suf); return a >= b && !strcmp(s + a - b, suf); }

static int cmd_ssam_list(const char *path)
{
    size_t n; uint8_t *b = slurp(path, &n); if (!b) return 1;
    lib3_ssam a; int r = lib3_ssam_parse(b, n, &a);
    if (r) { fprintf(stderr, "not a valid SSAM archive (%d)\n", r); free(b); return 1; }
    for (uint32_t i = 0; i < a.count; i++) printf("%8u  %s\n", a.entries[i].size, a.entries[i].name);
    lib3_ssam_free(&a); free(b); return 0;
}

/* extract every entry; .lz entries are also written decompressed as NAME.dec */
static int cmd_ssam_extract(const char *path, const char *dir)
{
    size_t n; uint8_t *b = slurp(path, &n); if (!b) return 1;
    lib3_ssam a; if (lib3_ssam_parse(b, n, &a)) { fprintf(stderr, "bad SSAM\n"); free(b); return 1; }
    LIB3_MKDIR(dir);
    char p[1024]; snprintf(p, sizeof p, "%s/_manifest.txt", dir); FILE *mf = fopen(p, "w");
    for (uint32_t i = 0; i < a.count; i++) {
        const lib3_ssam_entry *e = &a.entries[i];
        snprintf(p, sizeof p, "%s/%s", dir, e->name); spit(p, e->data, e->size);
        fprintf(mf, "%s\n", e->name);
        if (ends(e->name, ".lz") && e->size >= 4) {
            size_t dl; uint8_t *d = lib3_lz_decompress(e->data, e->size, &dl);
            if (d) { snprintf(p, sizeof p, "%s/%s.dec", dir, e->name); spit(p, d, dl); free(d); }
            else fprintf(stderr, "warning: could not decompress %s\n", e->name);
        }
    }
    fclose(mf); printf("extracted %u entries to %s\n", a.count, dir);
    lib3_ssam_free(&a); free(b); return 0;
}

/* rebuild from dir/_manifest.txt; NAME.lz uses NAME.lz.dec (recompressed) if present */
static int cmd_ssam_repack(const char *dir, const char *out)
{
    char p[1024]; snprintf(p, sizeof p, "%s/_manifest.txt", dir);
    FILE *mf = fopen(p, "r"); if (!mf) { fprintf(stderr, "no manifest in %s\n", dir); return 1; }
    lib3_ssam_entry *es = NULL; uint32_t n = 0, cap = 0; char line[256]; uint8_t **own = NULL;
    while (fgets(line, sizeof line, mf)) {
        line[strcspn(line, "\r\n")] = 0; if (!*line) continue;
        if (n == cap) { cap = cap ? cap * 2 : 64; es = realloc(es, cap * sizeof *es); own = realloc(own, cap * sizeof *own); }
        lib3_ssam_entry *e = &es[n]; memset(e, 0, sizeof *e); snprintf(e->name, sizeof e->name, "%.32s", line);
        size_t l; uint8_t *d = NULL;
        if (ends(line, ".lz")) {
            snprintf(p, sizeof p, "%s/%s.dec", dir, line);
            if ((d = slurp(p, &l))) { size_t cl; uint8_t *c = lib3_lz10_compress(d, l, &cl); free(d); d = c; l = cl; }
        }
        if (!d) { snprintf(p, sizeof p, "%s/%s", dir, line); d = slurp(p, &l); }
        if (!d) return 1;
        e->data = d; e->size = (uint32_t)l; own[n++] = d;
    }
    fclose(mf);
    size_t ol; uint8_t *o = lib3_ssam_build(es, n, &ol); int r = spit(out, o, ol);
    printf("wrote %s (%zu bytes, %u entries)\n", out, ol, n);
    for (uint32_t i = 0; i < n; i++) free(own[i]);
    free(own); free(es); free(o); return r;
}

static uint8_t *maybe_lz(const uint8_t *b, size_t n, size_t *ol, int *was_lz)
{
    *was_lz = 0;
    if (n >= 4 && (b[0] == 0x10 || b[0] == 0x11)) { uint8_t *d = lib3_lz_decompress(b, n, ol); if (d) { *was_lz = 1; return d; } }
    uint8_t *c = malloc(n ? n : 1); memcpy(c, b, n); *ol = n; return c;
}

static int cmd_msd_dump(const char *in, const char *out)
{
    size_t n; uint8_t *b = slurp(in, &n); if (!b) return 1;
    size_t dl; int lz; uint8_t *d = maybe_lz(b, n, &dl, &lz); free(b);
    lib3_msd m; int r = lib3_msd_parse(d, dl, &m);
    if (r) { fprintf(stderr, "not a valid MSD (%d)\n", r); free(d); return 1; }
    FILE *f = out ? fopen(out, "wb") : stdout; if (!f) return 1;
    lib3_msd_dump_text(&m, f); if (out) fclose(f);
    lib3_msd_free(&m); free(d); return 0;
}
static int cmd_msd_build(const char *in, const char *out, int lz)
{
    size_t n; uint8_t *t = slurp(in, &n); if (!t) return 1;
    lib3_msd m; int r = lib3_msd_parse_text((const char *)t, n, &m); free(t);
    if (r) { fprintf(stderr, "%s: syntax error on line %d\n", in, r); return 1; }
    size_t bl; uint8_t *b = lib3_msd_build(&m, &bl); lib3_msd_free(&m);
    if (lz) { size_t cl; uint8_t *c = lib3_lz10_compress(b, bl, &cl); free(b); b = c; bl = cl; }
    r = spit(out, b, bl); free(b); return r;
}

/* text-extract: dump every .msd(.lz) inside an archive to DIR/<name>.txt */
static int cmd_text_extract(const char *arc, const char *dir)
{
    size_t n; uint8_t *b = slurp(arc, &n); if (!b) return 1;
    lib3_ssam a; if (lib3_ssam_parse(b, n, &a)) { fprintf(stderr, "bad SSAM\n"); free(b); return 1; }
    LIB3_MKDIR(dir); int cnt = 0, msgs = 0;
    for (uint32_t i = 0; i < a.count; i++) {
        const lib3_ssam_entry *e = &a.entries[i];
        if (!(ends(e->name, ".msd.lz") || ends(e->name, ".msd")) || e->size < 16) continue;
        size_t dl; int lz; uint8_t *d = maybe_lz(e->data, e->size, &dl, &lz);
        lib3_msd m; if (lib3_msd_parse(d, dl, &m)) { free(d); continue; }
        char p[1024]; snprintf(p, sizeof p, "%s/%s.txt", dir, e->name);
        FILE *f = fopen(p, "wb"); lib3_msd_dump_text(&m, f); fclose(f);
        cnt++; msgs += (int)m.count; lib3_msd_free(&m); free(d);
    }
    printf("wrote %d text files (%d messages) to %s\n", cnt, msgs, dir);
    lib3_ssam_free(&a); free(b); return 0;
}

/* text-repack: rebuild archive, replacing every entry that has DIR/<name>.txt */
static int cmd_text_repack(const char *arc, const char *dir, const char *out)
{
    size_t n; uint8_t *b = slurp(arc, &n); if (!b) return 1;
    lib3_ssam a; if (lib3_ssam_parse(b, n, &a)) { fprintf(stderr, "bad SSAM\n"); free(b); return 1; }
    lib3_ssam_entry *es = calloc(a.count ? a.count : 1, sizeof *es); uint8_t **own = calloc(a.count ? a.count : 1, sizeof *own);
    int replaced = 0;
    for (uint32_t i = 0; i < a.count; i++) {
        es[i] = a.entries[i];
        char p[1024]; snprintf(p, sizeof p, "%s/%s.txt", dir, a.entries[i].name);
        struct stat st; if (stat(p, &st)) continue;
        size_t tl; uint8_t *t = slurp(p, &tl); if (!t) return 1;
        lib3_msd m; int r = lib3_msd_parse_text((const char *)t, tl, &m); free(t);
        if (r) { fprintf(stderr, "%s: syntax error on line %d\n", p, r); return 1; }
        size_t bl; uint8_t *mb = lib3_msd_build(&m, &bl); lib3_msd_free(&m);
        if (ends(es[i].name, ".lz")) { size_t cl; uint8_t *c = lib3_lz10_compress(mb, bl, &cl); free(mb); mb = c; bl = cl; }
        es[i].data = mb; es[i].size = (uint32_t)bl; own[i] = mb; replaced++;
    }
    size_t ol; uint8_t *o = lib3_ssam_build(es, a.count, &ol); int r = spit(out, o, ol);
    printf("wrote %s (%zu bytes); %d entries replaced from text\n", out, ol, replaced);
    for (uint32_t i = 0; i < a.count; i++) free(own[i]);
    free(own); free(es); free(o); lib3_ssam_free(&a); free(b); return r;
}


/* nmdp-unwrap: .nmdp/.ntxp[.lz] -> plain .nsbmd/.nsbtx   |   nmdp-wrap: the reverse */
static int cmd_nmdp_unwrap(const char *in, const char *out)
{
    size_t n; uint8_t *b = slurp(in, &n); if (!b) return 1;
    size_t dl; int lz; uint8_t *d = maybe_lz(b, n, &dl, &lz); free(b);
    uint32_t type; const uint8_t *inner; size_t il;
    if (lib3_nmdp_unwrap(d, dl, &type, &inner, &il)) { fprintf(stderr, "not an NMDP file\n"); free(d); return 1; }
    int r = spit(out, inner, il);
    printf("type %u (%s), %zu bytes -> %s\n", type, !memcmp(inner, "BMD0", 4) ? "model" : !memcmp(inner, "BTX0", 4) ? "texture" : "?", il, out);
    free(d); return r;
}
static int cmd_nmdp_wrap(const char *in, const char *out, int argc, char **argv)
{
    size_t n; uint8_t *b = slurp(in, &n); if (!b) return 1;
    uint32_t type = n >= 4 && !memcmp(b, "BTX0", 4) ? 6 : 2; int lz = 0;
    for (int i = 4; i < argc; i++) { if (!strcmp(argv[i], "--lz")) lz = 1; else if (!strcmp(argv[i], "--type") && i + 1 < argc) type = (uint32_t)atoi(argv[++i]); }
    size_t wl; uint8_t *w = lib3_nmdp_wrap(type, b, n, &wl); free(b);
    if (lz) { size_t cl; uint8_t *c = lib3_lz10_compress(w, wl, &cl); free(w); w = c; wl = cl; }
    int r = spit(out, w, wl); free(w); return r;
}

static int usage(void)
{
    fputs("lib3 - Lost in Blue 3 (DS) file tools\n"
          "  ssam-list     ARCHIVE.dat\n"
          "  ssam-extract  ARCHIVE.dat OUTDIR            (also writes NAME.lz.dec for compressed entries)\n"
          "  ssam-repack   DIR NEW.dat                   (uses NAME.lz.dec if present)\n"
          "  msd-dump      FILE.msd[.lz] [OUT.txt]       (message data -> editable text)\n"
          "  msd-build     IN.txt OUT.msd [--lz]\n"
          "  nmdp-unwrap   IN.nmdp[.lz] OUT.nsbmd        (also .ntxp -> .nsbtx; standard Nitro files)\n"
          "  nmdp-wrap     IN.nsbmd OUT.nmdp [--lz] [--type N]\n"
          "  text-extract  msd.dat TXTDIR                (every message file in the archive -> TXTDIR/*.txt)\n"
          "  text-repack   msd.dat TXTDIR NEW_msd.dat    (rebuild archive using edited .txt files)\n", stderr);
    return 2;
}
int lib3tool_main(int argc, char **argv)
{
    if (argc < 3) return usage();
    const char *c = argv[1];
    if (!strcmp(c, "ssam-list")) return cmd_ssam_list(argv[2]);
    if (!strcmp(c, "ssam-extract") && argc >= 4) return cmd_ssam_extract(argv[2], argv[3]);
    if (!strcmp(c, "ssam-repack") && argc >= 4) return cmd_ssam_repack(argv[2], argv[3]);
    if (!strcmp(c, "msd-dump")) return cmd_msd_dump(argv[2], argc >= 4 ? argv[3] : NULL);
    if (!strcmp(c, "msd-build") && argc >= 4) return cmd_msd_build(argv[2], argv[3], argc >= 5 && !strcmp(argv[4], "--lz"));
    if (!strcmp(c, "nmdp-unwrap") && argc >= 4) return cmd_nmdp_unwrap(argv[2], argv[3]);
    if (!strcmp(c, "nmdp-wrap") && argc >= 4) return cmd_nmdp_wrap(argv[2], argv[3], argc, argv);
    if (!strcmp(c, "text-extract") && argc >= 4) return cmd_text_extract(argv[2], argv[3]);
    if (!strcmp(c, "text-repack") && argc >= 5) return cmd_text_repack(argv[2], argv[3], argv[4]);
    return usage();
}
