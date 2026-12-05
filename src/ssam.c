#include "lib3_ssam.h"
#include <stdlib.h>
#include <string.h>

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void     wr32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

uint8_t *lib3_lz_decompress(const uint8_t *s, size_t n, size_t *out_len)
{
    if (n < 4 || (s[0] != 0x10 && s[0] != 0x11)) return NULL;
    int type = s[0];
    size_t size = s[1] | s[2] << 8 | s[3] << 16, p = 4;
    if (size == 0) { if (n < 8) return NULL; size = rd32(s + 4); p = 8; }
    uint8_t *out = malloc(size ? size : 1);
    if (!out) return NULL;
    size_t o = 0;
    while (o < size) {
        if (p >= n) goto fail;
        unsigned flags = s[p++];
        for (int bit = 0; bit < 8 && o < size; bit++) {
            if (!(flags & (0x80u >> bit))) {
                if (p >= n) goto fail;
                out[o++] = s[p++];
                continue;
            }
            if (p >= n) goto fail;
            unsigned b0 = s[p];
            size_t len, dist;
            if (type == 0x10) {
                if (p + 2 > n) goto fail;
                len = (b0 >> 4) + 3; dist = (((b0 & 15) << 8) | s[p + 1]) + 1; p += 2;
            } else {
                unsigned ind = b0 >> 4;
                if (ind == 0) {
                    if (p + 3 > n) goto fail;
                    len = (((b0 & 15) << 4) | (s[p + 1] >> 4)) + 0x11;
                    dist = (((s[p + 1] & 15) << 8) | s[p + 2]) + 1; p += 3;
                } else if (ind == 1) {
                    if (p + 4 > n) goto fail;
                    len = (((size_t)(b0 & 15) << 12) | ((size_t)s[p + 1] << 4) | (s[p + 2] >> 4)) + 0x111;
                    dist = (((s[p + 2] & 15) << 8) | s[p + 3]) + 1; p += 4;
                } else {
                    if (p + 2 > n) goto fail;
                    len = ind + 1; dist = (((b0 & 15) << 8) | s[p + 1]) + 1; p += 2;
                }
            }
            if (dist > o) goto fail;
            for (size_t k = 0; k < len && o < size; k++, o++) out[o] = out[o - dist];
        }
    }
    *out_len = size;
    return out;
fail:
    free(out);
    return NULL;
}

#define HASH_BITS 15
#define HASH(k) ((((unsigned)src[k] << 10) ^ ((unsigned)src[(k) + 1] << 5) ^ src[(k) + 2]) & ((1u << HASH_BITS) - 1))

uint8_t *lib3_lz10_compress(const uint8_t *src, size_t n, size_t *out_len)
{
    if (n > 0xFFFFFF) return NULL;
    uint8_t *out = malloc(4 + n + n / 8 + 16);
    int32_t *head = malloc(sizeof(int32_t) << HASH_BITS);
    int32_t *prev = malloc(sizeof(int32_t) * (n ? n : 1));
    if (!out || !head || !prev) { free(out); free(head); free(prev); return NULL; }
    memset(head, 0xff, sizeof(int32_t) << HASH_BITS);
    out[0] = 0x10; out[1] = n & 0xff; out[2] = (n >> 8) & 0xff; out[3] = (n >> 16) & 0xff;
    size_t o = 4, i = 0;
    while (i < n) {
        size_t fp = o++; unsigned flags = 0;
        for (int bit = 0; bit < 8 && i < n; bit++) {
            size_t best = 0, bd = 0;
            if (i + 3 <= n) {
                int32_t c = head[HASH(i)]; int tries = 128;
                while (c >= 0 && i - (size_t)c <= 4096 && tries--) {
                    size_t l = 0, d = i - (size_t)c;
                    while (l < 18 && i + l < n && src[i + l - d] == src[i + l]) l++;
                    if (l > best) { best = l; bd = d; if (l == 18) break; }
                    c = prev[c];
                }
            }
            size_t adv = 1;
            if (best >= 3) {
                flags |= 0x80u >> bit;
                out[o++] = (uint8_t)(((best - 3) << 4) | ((bd - 1) >> 8));
                out[o++] = (uint8_t)((bd - 1) & 0xff);
                adv = best;
            } else out[o++] = src[i];
            for (size_t k = 0; k < adv; k++, i++)
                if (i + 3 <= n) { unsigned h = HASH(i); prev[i] = head[h]; head[h] = (int32_t)i; }
        }
        out[fp] = (uint8_t)flags;
    }
    free(head); free(prev);
    *out_len = o;
    return out;
}

int lib3_ssam_parse(const uint8_t *buf, size_t len, lib3_ssam *out)
{
    memset(out, 0, sizeof *out);
    if (len < 8 || memcmp(buf, "SSAM", 4)) return -1;
    uint32_t n = rd32(buf + 4);
    uint64_t base = 8 + (uint64_t)n * 40;
    if (base > len) return -2;
    out->entries = calloc(n ? n : 1, sizeof *out->entries);
    if (!out->entries) return -3;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *e = buf + 8 + (size_t)i * 40;
        uint64_t off = base + rd32(e), sz = rd32(e + 4);
        if (off + sz > len) { lib3_ssam_free(out); return -4; }
        lib3_ssam_entry *d = &out->entries[i];
        memcpy(d->name, e + 8, LIB3_SSAM_NAME_LEN); d->name[LIB3_SSAM_NAME_LEN] = 0;
        d->data = buf + off; d->size = (uint32_t)sz;
    }
    out->count = n;
    return 0;
}

void lib3_ssam_free(lib3_ssam *a) { free(a->entries); a->entries = NULL; a->count = 0; }

uint8_t *lib3_ssam_build(const lib3_ssam_entry *e, uint32_t n, size_t *out_len)
{
    uint64_t off = 0x1f8, *offs = malloc(sizeof(uint64_t) * (n ? n : 1));
    if (!offs) return NULL;
    for (uint32_t i = 0; i < n; i++) { offs[i] = off; off = ((off + e[i].size + 8 + 0x200) / 0x200) * 0x200 - 8; }
    size_t base = 8 + (size_t)n * 40, total = base + off;
    uint8_t *out = calloc(total, 1);
    if (!out) { free(offs); return NULL; }
    memcpy(out, "SSAM", 4); wr32(out + 4, n);
    for (uint32_t i = 0; i < n; i++) {
        uint8_t *t = out + 8 + (size_t)i * 40;
        wr32(t, (uint32_t)offs[i]); wr32(t + 4, e[i].size);
        size_t l = strnlen(e[i].name, LIB3_SSAM_NAME_LEN); memcpy(t + 8, e[i].name, l);
        if (e[i].size) memcpy(out + base + offs[i], e[i].data, e[i].size);
    }
    free(offs);
    *out_len = total;
    return out;
}
