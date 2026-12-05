// C++ regression: over every archive in DATA, check the container formats rebuild byte-identically.
//   *.nmdp.lz / *.ntxp.lz  -> nmdp_wrap(nmdp_unwrap(x)) == x            *.chain.lz -> chain_build(chain_parse(x)) == x
//   *_height.bin.lz        -> height_build(height_parse(x)) == x        and LZ10 recompression decodes back
#include "lib3.hpp"
#include <cstdio>
static bool has(const std::string &s, const char *suf) { size_t n = std::strlen(suf); return s.size() >= n && s.compare(s.size() - n, n, suf) == 0; }
int main(int argc, char **argv)
{
    long ok[3] = {0, 0, 0}, bad = 0;
    for (int a = 1; a < argc; a++) {
        lib3::Bytes buf; try { buf = lib3::read_file(argv[a]); } catch (...) { continue; }
        lib3_ssam s; if (lib3_ssam_parse(buf.data(), buf.size(), &s)) continue;
        for (uint32_t i = 0; i < s.count; i++) {
            std::string n = s.entries[i].name; if (s.entries[i].size < 8) continue;
            int kind = (has(n, ".nmdp.lz") || has(n, ".ntxp.lz")) ? 0 : has(n, ".chain.lz") ? 1 : has(n, "_height.bin.lz") ? 2 : -1;
            if (kind < 0) continue;
            try {
                lib3::Bytes d = lib3::lz_decompress(lib3::Bytes(s.entries[i].data, s.entries[i].data + s.entries[i].size)), w;
                if (kind == 0) { lib3::Nmdp u = lib3::nmdp_unwrap(d); w = lib3::nmdp_wrap(u.type, u.inner); }
                else if (kind == 1) { lib3::Chain c = lib3::chain_parse(d); if (c.slot[0].size() < 4 || std::memcmp(c.slot[0].data(), "BMD0", 4)) throw std::runtime_error("slot 0 is not a model"); w = lib3::chain_build(c); }
                else w = lib3::height_build(lib3::height_parse(d));
                if (w == d && lib3::lz_decompress(lib3::lz10_compress(w)) == d) ok[kind]++; else { bad++; std::printf("FAIL %s\n", n.c_str()); }
            } catch (const std::exception &e) { bad++; std::printf("EXC %s: %s\n", n.c_str(), e.what()); }
        }
        lib3_ssam_free(&s);
    }
    std::printf("C++ container roundtrips: nmdp/ntxp %ld, chain %ld, height %ld ok; %ld failed\n", ok[0], ok[1], ok[2], bad);
    return bad != 0;
}
