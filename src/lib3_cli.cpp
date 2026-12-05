// lib3 - C++ front end for models (nmdp), map chains and height files. (Archives and text: use lib3tool.)
#include "lib3.hpp"
#include "lib3_script.hpp"
#include "lib3_tex.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <algorithm>
#include <map>
#include <vector>

extern "C" int lib3tool_main(int argc, char **argv);   // archives + text commands (C)
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir((p), 0777)
#endif

static const char *TOPICS[][2] = {
 {"rom",
  "ROM files\n"
  "  lib3 rom-list    GAME.nds                      list the files inside a ROM\n"
  "  lib3 rom-extract GAME.nds DIR                  unpack everything into DIR (DIR/data holds the .dat archives)\n"
  "  lib3 rom-patch   GAME.nds OUT.nds NAME=FILE .. put changed files back, e.g. msd.dat=new_msd.dat\n"},
 {"text",
  "Archives and dialogue\n"
  "  lib3 ssam-extract ARCHIVE.dat DIR              unpack a .dat archive (.lz files also get a decompressed NAME.lz.dec)\n"
  "  lib3 ssam-repack  DIR NEW.dat                  rebuild it\n"
  "  lib3 text-extract msd.dat DIR                  all dialogue as editable .txt files\n"
  "  lib3 text-repack  msd.dat DIR NEW_msd.dat      rebuild the dialogue archive from the .txt files\n"
  "  (also: ssam-list, msd-dump, msd-build)\n"},
 {"models",
  "Character models and textures\n"
  "  lib3 nmdp-unwrap c001.nmdp.lz c001.nsbmd       character model -> standard NSBMD (also .ntxp -> .nsbtx)\n"
  "  lib3 nmdp-wrap   c001.nsbmd c001.nmdp.lz       and back\n"
  "  lib3 tex-decode  c001.ntxp.lz OUTDIR           texture -> PNG   EXPERIMENTAL: fails on every game texture so far\n"
  "  lib3 tex-info    c001.ntxp.lz                  list the textures   (same limitation)\n"},
 {"maps",
  "Maps\n"
  "  lib3 chain-unpack map01_01.chain.lz DIR        map model + animations -> standard NSBMD/NSBTA/NSBMA files\n"
  "  lib3 chain-pack   DIR map01_01 NEW.chain.lz    and back\n"
  "  lib3 tex-decode   map01_01.nsbtx.lz OUTDIR     map texture -> PNG   (EXPERIMENTAL, see above)\n"
  "  lib3 map-files    GAME.nds map13_09            every file that belongs to one map\n"
  "  lib3 height-info | height-unpack | height-pack | height-fill | height-diff   (collision grid, see docs/MAPDATA.md)\n"},
 {"scripts",
  "Scripts\n"
  "  lib3 script-dump  A_map00_01.script out.txt    script -> text\n"
  "  lib3 script-build out.txt new.script           text -> script (edit values only; sizes must not change)\n"}
};
static int usage(const char *topic = nullptr)
{
    if (topic) {
        for (auto &t : TOPICS) if (!std::strcmp(t[0], topic)) { std::cerr << t[1]; return 2; }
        std::cerr << "unknown topic '" << topic << "'\n";
    }
    std::cerr <<
        "lib3 - Lost in Blue 3 (DS) toolkit.  Run  lib3 help <topic>  for the commands in each area:\n"
        "  rom      unpack and rebuild the ROM            text     dialogue and .dat archives\n"
        "  models   character models and textures         maps     map models, textures, collision grid\n"
        "  scripts  event scripts\n"
        "Quick start:  lib3 rom-extract game.nds work/   then edit, then   lib3 rom-patch game.nds new.nds NAME=FILE\n"
        "Files ending in .lz are compressed/decompressed automatically.\n";
    return 2;
}

static bool ends_with(const std::string &s, const char *suf)
{
    size_t n = std::strlen(suf); return s.size() >= n && s.compare(s.size() - n, n, suf) == 0;
}
static std::string stem_of(const std::string &path)
{
    size_t slash = path.find_last_of("/\\"); std::string f = slash == std::string::npos ? path : path.substr(slash + 1);
    return f.substr(0, f.find('.'));
}
static void save(const std::string &path, lib3::Bytes b)
{
    if (ends_with(path, ".lz")) b = lib3::lz10_compress(b);
    lib3::write_file(path, b);
}

// ---------------- Nintendo DS ROM handling ----------------
static uint32_t r32(const lib3::Bytes &b, size_t o) { return o + 4 <= b.size() ? (uint32_t)(b[o] | b[o+1] << 8 | b[o+2] << 16 | (uint32_t)b[o+3] << 24) : 0; }
static uint32_t r16(const lib3::Bytes &b, size_t o) { return o + 2 <= b.size() ? (uint32_t)(b[o] | b[o+1] << 8) : 0; }
static void w32(lib3::Bytes &b, size_t o, uint32_t v) { for (int i = 0; i < 4; i++) b[o + i] = (uint8_t)(v >> (8 * i)); }
static uint16_t crc16(const uint8_t *p, size_t n) {
    uint16_t c = 0xFFFF;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xA001 : c >> 1; }
    return c;
}
static void mkdirs(const std::string &path) {                       // mkdir -p for the directory part of a file path
    for (size_t i = 1; i < path.size(); i++) if (path[i] == '/') MKDIR(path.substr(0, i).c_str());
}
struct Rom {
    lib3::Bytes d; uint32_t fnt = 0, fat = 0, nfiles = 0;
    std::vector<std::pair<std::string, uint32_t>> files;            // (path, file id)
    explicit Rom(const std::string &p) {
        d = lib3::read_file(p);
        if (d.size() < 0x200) throw std::runtime_error("not a DS ROM (too small)");
        fnt = r32(d, 0x40); fat = r32(d, 0x48); nfiles = r32(d, 0x4c) / 8;
        if (fnt >= d.size() || fat + nfiles * 8 > d.size()) throw std::runtime_error("not a DS ROM (bad file tables)");
        walk(0xF000, "", 0);
        std::sort(files.begin(), files.end(), [](const std::pair<std::string, uint32_t> &a, const std::pair<std::string, uint32_t> &b) { return a.second < b.second; });
    }
    void walk(uint32_t dirid, const std::string &path, int depth) {
        if (depth > 16) return;
        size_t base = fnt + (size_t)(dirid & 0xfff) * 8;
        size_t pos = fnt + r32(d, base); uint32_t fid = r16(d, base + 4);
        while (pos < d.size()) {
            uint8_t b = d[pos++]; if (!b) break;
            size_t ln = b & 0x7f; if (pos + ln > d.size()) break;
            std::string nm((const char *)&d[pos], ln); pos += ln;
            if (b & 0x80) { uint32_t sid = r16(d, pos); pos += 2; walk(sid, path + nm + "/", depth + 1); }
            else files.emplace_back(path + nm, fid++);
        }
    }
    void entry(uint32_t fid, uint32_t &s, uint32_t &e) const { s = r32(d, fat + fid * 8); e = r32(d, fat + fid * 8 + 4); }
    lib3::Bytes file(uint32_t fid) const { uint32_t s, e; entry(fid, s, e); if (e < s || e > d.size()) throw std::runtime_error("bad file entry"); return lib3::Bytes(d.begin() + s, d.begin() + e); }
    uint32_t used_end() const { uint32_t m = r32(d, 0x80); for (uint32_t i = 0; i < nfiles; i++) { uint32_t s, e; entry(i, s, e); if (e > m) m = e; } return m; }
};

static int cmd_rom(const std::string &cmd, int argc, char **argv)
{
    Rom rom(argv[2]);
    if (cmd == "rom-list") {
        for (auto &f : rom.files) { uint32_t s, e; rom.entry(f.second, s, e); std::printf("%5u %10u  %s\n", f.second, e - s, f.first.c_str()); }
        return 0;
    }
    if (cmd == "rom-extract" && argc >= 4) {
        std::string out = argv[3]; MKDIR(out.c_str()); MKDIR((out + "/data").c_str()); MKDIR((out + "/overlays").c_str());
        for (auto &f : rom.files) { std::string p = out + "/data/" + f.first; mkdirs(p); lib3::write_file(p, rom.file(f.second)); }
        uint32_t a9o = r32(rom.d, 0x20), a9s = r32(rom.d, 0x2c), a7o = r32(rom.d, 0x30), a7s = r32(rom.d, 0x3c);
        if ((uint64_t)a9o + a9s <= rom.d.size()) lib3::write_file(out + "/arm9.bin", lib3::Bytes(rom.d.begin() + a9o, rom.d.begin() + a9o + a9s));
        if ((uint64_t)a7o + a7s <= rom.d.size()) lib3::write_file(out + "/arm7.bin", lib3::Bytes(rom.d.begin() + a7o, rom.d.begin() + a7o + a7s));
        uint32_t ovt = r32(rom.d, 0x50), ovs = r32(rom.d, 0x54); int nov = 0;
        for (uint32_t i = 0; i < ovs / 32; i++) {
            uint32_t id = r32(rom.d, ovt + i * 32), fid = r32(rom.d, ovt + i * 32 + 24);
            char nm[64]; std::snprintf(nm, sizeof nm, "/overlays/ov9_%02u.bin", id);
            if (fid < rom.nfiles) { lib3::write_file(out + nm, rom.file(fid)); nov++; }
        }
        std::printf("extracted %zu files, %d ARM9 overlays, arm9.bin, arm7.bin to %s\n", rom.files.size(), nov, out.c_str());
        return 0;
    }
    if (cmd == "rom-patch" && argc >= 5) {
        const char *outp = argv[3];
        for (int i = 4; i < argc; i++) {
            std::string spec = argv[i]; size_t eq = spec.find('='); if (eq == std::string::npos) throw std::runtime_error("expected NAME=FILE, got " + spec);
            std::string name = spec.substr(0, eq); lib3::Bytes nb = lib3::read_file(spec.substr(eq + 1));
            uint32_t fid = 0; bool found = false;
            for (auto &f : rom.files) if (f.first == name) { fid = f.second; found = true; }
            if (!found) throw std::runtime_error("no such file in ROM: " + name);
            uint32_t s, e; rom.entry(fid, s, e); uint32_t ne; const char *where;
            if (nb.size() <= e - s) { std::copy(nb.begin(), nb.end(), rom.d.begin() + s); ne = s + (uint32_t)nb.size(); where = "in place"; }
            else {
                s = (rom.used_end() + 0x1ff) & ~0x1ffu;
                if (rom.d.size() < s + nb.size()) rom.d.resize(s + nb.size(), 0xff);
                std::copy(nb.begin(), nb.end(), rom.d.begin() + s); ne = s + (uint32_t)nb.size(); where = "appended";
            }
            w32(rom.d, rom.fat + fid * 8, s); w32(rom.d, rom.fat + fid * 8 + 4, ne);
            std::printf("%s: %zu bytes (%s)\n", name.c_str(), nb.size(), where);
        }
        uint32_t end = rom.used_end(); if (end > r32(rom.d, 0x80)) w32(rom.d, 0x80, end);
        uint16_t c = crc16(rom.d.data(), 0x15E); rom.d[0x15E] = c & 0xff; rom.d[0x15F] = c >> 8;
        lib3::write_file(outp, rom.d); std::printf("wrote %s\n", outp);
        return 0;
    }
    return -1;
}

static int cmd_map_files(const std::string &romp, const std::string &stem)
{
    Rom rom(romp); int n = 0;
    for (auto &f : rom.files) {
        if (!ends_with(f.first, ".dat")) continue;
        lib3::Bytes b = rom.file(f.second); lib3_ssam s;
        if (lib3_ssam_parse(b.data(), b.size(), &s)) continue;
        for (uint32_t i = 0; i < s.count; i++)
            if (std::string(s.entries[i].name).find(stem) != std::string::npos) { std::printf("%-14s %9u  %s\n", f.first.c_str(), s.entries[i].size, s.entries[i].name); n++; }
        lib3_ssam_free(&s);
    }
    std::printf("%d files mention %s\n", n, stem.c_str());
    return 0;
}

static lib3::Height load_height(const char *p) { return lib3::height_parse(lib3::maybe_decompress(lib3::read_file(p))); }

static const char *EXTS[] = {"nsbmd", "nsbta", "nsbma", "nsbca", "nsbva", "nsbtp", "bin"};

int main(int argc, char **argv)
{
    if (argc >= 2 && std::string(argv[1]) == "help") return usage(argc >= 3 ? argv[2] : nullptr);
    if (argc < 3) return usage();
    const std::string cmd = argv[1];
    try {
        if (cmd.compare(0, 4, "rom-") == 0) { int r = cmd_rom(cmd, argc, argv); if (r >= 0) return r; return usage(); }
        if ((cmd == "tex-info" || cmd == "tex-decode") && argc >= 3) {
            if (cmd == "tex-decode" && argc < 4) return usage();
            std::vector<lib3::Texture> ts = lib3::tex_decode(lib3::maybe_decompress(lib3::read_file(argv[2])));
            static const char *FMT[] = {"none", "A3I5", "4-colour", "16-colour", "256-colour", "4x4 compressed", "A5I3", "direct"};
            if (cmd == "tex-decode") MKDIR(argv[3]);
            std::map<std::string, int> used;
            for (auto &t : ts) {
                std::string base = t.name.empty() ? "texture" : t.name; int n = used[base]++; if (n) base += "_" + std::to_string(n);
                std::printf("%-20s %4dx%-4d %-14s palette: %s\n", base.c_str(), t.width, t.height, FMT[t.format & 7], t.palette.empty() ? "-" : t.palette.c_str());
                if (cmd == "tex-decode") lib3::write_file(std::string(argv[3]) + "/" + base + ".png", lib3::png_encode(t.width, t.height, t.rgba));
            }
            std::printf("%zu textures%s\n", ts.size(), cmd == "tex-decode" ? (std::string(" written to ") + argv[3]).c_str() : ""); return 0;
        }
        if (cmd == "script-dump" && argc >= 4) {
            lib3::ScriptStats st; std::string t = lib3::script_dump(lib3::read_file(argv[2]), &st);
            lib3::write_file(argv[3], lib3::Bytes(t.begin(), t.end()));
            std::printf("%d of %d functions decoded (the rest are kept as raw bytes)\n", st.decoded, st.functions); return 0;
        }
        if (cmd == "script-build" && argc >= 4) {
            lib3::Bytes tb = lib3::read_file(argv[2]); bool rs = argc >= 5 && !std::strcmp(argv[4], "--allow-resize");
            lib3::write_file(argv[3], lib3::script_build(std::string(tb.begin(), tb.end()), rs)); std::printf("wrote %s\n", argv[3]); return 0;
        }
        if (cmd == "map-files" && argc >= 4) return cmd_map_files(argv[2], argv[3]);
        if (cmd == "height-fill" && argc >= 7) {
            lib3::Height h = load_height(argv[2]); unsigned bx = (unsigned)std::atoi(argv[3]), by = (unsigned)std::atoi(argv[4]);
            if (bx >= h.width || by >= h.height) throw std::runtime_error("block out of range");
            size_t o = ((size_t)by * h.width + bx) * LIB3_HEIGHT_BLOCK; int v = (int)std::strtol(argv[5], nullptr, 0);
            std::fill(h.blocks.begin() + o, h.blocks.begin() + o + LIB3_HEIGHT_BLOCK, (uint8_t)v);
            save(argv[6], lib3::height_build(h)); std::printf("block (%u,%u) = index %zu filled with 0x%02x (row-major order assumed)\n", bx, by, (size_t)by * h.width + bx, v & 0xff); return 0;
        }
        if (cmd == "height-diff" && argc >= 4) {
            lib3::Height a = load_height(argv[2]), b = load_height(argv[3]);
            if (a.width != b.width || a.height != b.height) throw std::runtime_error("different dimensions");
            int n = 0;
            for (size_t i = 0; i < a.block_count(); i++) {
                size_t cnt = 0; for (int k = 0; k < LIB3_HEIGHT_BLOCK; k++) if (a.blocks[i * LIB3_HEIGHT_BLOCK + k] != b.blocks[i * LIB3_HEIGHT_BLOCK + k]) cnt++;
                if (cnt) { std::printf("block %zu (x=%zu y=%zu): %zu of %d bytes differ\n", i, i % a.width, i / a.width, cnt, LIB3_HEIGHT_BLOCK); n++; }
            }
            std::printf("%d blocks differ\n", n); return 0;
        }
        if (cmd == "nmdp-unwrap" || cmd == "nmdp-info") {
            if (cmd == "nmdp-unwrap" && argc < 4) return usage();
            lib3::Nmdp n = lib3::nmdp_unwrap(lib3::maybe_decompress(lib3::read_file(argv[2])));
            std::printf("type %u, %s, %zu bytes\n", n.type, n.kind_name(), n.inner.size());
            if (cmd == "nmdp-unwrap") lib3::write_file(argv[3], n.inner);
            return 0;
        }
        if (cmd == "nmdp-wrap" && argc >= 4) {
            lib3::Bytes inner = lib3::read_file(argv[2]);
            lib3::Nmdp probe; probe.inner = inner;
            if (probe.kind() == lib3::Nmdp::Unknown) std::fprintf(stderr, "warning: input is not a BMD0/BTX0 file\n");
            uint32_t type = probe.kind() == lib3::Nmdp::Texture ? 6u : 2u;
            for (int i = 4; i + 1 < argc; i++) if (!std::strcmp(argv[i], "--type")) type = (uint32_t)std::atoi(argv[i + 1]);
            save(argv[3], lib3::nmdp_wrap(type, inner));
            std::printf("wrote %s\n", argv[3]); return 0;
        }
        if (cmd == "chain-info" || cmd == "chain-unpack") {
            if (cmd == "chain-unpack" && argc < 4) return usage();
            lib3::Chain c = lib3::chain_parse(lib3::maybe_decompress(lib3::read_file(argv[2])));
            std::string stem = stem_of(argv[2]);
            if (cmd == "chain-unpack") MKDIR(argv[3]);
            for (int i = 0; i < LIB3_CHAIN_SLOTS; i++) {
                if (c.slot[i].empty()) continue;
                const char *ext = lib3::Chain::ext_for(c.slot[i]);
                std::printf("slot %d: %s, %zu bytes\n", i, ext, c.slot[i].size());
                if (cmd == "chain-unpack")
                    lib3::write_file(std::string(argv[3]) + "/" + stem + ".slot" + std::to_string(i) + "." + ext, c.slot[i]);
            }
            return 0;
        }
        if (cmd == "chain-pack" && argc >= 5) {
            lib3::Chain c; int found = 0;
            for (int i = 0; i < LIB3_CHAIN_SLOTS; i++)
                for (const char *ext : EXTS) {
                    std::string p = std::string(argv[2]) + "/" + argv[3] + ".slot" + std::to_string(i) + "." + ext;
                    FILE *f = std::fopen(p.c_str(), "rb");
                    if (f) { std::fclose(f); c.slot[i] = lib3::read_file(p); found++; break; }
                }
            if (c.slot[0].empty()) throw std::runtime_error(std::string("no model (slot 0) found for ") + argv[3]);
            save(argv[4], lib3::chain_build(c));
            std::printf("wrote %s (%d slots)\n", argv[4], found); return 0;
        }
        if (cmd == "height-info" || cmd == "height-unpack") {
            if (cmd == "height-unpack" && argc < 4) return usage();
            lib3::Height h = lib3::height_parse(lib3::maybe_decompress(lib3::read_file(argv[2])));
            std::printf("%u x %u blocks (%zu blocks of %d bytes)\n", h.width, h.height, h.block_count(), LIB3_HEIGHT_BLOCK);
            if (cmd == "height-unpack") lib3::write_file(argv[3], h.blocks);
            return 0;
        }
        if (cmd == "height-pack" && argc >= 6) {
            lib3::Height h; h.width = (uint8_t)std::atoi(argv[2]); h.height = (uint8_t)std::atoi(argv[3]);
            h.blocks = lib3::read_file(argv[4]);
            save(argv[5], lib3::height_build(h));
            std::printf("wrote %s\n", argv[5]); return 0;
        }
    } catch (const std::exception &e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return lib3tool_main(argc, argv);
}
