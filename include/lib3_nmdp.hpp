// C++ convenience layer over the C library (lib3_ssam.h / lib3_nmdp.h). Header-only, C++11.
// Link against src/ssam.c and src/nmdp.c (compiled as C).
#ifndef LIB3_NMDP_HPP
#define LIB3_NMDP_HPP
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include "lib3_nmdp.h"
#include "lib3_ssam.h"

namespace lib3 {

using Bytes = std::vector<uint8_t>;

inline Bytes read_file(const std::string &path)
{
    FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) throw std::runtime_error("cannot open " + path);
    std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    Bytes b(n > 0 ? (size_t)n : 0);
    if (n > 0 && std::fread(b.data(), 1, b.size(), f) != b.size()) { std::fclose(f); throw std::runtime_error("read error: " + path); }
    std::fclose(f);
    return b;
}

inline void write_file(const std::string &path, const Bytes &b)
{
    FILE *f = std::fopen(path.c_str(), "wb");
    if (!f) throw std::runtime_error("cannot write " + path);
    if (!b.empty()) std::fwrite(b.data(), 1, b.size(), f);
    std::fclose(f);
}

// Nintendo LZ10/LZ11 -------------------------------------------------------
inline Bytes lz_decompress(const Bytes &in)
{
    size_t n = 0; uint8_t *p = lib3_lz_decompress(in.data(), in.size(), &n);
    if (!p) throw std::runtime_error("LZ decompression failed");
    Bytes out(p, p + n); std::free(p); return out;
}
inline Bytes lz10_compress(const Bytes &in)
{
    size_t n = 0; uint8_t *p = lib3_lz10_compress(in.data(), in.size(), &n);
    if (!p) throw std::runtime_error("LZ10 compression failed (input too large?)");
    Bytes out(p, p + n); std::free(p); return out;
}
// Decompress if the data starts with an LZ10/LZ11 header that decodes; otherwise return it unchanged.
inline Bytes maybe_decompress(const Bytes &in)
{
    if (in.size() >= 4 && (in[0] == 0x10 || in[0] == 0x11) && std::memcmp(in.data(), "NMDP", 4) != 0) {
        size_t n = 0; uint8_t *p = lib3_lz_decompress(in.data(), in.size(), &n);
        if (p) { Bytes out(p, p + n); std::free(p); return out; }
    }
    return in;
}

// NMDP / NTXP wrapper ------------------------------------------------------
struct Nmdp {
    enum Kind { Unknown, Model, Texture };
    uint32_t type = 2;   // 2 = model, 6 = texture (17 models use 0)
    Bytes    inner;      // a standard NSBMD ('BMD0') or NSBTX ('BTX0') file

    Kind kind() const {
        if (inner.size() >= 4 && !std::memcmp(inner.data(), "BMD0", 4)) return Model;
        if (inner.size() >= 4 && !std::memcmp(inner.data(), "BTX0", 4)) return Texture;
        return Unknown;
    }
    const char *kind_name() const { return kind() == Model ? "model (NSBMD)" : kind() == Texture ? "texture (NSBTX)" : "unknown"; }
};

inline Nmdp nmdp_unwrap(const Bytes &file)
{
    uint32_t type = 0; const uint8_t *inner = nullptr; size_t il = 0;
    if (lib3_nmdp_unwrap(file.data(), file.size(), &type, &inner, &il)) throw std::runtime_error("not a valid NMDP/NTXP file");
    Nmdp r; r.type = type; r.inner.assign(inner, inner + il); return r;
}

inline Bytes nmdp_wrap(uint32_t type, const Bytes &inner)
{
    size_t n = 0; uint8_t *p = lib3_nmdp_wrap(type, inner.data(), inner.size(), &n);
    if (!p) throw std::runtime_error("out of memory");
    Bytes out(p, p + n); std::free(p); return out;
}
// Picks type 6 for a BTX0 texture, otherwise 2 (model).
inline Bytes nmdp_wrap(const Bytes &inner)
{
    uint32_t type = (inner.size() >= 4 && !std::memcmp(inner.data(), "BTX0", 4)) ? 6u : 2u;
    return nmdp_wrap(type, inner);
}

} // namespace lib3
#endif
