/* wrap(unwrap(x)) must equal x for every .nmdp/.ntxp in every archive. */
#include "lib3_ssam.h"
#include "lib3_nmdp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
    long ok = 0, bad = 0;
    for (int a = 1; a < argc; a++) {
        FILE *f = fopen(argv[a], "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *b = malloc(n); if (fread(b, 1, n, f) != (size_t)n) return 1; fclose(f);
        lib3_ssam s; if (lib3_ssam_parse(b, n, &s)) { free(b); continue; }
        for (uint32_t i = 0; i < s.count; i++) {
            const lib3_ssam_entry *e = &s.entries[i]; size_t l = strlen(e->name);
            if (l < 8 || (strcmp(e->name + l - 8, ".nmdp.lz") && strcmp(e->name + l - 8, ".ntxp.lz")) || e->size < 8) continue;
            size_t dl; uint8_t *d = lib3_lz_decompress(e->data, e->size, &dl); if (!d) continue;
            uint32_t type; const uint8_t *in; size_t il, wl; uint8_t *w = NULL;
            if (!lib3_nmdp_unwrap(d, dl, &type, &in, &il)) w = lib3_nmdp_wrap(type, in, il, &wl);
            if (w && wl == dl && !memcmp(w, d, dl) && il >= 4 && (!memcmp(in, "BMD0", 4) || !memcmp(in, "BTX0", 4))) ok++; else { bad++; printf("FAIL %s\n", e->name); }
            free(w); free(d);
        }
        lib3_ssam_free(&s); free(b);
    }
    printf("NMDP wrappers: %ld roundtrip ok, %ld failed\n", ok, bad);
    return bad != 0;
}
