#include "lib3_nmdp.h"
#include <stdlib.h>
#include <string.h>
static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
int lib3_nmdp_unwrap(const uint8_t *b, size_t n, uint32_t *type, const uint8_t **inner, size_t *il)
{
    if (n < 0x30 || memcmp(b, "NMDP", 4)) return -1;
    uint32_t sz = rd32(b + 0x18), off = rd32(b + 0x1c);
    if (off != 0x30 || (size_t)off + sz > n) return -2;
    *type = rd32(b + 0x14); *inner = b + off; *il = sz;
    return 0;
}
uint8_t *lib3_nmdp_wrap(uint32_t type, const uint8_t *in, size_t il, size_t *ol)
{
    uint8_t *o = calloc(0x30 + il, 1); if (!o) return NULL;
    memcpy(o, "NMDP", 4); wr32(o + 4, 0x1000); wr32(o + 0x10, 1); wr32(o + 0x14, type);
    wr32(o + 0x18, (uint32_t)il); wr32(o + 0x1c, 0x30);
    memcpy(o + 0x30, in, il); *ol = 0x30 + il; return o;
}
