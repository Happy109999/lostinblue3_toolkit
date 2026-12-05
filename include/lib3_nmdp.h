/* Konami's wrapper around standard Nitro model/texture files.
 *   *.nmdp  = 0x30-byte header + a standard NSBMD ('BMD0')   (type 2, or 0 for 17 files)
 *   *.ntxp  = 0x30-byte header + a standard NSBTX ('BTX0')   (type 6)
 * Header: 'NMDP' | u32 0x1000 | u64 0 | u32 1 | u32 type | u32 inner_size | u32 0x30 | 16 zero bytes.
 * Verified on all 837 wrapped files in the European ROM (wrap(unwrap(x)) == x). */
#ifndef LIB3_NMDP_H
#define LIB3_NMDP_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* inner points into buf. Returns 0 on success. */
int      lib3_nmdp_unwrap(const uint8_t *buf, size_t len, uint32_t *type, const uint8_t **inner, size_t *inner_len);
uint8_t *lib3_nmdp_wrap(uint32_t type, const uint8_t *inner, size_t inner_len, size_t *out_len);
#ifdef __cplusplus
}
#endif
#endif
