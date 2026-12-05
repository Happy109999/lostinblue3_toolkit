#include "lib3_chain.h"
#include <stdlib.h>
#include <string.h>
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static size_t up16(size_t n) { return (n + 15) & ~(size_t)15; }

int lib3_chain_parse(const uint8_t *b, size_t n, lib3_chain *c)
{
    memset(c, 0, sizeof *c);
    if (n < 0x40 || rd32(b) != LIB3_CHAIN_SLOTS) return -1;
    for (int i = 0; i < LIB3_CHAIN_SLOTS; i++) {
        uint64_t off = rd32(b + 0x10 + i * 8), sz = rd32(b + 0x14 + i * 8);
        if (!sz) continue;
        if (off < 0x40 || off + sz > n) return -2;
        c->slot[i].data = b + off; c->slot[i].size = (uint32_t)sz;
    }
    return 0;
}

uint8_t *lib3_chain_build(const lib3_chain *c, size_t *out_len)
{
    size_t total = 0x40;
    for (int i = 0; i < LIB3_CHAIN_SLOTS; i++) total += up16(c->slot[i].size);
    uint8_t *o = calloc(total, 1);
    if (!o) return NULL;
    wr32(o, LIB3_CHAIN_SLOTS);
    size_t pos = 0x40;
    for (int i = 0; i < LIB3_CHAIN_SLOTS; i++) {
        if (!c->slot[i].size) continue;
        wr32(o + 0x10 + i * 8, (uint32_t)pos); wr32(o + 0x14 + i * 8, c->slot[i].size);
        memcpy(o + pos, c->slot[i].data, c->slot[i].size);
        pos += up16(c->slot[i].size);
    }
    *out_len = total;
    return o;
}
