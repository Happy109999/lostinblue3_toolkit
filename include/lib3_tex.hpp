// Decode Nintendo DS texture files (NSBTX 'BTX0', or the TEX0 block inside an NSBMD 'BMD0') to RGBA images / PNG. C++11, header-only.
// Works directly on Lost in Blue 3 .ntxp files too (they are an NMDP wrapper around a BTX0), and on map .nsbtx files.
// Texture formats handled: 1 A3I5, 2 4-colour, 3 16-colour, 4 256-colour, 5 4x4 compressed, 6 A5I3, 7 direct colour.
// Layout used (TEX0 block, offsets relative to the block): u16@0x0C data size/8, u16@0x0E texture dict offset, u32@0x14 texture data offset,
// u16@0x1C compressed size/8, u32@0x24 compressed data offset, u32@0x28 compressed-info offset, u32@0x34 palette dict offset, u32@0x38 palette data offset.
#ifndef LIB3_TEX_HPP
#define LIB3_TEX_HPP
#include "lib3_nmdp.hpp"
#include <string>
#include <vector>
namespace lib3 {

struct Texture {
    std::string name, palette;       // palette = name of the palette that was used ("" for direct colour)
    int width = 0, height = 0, format = 0;
    Bytes rgba;                      // width*height*4
};

namespace tex_detail {
inline uint32_t u16(const Bytes &b, size_t o) { return o + 2 <= b.size() ? (uint32_t)(b[o] | b[o + 1] << 8) : 0; }
inline uint32_t u32(const Bytes &b, size_t o) { return o + 4 <= b.size() ? (uint32_t)(b[o] | b[o+1] << 8 | b[o+2] << 16 | (uint32_t)b[o+3] << 24) : 0; }
inline uint8_t  u8(const Bytes &b, size_t o) { return o < b.size() ? b[o] : 0; }
struct Entry { std::string name; size_t data; };           // data = offset of this entry's bytes
// Nitro 3D dictionary at 'off': 4-byte header, 8 bytes unknown, (n+1)*4-byte tree, u16 entry size, u16 block size, entries, 16-byte names
inline std::vector<Entry> dict(const Bytes &b, size_t off, size_t &entry_size) {
    std::vector<Entry> v; size_t n = u8(b, off + 1);
    size_t pos = off + 0x0C + (n + 1) * 4; entry_size = u16(b, pos); pos += 4;
    size_t names = pos + n * entry_size;
    if (names + n * 16 > b.size() || entry_size == 0) throw std::runtime_error("bad texture dictionary");
    for (size_t i = 0; i < n; i++) {
        std::string nm((const char *)&b[names + i * 16], 16); nm = nm.substr(0, nm.find('\0'));
        v.push_back({nm, pos + i * entry_size});
    }
    return v;
}
struct RGBA { uint8_t r, g, b, a; };
inline uint8_t e5(uint32_t v) { return (uint8_t)((v << 3) | (v >> 2)); }
inline RGBA col(const Bytes &b, size_t addr) { uint32_t c = u16(b, addr); return {e5(c & 31), e5((c >> 5) & 31), e5((c >> 10) & 31), 255}; }
inline void put(Bytes &o, size_t i, RGBA c) { o[i * 4] = c.r; o[i * 4 + 1] = c.g; o[i * 4 + 2] = c.b; o[i * 4 + 3] = c.a; }
inline RGBA mix(RGBA a, RGBA b, int wa, int wb) { return {(uint8_t)((a.r * wa + b.r * wb) / 8), (uint8_t)((a.g * wa + b.g * wb) / 8), (uint8_t)((a.b * wa + b.b * wb) / 8), 255}; }
}

inline std::vector<Texture> tex_decode(Bytes f)
{
    using namespace tex_detail;
    if (f.size() >= 4 && !std::memcmp(f.data(), "NMDP", 4)) f = nmdp_unwrap(f).inner;
    if (f.size() < 0x14 || (std::memcmp(f.data(), "BTX0", 4) && std::memcmp(f.data(), "BMD0", 4))) throw std::runtime_error("not a texture (BTX0/NMDP) or model with textures (BMD0)");
    size_t nblk = u16(f, 0x0E), blk = 0; bool found = false;
    for (size_t i = 0; i < nblk; i++) { size_t o = u32(f, 0x10 + 4 * i); if (o + 4 <= f.size() && !std::memcmp(&f[o], "TEX0", 4)) { blk = o; found = true; } }
    if (!found) throw std::runtime_error("no TEX0 block in this file (a map/character model keeps its textures in a separate .nsbtx/.ntxp)");
    size_t tex_data = blk + u32(f, blk + 0x14), ctex_data = blk + u32(f, blk + 0x24), ctex_info = blk + u32(f, blk + 0x28), pal_data = blk + u32(f, blk + 0x38);
    size_t es = 0, ps = 0;
    std::vector<Entry> tex = dict(f, blk + u16(f, blk + 0x0E), es);
    std::vector<Entry> pals; size_t paloff = u32(f, blk + 0x34);
    if (paloff && blk + paloff + 4 < f.size()) pals = dict(f, blk + paloff, ps);
    std::vector<Texture> out;
    for (const Entry &e : tex) {
        uint32_t off = u16(f, e.data) << 3, param = u16(f, e.data + 2);
        Texture t; t.name = e.name; t.width = 8 << ((param >> 4) & 7); t.height = 8 << ((param >> 7) & 7); t.format = (param >> 10) & 7;
        bool c0t = (param >> 13) & 1;
        t.rgba.assign((size_t)t.width * t.height * 4, 0);
        // pick a palette: same name, name + "_pl", else the only/first one
        const Entry *pe = nullptr;
        for (const Entry &p : pals) if (p.name == t.name) pe = &p;
        for (const Entry &p : pals) if (!pe && (p.name == t.name + "_pl" || p.name == t.name + "_PL")) pe = &p;
        if (!pe && !pals.empty()) pe = &pals[0];
        size_t pbase = pe ? pal_data + (u16(f, pe->data) << 3) : 0; if (pe) t.palette = pe->name;
        size_t npx = (size_t)t.width * t.height;
        auto color = [&](size_t idx) { return col(f, pbase + idx * 2); };
        switch (t.format) {
        case 1: case 6: {                                               // A3I5 / A5I3
            for (size_t i = 0; i < npx; i++) {
                uint8_t v = u8(f, tex_data + off + i); RGBA c;
                if (t.format == 1) { c = color(v & 31); uint32_t a = v >> 5; c.a = (uint8_t)((a << 5) | (a << 2) | (a >> 1)); }
                else { c = color(v & 7); c.a = (uint8_t)((v >> 3) * 255 / 31); }
                put(t.rgba, i, c);
            }
        } break;
        case 2: case 3: case 4: {
            int bpp = t.format == 2 ? 2 : t.format == 3 ? 4 : 8;
            for (size_t i = 0; i < npx; i++) {
                size_t bit = i * bpp; uint8_t byte = u8(f, tex_data + off + bit / 8);
                size_t idx = bpp == 8 ? byte : (byte >> (bit % 8)) & ((1 << bpp) - 1);
                RGBA c = color(idx); if (c0t && idx == 0) c.a = 0;
                put(t.rgba, i, c);
            }
        } break;
        case 5: {                                                       // 4x4 compressed
            size_t bw = t.width / 4, bh = t.height / 4;
            for (size_t by = 0; by < bh; by++) for (size_t bx = 0; bx < bw; bx++) {
                size_t bi = by * bw + bx; uint32_t d = u32(f, ctex_data + off + bi * 4); uint32_t info = u16(f, ctex_info + off / 2 + bi * 2);
                size_t pb = pbase + (info & 0x3fff) * 4; int mode = info >> 14; RGBA p[4] = {col(f, pb), col(f, pb + 2), col(f, pb + 4), col(f, pb + 6)};
                if (mode == 0) p[3].a = 0;
                else if (mode == 1) { p[2] = mix(p[0], p[1], 4, 4); p[3].a = 0; }
                else if (mode == 3) { RGBA a = p[0], b = p[1]; p[2] = mix(a, b, 5, 3); p[3] = mix(a, b, 3, 5); }
                for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) put(t.rgba, (by * 4 + y) * t.width + bx * 4 + x, p[(d >> (8 * y + 2 * x)) & 3]);
            }
        } break;
        case 7:
            for (size_t i = 0; i < npx; i++) { RGBA c = col(f, tex_data + off + i * 2); c.a = (u16(f, tex_data + off + i * 2) & 0x8000) ? 255 : 0; put(t.rgba, i, c); }
            break;
        default: throw std::runtime_error("texture '" + t.name + "' has unsupported format " + std::to_string(t.format));
        }
        out.push_back(t);
    }
    return out;
}

// Minimal PNG writer (RGBA8, stored/uncompressed deflate - big files but no dependencies).
inline Bytes png_encode(int w, int h, const Bytes &rgba)
{
    static uint32_t crct[256]; static bool init = false;
    if (!init) { for (uint32_t n = 0; n < 256; n++) { uint32_t c = n; for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1; crct[n] = c; } init = true; }
    auto crc = [&](const uint8_t *p, size_t n, uint32_t c = 0xFFFFFFFFu) { for (size_t i = 0; i < n; i++) c = crct[(c ^ p[i]) & 0xff] ^ (c >> 8); return c; };
    Bytes raw; raw.reserve((size_t)h * (w * 4 + 1));
    for (int y = 0; y < h; y++) { raw.push_back(0); raw.insert(raw.end(), rgba.begin() + (size_t)y * w * 4, rgba.begin() + (size_t)(y + 1) * w * 4); }
    Bytes z = {0x78, 0x01}; uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (size_t pos = 0; pos < raw.size() || pos == 0; ) {
        size_t n = std::min<size_t>(65535, raw.size() - pos); bool last = pos + n >= raw.size();
        z.push_back(last ? 1 : 0); z.push_back(n & 0xff); z.push_back(n >> 8); z.push_back(~n & 0xff); z.push_back((~n >> 8) & 0xff);
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n); pos += n; if (last) break;
    }
    uint32_t ad = (b << 16) | a; for (int i = 3; i >= 0; i--) z.push_back((ad >> (8 * i)) & 0xff);
    Bytes png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    auto chunk = [&](const char *type, const Bytes &data) {
        for (int i = 3; i >= 0; i--) png.push_back((data.size() >> (8 * i)) & 0xff);
        Bytes td(type, type + 4); td.insert(td.end(), data.begin(), data.end());
        png.insert(png.end(), td.begin(), td.end());
        uint32_t c = ~crc(td.data(), td.size()); for (int i = 3; i >= 0; i--) png.push_back((c >> (8 * i)) & 0xff);
    };
    Bytes ihdr; for (int i = 3; i >= 0; i--) ihdr.push_back((w >> (8 * i)) & 0xff); for (int i = 3; i >= 0; i--) ihdr.push_back((h >> (8 * i)) & 0xff);
    ihdr.push_back(8); ihdr.push_back(6); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    chunk("IHDR", ihdr); chunk("IDAT", z); chunk("IEND", Bytes());
    return png;
}
} // namespace lib3
#endif
