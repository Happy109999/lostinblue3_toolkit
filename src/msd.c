#include "lib3_msd.h"
#include <stdlib.h>
#include <string.h>
#include "lib3_compat.h"

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void wr32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void wr16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }

void lib3_msd_free(lib3_msd *m)
{
    for (uint32_t i = 0; i < m->count; i++) { free(m->msgs[i].text); free(m->msgs[i].tail); }
    free(m->msgs); free(m->pre);
    memset(m, 0, sizeof *m);
}

int lib3_msd_parse(const uint8_t *b, size_t len, lib3_msd *out)
{
    memset(out, 0, sizeof *out);
    if (len < 0x10 || memcmp(b, "MSDA", 4)) return -1;
    out->version = rd32(b + 4); out->reserved = rd32(b + 12);
    uint32_t n = rd32(b + 8);
    size_t tab_end = 0x10 + (size_t)n * 12;
    if (tab_end > len) return -2;
    out->msgs = calloc(n ? n : 1, sizeof *out->msgs);
    if (!out->msgs) return -3;
    out->count = n;
    size_t first = n ? rd32(b + 0x10 + 8) : len;
    if (first < tab_end || first > len) { lib3_msd_free(out); return -4; }
    out->pre_len = first - tab_end;
    out->pre = malloc(out->pre_len ? out->pre_len : 1);
    memcpy(out->pre, b + tab_end, out->pre_len);
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *e = b + 0x10 + (size_t)i * 12;
        lib3_msd_msg *g = &out->msgs[i];
        g->id = rd32(e); g->kind = rd16(e + 4); g->pad = rd16(e + 6);
        size_t off = rd32(e + 8);
        size_t nxt = (i + 1 < n) ? rd32(e + 12 + 8) : len;
        if (off < first || off > nxt || nxt > len || (off & 1)) { lib3_msd_free(out); return -5; }
        size_t p = off;
        while (p + 2 <= nxt && rd16(b + p) != 0) p += 2;
        if (p + 2 > nxt) { lib3_msd_free(out); return -6; }          /* no terminator inside its span */
        g->text_len = (p - off) / 2;
        g->text = malloc((g->text_len + 1) * 2);
        for (size_t k = 0; k < g->text_len; k++) g->text[k] = rd16(b + off + k * 2);
        g->text[g->text_len] = 0;
        g->tail_len = nxt - (p + 2);
        g->tail = malloc(g->tail_len ? g->tail_len : 1);
        memcpy(g->tail, b + p + 2, g->tail_len);
    }
    return 0;
}

uint8_t *lib3_msd_build(const lib3_msd *m, size_t *out_len)
{
    size_t total = 0x10 + (size_t)m->count * 12 + m->pre_len;
    for (uint32_t i = 0; i < m->count; i++) total += m->msgs[i].text_len * 2 + 2 + m->msgs[i].tail_len;
    uint8_t *o = calloc(total, 1);
    if (!o) return NULL;
    memcpy(o, "MSDA", 4); wr32(o + 4, m->version); wr32(o + 8, m->count); wr32(o + 12, m->reserved);
    size_t p = 0x10 + (size_t)m->count * 12;
    memcpy(o + p, m->pre, m->pre_len); p += m->pre_len;
    for (uint32_t i = 0; i < m->count; i++) {
        const lib3_msd_msg *g = &m->msgs[i];
        uint8_t *e = o + 0x10 + (size_t)i * 12;
        wr32(e, g->id); wr16(e + 4, g->kind); wr16(e + 6, g->pad); wr32(e + 8, (uint32_t)p);
        for (size_t k = 0; k < g->text_len; k++) wr16(o + p + k * 2, g->text[k]);
        p += g->text_len * 2 + 2;                                   /* terminator already zero */
        memcpy(o + p, g->tail, g->tail_len); p += g->tail_len;
    }
    *out_len = total;
    return o;
}

/* ---------- text form ---------- */
static void put_utf8(FILE *f, uint32_t c)
{
    if (c < 0x80) fputc(c, f);
    else if (c < 0x800) { fputc(0xC0 | c >> 6, f); fputc(0x80 | (c & 63), f); }
    else if (c < 0x10000) { fputc(0xE0 | c >> 12, f); fputc(0x80 | ((c >> 6) & 63), f); fputc(0x80 | (c & 63), f); }
    else { fputc(0xF0 | c >> 18, f); fputc(0x80 | ((c >> 12) & 63), f); fputc(0x80 | ((c >> 6) & 63), f); fputc(0x80 | (c & 63), f); }
}

int lib3_msd_dump_text(const lib3_msd *m, FILE *f)
{
    fprintf(f, "#MSD version=%u reserved=%u", m->version, m->reserved);
    if (m->pre_len) { fprintf(f, " pre="); for (size_t i = 0; i < m->pre_len; i++) fprintf(f, "%02x", m->pre[i]); }
    fputc('\n', f);
    for (uint32_t i = 0; i < m->count; i++) {
        const lib3_msd_msg *g = &m->msgs[i];
        if (g->pad != 0xCCCC) fprintf(f, "#pad=%04x\n", g->pad);   /* applies to the next line */
        fprintf(f, "%u\t%u\t", g->id, g->kind);
        for (size_t k = 0; k < g->text_len; k++) {
            uint32_t c = g->text[k];
            if (c >= 0xD800 && c < 0xDC00 && k + 1 < g->text_len && g->text[k + 1] >= 0xDC00 && g->text[k + 1] < 0xE000) {
                c = 0x10000 + ((c - 0xD800) << 10) + (g->text[k + 1] - 0xDC00); k++; put_utf8(f, c);
            } else if (c == '\n') fputs("\\n", f);
            else if (c == '\t') fputs("\\t", f);
            else if (c == '\r') fputs("\\r", f);
            else if (c == '\\') fputs("\\\\", f);
            else if (c < 0x20 || (c >= 0xD800 && c < 0xE000)) fprintf(f, "\\u%04X", c);
            else put_utf8(f, c);
        }
        if (!(g->tail_len == 2 && g->tail[0] == 0 && g->tail[1] == 0)) {
            fputc('\t', f);
            for (size_t i2 = 0; i2 < g->tail_len; i2++) fprintf(f, "%02x", g->tail[i2]);
        }
        fputc('\n', f);
    }
    return ferror(f) ? -1 : 0;
}

static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static uint8_t *unhex(const char *s, size_t n, size_t *out)
{
    if (n & 1) return NULL;
    uint8_t *b = malloc(n / 2 + 1);
    for (size_t i = 0; i < n / 2; i++) {
        int h = hexv(s[2 * i]), l = hexv(s[2 * i + 1]);
        if (h < 0 || l < 0) { free(b); return NULL; }
        b[i] = h << 4 | l;
    }
    *out = n / 2;
    return b;
}

int lib3_msd_parse_text(const char *t, size_t len, lib3_msd *out)
{
    memset(out, 0, sizeof *out);
    size_t cap = 64; out->msgs = calloc(cap, sizeof *out->msgs);
    int line = 0; uint16_t pending_pad = 0xCCCC; size_t p = 0;
    out->version = 0x10000;
    while (p < len) {
        const char *ls = t + p; const char *nl = memchr(ls, '\n', len - p);
        size_t ll = nl ? (size_t)(nl - ls) : len - p; p += ll + 1; line++;
        if (ll && ls[ll - 1] == '\r') ll--;
        if (ll == 0) continue;
        if (ls[0] == '#') {
            unsigned v, r, pd;
            if (!strncmp(ls, "#MSD", 4)) {
                char *tmp = lib3_strndup(ls, ll);
                if (sscanf(tmp, "#MSD version=%u reserved=%u", &v, &r) == 2) { out->version = v; out->reserved = r; }
                char *pr = strstr(tmp, "pre=");
                if (pr) { out->pre = unhex(pr + 4, strlen(pr + 4), &out->pre_len); if (!out->pre) { free(tmp); lib3_msd_free(out); return line; } }
                free(tmp);
            } else if (sscanf(ls, "#pad=%x", &pd) == 1) pending_pad = (uint16_t)pd;
            continue;
        }
        if (out->count == cap) { cap *= 2; out->msgs = realloc(out->msgs, cap * sizeof *out->msgs); }
        lib3_msd_msg *g = &out->msgs[out->count]; memset(g, 0, sizeof *g);
        char *end; g->id = (uint32_t)strtoul(ls, &end, 10);
        if (*end != '\t') { lib3_msd_free(out); return line; }
        g->kind = (uint16_t)strtoul(end + 1, &end, 10);
        if (*end != '\t') { lib3_msd_free(out); return line; }
        g->pad = pending_pad; pending_pad = 0xCCCC;
        const char *s = end + 1, *le = ls + ll;
        g->text = malloc((ll + 2) * sizeof(uint16_t)); size_t n = 0;
        while (s < le && *s != '\t') {
            uint32_t c; unsigned char u = (unsigned char)*s;
            if (u == '\\' && s + 1 < le) {
                char e = s[1]; s += 2;
                if (e == 'n') c = '\n'; else if (e == 't') c = '\t'; else if (e == 'r') c = '\r'; else if (e == '\\') c = '\\';
                else if (e == 'u' && s + 4 <= le) { c = 0; for (int k = 0; k < 4; k++) { int h = hexv(s[k]); if (h < 0) { free(g->text); lib3_msd_free(out); return line; } c = c << 4 | h; } s += 4; }
                else { free(g->text); lib3_msd_free(out); return line; }
            } else if (u < 0x80) { c = u; s++; }
            else if ((u >> 5) == 6 && s + 1 < le) { c = (u & 31) << 6 | (s[1] & 63); s += 2; }
            else if ((u >> 4) == 14 && s + 2 < le) { c = (u & 15) << 12 | (s[1] & 63) << 6 | (s[2] & 63); s += 3; }
            else if ((u >> 3) == 30 && s + 3 < le) { c = (u & 7) << 18 | (s[1] & 63) << 12 | (s[2] & 63) << 6 | (s[3] & 63); s += 4; }
            else { free(g->text); lib3_msd_free(out); return line; }
            if (c >= 0x10000) { c -= 0x10000; g->text[n++] = 0xD800 + (c >> 10); g->text[n++] = 0xDC00 + (c & 0x3FF); }
            else g->text[n++] = (uint16_t)c;
        }
        g->text_len = n; g->text[n] = 0;
        if (s < le && *s == '\t') {
            g->tail = unhex(s + 1, (size_t)(le - s - 1), &g->tail_len);
            if (!g->tail) { free(g->text); lib3_msd_free(out); return line; }
        } else { g->tail = calloc(2, 1); g->tail_len = 2; }
        out->count++;
    }
    return 0;
}
