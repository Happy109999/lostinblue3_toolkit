/* Round-trips every LZ-compressed entry of every archive: decompress -> compress -> decompress must match. */
#include "lib3_ssam.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
    long ok = 0, bad = 0, nolz = 0, bytes_in = 0, bytes_re = 0;
    for (int a = 1; a < argc; a++) {
        FILE *f = fopen(argv[a], "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) return 1; fclose(f);
        lib3_ssam s; if (lib3_ssam_parse(b, n, &s)) { free(b); continue; }
        for (uint32_t i = 0; i < s.count; i++) {
            const lib3_ssam_entry *e = &s.entries[i]; size_t l = strlen(e->name);
            if (l < 3 || strcmp(e->name + l - 3, ".lz") || e->size < 4) continue;
            size_t dl; uint8_t *d = lib3_lz_decompress(e->data, e->size, &dl);
            if (!d) { nolz++; continue; }
            size_t cl; uint8_t *c = lib3_lz10_compress(d, dl, &cl);
            size_t rl; uint8_t *r = c ? lib3_lz_decompress(c, cl, &rl) : NULL;
            if (r && rl == dl && !memcmp(r, d, dl)) { ok++; bytes_in += e->size; bytes_re += cl; } else { bad++; printf("FAIL %s %s\n", argv[a], e->name); }
            free(d); free(c); free(r);
        }
        lib3_ssam_free(&s); free(b);
    }
    printf("LZ entries: %ld roundtrip ok, %ld failed, %ld undecodable; original %ld bytes -> recompressed %ld bytes\n", ok, bad, nolz, bytes_in, bytes_re);
    return bad != 0;
}
