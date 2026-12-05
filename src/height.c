#include "lib3_height.h"
#include <stdlib.h>
#include <string.h>
int lib3_height_parse(const uint8_t *b, size_t n, uint8_t *w, uint8_t *h, const uint8_t **blocks)
{
    if (n < 2) return -1;
    if (n != 2 + (size_t)b[0] * b[1] * LIB3_HEIGHT_BLOCK) return -2;
    *w = b[0]; *h = b[1]; *blocks = b + 2;
    return 0;
}
uint8_t *lib3_height_build(uint8_t w, uint8_t h, const uint8_t *blocks, size_t *out_len)
{
    size_t body = (size_t)w * h * LIB3_HEIGHT_BLOCK;
    uint8_t *o = malloc(2 + body);
    if (!o) return NULL;
    o[0] = w; o[1] = h; memcpy(o + 2, blocks, body);
    *out_len = 2 + body;
    return o;
}
