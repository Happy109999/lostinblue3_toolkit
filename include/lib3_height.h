/* Lost in Blue 3 - map "_height.bin" files (terrain/collision grid).
 *   u8 width | u8 height | width*height blocks of 768 bytes each          (verified on all 36 files)
 * The layout of the 768 bytes INSIDE a block is NOT decoded yet; the data is smooth (looks like height ramps with
 * 0x20 as a flat floor level), so treat blocks as opaque. This API only splits and rejoins the container. */
#ifndef LIB3_HEIGHT_H
#define LIB3_HEIGHT_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define LIB3_HEIGHT_BLOCK 768
/* blocks points into buf (width*height*768 bytes). Returns 0 on success. */
int      lib3_height_parse(const uint8_t *buf, size_t len, uint8_t *width, uint8_t *height, const uint8_t **blocks);
uint8_t *lib3_height_build(uint8_t width, uint8_t height, const uint8_t *blocks, size_t *out_len);
#ifdef __cplusplus
}
#endif
#endif
