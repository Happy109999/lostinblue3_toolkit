// C++ wrappers for map chain files and height files (C++11, header-only; link src/chain.c, src/height.c).
#ifndef LIB3_CHAIN_HPP
#define LIB3_CHAIN_HPP
#include "lib3_nmdp.hpp"
#include "lib3_chain.h"
#include "lib3_height.h"
namespace lib3 {

struct Chain {
    Bytes slot[LIB3_CHAIN_SLOTS];            // empty = unused. 0 = NSBMD model, 3 = NSBTA, 4 = NSBMA
    static const char *ext_for(const Bytes &b) {
        if (b.size() >= 4) {
            if (!std::memcmp(b.data(), "BMD0", 4)) return "nsbmd";
            if (!std::memcmp(b.data(), "BTA0", 4)) return "nsbta";
            if (!std::memcmp(b.data(), "BMA0", 4)) return "nsbma";
            if (!std::memcmp(b.data(), "BCA0", 4)) return "nsbca";
            if (!std::memcmp(b.data(), "BVA0", 4)) return "nsbva";
            if (!std::memcmp(b.data(), "BTP0", 4)) return "nsbtp";
        }
        return "bin";
    }
};

inline Chain chain_parse(const Bytes &file)
{
    lib3_chain c;
    if (lib3_chain_parse(file.data(), file.size(), &c)) throw std::runtime_error("not a valid chain file");
    Chain r;
    for (int i = 0; i < LIB3_CHAIN_SLOTS; i++)
        if (c.slot[i].size) r.slot[i].assign(c.slot[i].data, c.slot[i].data + c.slot[i].size);
    return r;
}

inline Bytes chain_build(const Chain &c)
{
    lib3_chain raw;
    for (int i = 0; i < LIB3_CHAIN_SLOTS; i++) { raw.slot[i].data = c.slot[i].data(); raw.slot[i].size = (uint32_t)c.slot[i].size(); }
    size_t n = 0; uint8_t *p = lib3_chain_build(&raw, &n);
    if (!p) throw std::runtime_error("out of memory");
    Bytes out(p, p + n); std::free(p); return out;
}

struct Height {
    uint8_t width = 0, height = 0;           // in blocks
    Bytes   blocks;                          // width*height*768 bytes; block layout not decoded
    size_t  block_count() const { return (size_t)width * height; }
};

inline Height height_parse(const Bytes &file)
{
    Height h; const uint8_t *bl = nullptr;
    if (lib3_height_parse(file.data(), file.size(), &h.width, &h.height, &bl)) throw std::runtime_error("not a valid height file");
    h.blocks.assign(bl, bl + (size_t)h.width * h.height * LIB3_HEIGHT_BLOCK);
    return h;
}

inline Bytes height_build(const Height &h)
{
    if (h.blocks.size() != h.block_count() * LIB3_HEIGHT_BLOCK) throw std::runtime_error("block data size does not match width*height*768");
    size_t n = 0; uint8_t *p = lib3_height_build(h.width, h.height, h.blocks.data(), &n);
    if (!p) throw std::runtime_error("out of memory");
    Bytes out(p, p + n); std::free(p); return out;
}
} // namespace lib3
#endif
