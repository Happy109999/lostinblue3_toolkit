/* Lost in Blue 3 (Nintendo DS) - SSAM archive + Nintendo LZ10/LZ11 support. */
#ifndef LIB3_SSAM_H
#define LIB3_SSAM_H
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Nintendo BIOS-style LZ compression (type 0x10 = LZ10, 0x11 = LZ11) ---- */
/* Returns malloc'd buffer (caller frees) or NULL on malformed input. */
uint8_t *lib3_lz_decompress(const uint8_t *src, size_t src_len, size_t *out_len);
/* LZ10 compressor (valid for the game's decompressor; not byte-identical to Nintendo's encoder). */
uint8_t *lib3_lz10_compress(const uint8_t *src, size_t src_len, size_t *out_len);

/* ---- SSAM archive ----
 * 'SSAM' | u32 count | count * { u32 off; u32 size; char name[32]; }
 * file data lives at (off + 8 + count*40); (off+8) is 0x200-aligned with >=1 pad byte after each file. */
#define LIB3_SSAM_NAME_LEN 32
typedef struct {
    char           name[LIB3_SSAM_NAME_LEN + 1]; /* NUL-terminated copy */
    const uint8_t *data;                         /* points into the archive buffer */
    uint32_t       size;
} lib3_ssam_entry;

typedef struct {
    lib3_ssam_entry *entries;
    uint32_t         count;
} lib3_ssam;

/* Parse an in-memory archive. The buffer must outlive the result. Returns 0 on success. */
int  lib3_ssam_parse(const uint8_t *buf, size_t len, lib3_ssam *out);
void lib3_ssam_free(lib3_ssam *a);
/* Build an archive from entries (names truncated to 32 chars). Returns malloc'd buffer. */
uint8_t *lib3_ssam_build(const lib3_ssam_entry *entries, uint32_t count, size_t *out_len);

#ifdef __cplusplus
}
#endif
#endif
