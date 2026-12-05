/* Lost in Blue 3 - map ".chain" files: a container of standard Nitro model/animation files.
 *   u32 count (always 6) | 12 zero bytes | 6 * { u32 offset, u32 size } | pieces from 0x40, each padded to 16 bytes
 *   slot 0 = BMD0 (NSBMD model)   slot 3 = BTA0 (texture animation)   slot 4 = BMA0 (material animation)
 *   slots 1, 2, 5 are empty in the European ROM.  Verified: parse -> build is byte-identical on all 36 files. */
#ifndef LIB3_CHAIN_H
#define LIB3_CHAIN_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define LIB3_CHAIN_SLOTS 6
typedef struct { const uint8_t *data; uint32_t size; } lib3_chain_slot;   /* size 0 = slot unused */
typedef struct { lib3_chain_slot slot[LIB3_CHAIN_SLOTS]; } lib3_chain;
int      lib3_chain_parse(const uint8_t *buf, size_t len, lib3_chain *out);   /* 0 = ok; slots point into buf */
uint8_t *lib3_chain_build(const lib3_chain *c, size_t *out_len);               /* malloc'd */
#ifdef __cplusplus
}
#endif
#endif
