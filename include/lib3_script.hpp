// Lost in Blue 3 script files (hich.dat: X_mapNN_MM.script, magic 'MHCS') - disassemble to text and assemble back. C++11, header-only.
//
// File: 'MHCS' | u16 1 | u16 1 | u32 table_offset | ... header up to 0x20 | prelude (code/data before the first table function) |
//       functions | table: u32 count, count * { u32 key (hash of the function name), u32 offset }  (sorted by key)
// Instruction: u16 opcode + operands (b=u8 w=u16 d=u32 s=NUL-terminated string).  The operand layouts below were recovered by running
// the game's own handlers in an emulator and checking that 745 of 850 functions tile exactly; functions that do not decode are kept as raw bytes.
// Opcodes 5-33 are the built-in VM commands (see docs/VM_SPEC.md); the others are named op_NNN because their meaning is not known.
#ifndef LIB3_SCRIPT_HPP
#define LIB3_SCRIPT_HPP
#include "lib3_nmdp.hpp"
#include <algorithm>
#include <cstdio>
#include <map>
#include <sstream>
#include <string>
#include <vector>
namespace lib3 {
namespace script_detail {
static const char *const LAYOUT[222] = {
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    "",
    "ww",
    "ww",
    "w",
    "ww",
    "ww",
    "d",
    "wwd",
    "wwd",
    "dd",
    "wwdd",
    "wwdd",
    "",
    "ww",
    "ww",
    "ww",
    "ww",
    "ww",
    "wwd",
    "ww",
    "ww",
    "wwd",
    "wwd",
    "wwd",
    "wwddd",
    "w",
    "w",
    "wd",
    "wd",
    "dw",
    "w",
    "dww",
    "dww",
    "dww",
    "dww",
    "dddww",
    "dwwd",
    "dd",
    "dd",
    "d",
    nullptr,
    "dw",
    "wwww",
    "d",
    nullptr,
    "ddb",
    "dwwwww",
    "dw",
    "d",
    "d",
    "ddwwwwd",
    nullptr,
    "db",
    "ddw",
    "d",
    nullptr,
    "dwww",
    "ddwww",
    nullptr,
    "d",
    "dwwd",
    "dwwwd",
    "ddwd",
    "d",
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    "wwddd",
    "w",
    "w",
    "wwwwddd",
    nullptr,
    "ww",
    nullptr,
    "w",
    "",
    "wbw",
    "w",
    nullptr,
    "w",
    "",
    "wwww",
    "www",
    nullptr,
    "dwb",
    "dwb",
    nullptr,
    nullptr,
    "ddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd",
    nullptr,
    nullptr,
    nullptr,
    "wwdddwdd",
    "w",
    "w",
    "ddb",
    "ddd",
    "dddddddd",
    "dddddddd",
    "dwwd",
    nullptr,
    nullptr,
    "dwd",
    "ddwd",
    nullptr,
    nullptr,
    "dd",
    nullptr,
    "ddd",
    "dd",
    nullptr,
    nullptr,
    nullptr,
    "",
    "ddd",
    "w",
    "dd",
    nullptr,
    "dd",
    "dddddd",
    "dww",
    "dww",
    "dww",
    "dww",
    "w",
    "www",
    nullptr,
    "dwww",
    "dww",
    "wdwww",
    "ww",
    "w",
    "dd",
    "ddd",
    nullptr,
    nullptr,
    "dddwd",
    "dw",
    nullptr,
    "w",
    "dw",
    "dw",
    "dww",
    "d",
    nullptr,
    "",
    "bss",
    nullptr,
    "b",
    "bs",
    nullptr,
    nullptr,
    "bdbdd",
    nullptr,
    nullptr,
    nullptr,
    "bb",
    "bb",
    "bddd",
    "bwww",
    "s",
    "",
    nullptr,
    nullptr,
    nullptr,
    "ds",
    "d",
    "dddb",
    "",
    nullptr,
    nullptr,
    nullptr,
    "bbsdd",
    nullptr,
    nullptr,
    "ddwww",
    "db",
    "dww",
    nullptr,
    "dddww",
    "d",
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    "d",
    nullptr,
    nullptr,
    "dddd",
    "dddd",
    "dww",
    nullptr,
    "ddwdd",
    "wwd",
    "wdd",
    "d",
    "",
    "ddwdd",
    "dw",
    "www",
    nullptr,
    nullptr,
    "dw",
    nullptr,
    "dd",
    nullptr,
    nullptr,
    "dw",
};
static const char *const NAME[222] = {
    "",
    "",
    "",
    "",
    "",
    "END",
    "END_IF_FLAG",
    "END_IF_NOT_FLAG",
    "SLEEP",
    "WAIT_FLAG_SET",
    "WAIT_FLAG_CLEAR",
    "JUMP",
    "JUMP_IF_FLAG",
    "JUMP_IF_NOT_FLAG",
    "CALL",
    "CALL_IF_FLAG",
    "CALL_IF_NOT_FLAG",
    "RETURN",
    "RETURN_IF_FLAG",
    "RETURN_IF_NOT_FLAG",
    "FLAG_SET",
    "FLAG_CLEAR",
    "FLAG_TOGGLE",
    "VAR_SET",
    "VAR_INC",
    "VAR_DEC",
    "VAR_ADD",
    "VAR_MUL",
    "VAR_DIV",
    "JUMP_IF_VAR",
    "CAST_OP_30",
    "CAST_OP_31",
    "CAST_JUMP_IF",
    "CAST_JUMP_IFNOT",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
    "",
};
inline uint32_t g32(const Bytes &b, size_t o) { return o + 4 <= b.size() ? (uint32_t)(b[o] | b[o+1] << 8 | b[o+2] << 16 | (uint32_t)b[o+3] << 24) : 0; }
inline void p32(Bytes &b, size_t o, uint32_t v) { for (int i = 0; i < 4; i++) b[o + i] = (uint8_t)(v >> (8 * i)); }
inline std::string hexs(const uint8_t *p, size_t n) { std::string s; char t[3]; for (size_t i = 0; i < n; i++) { std::snprintf(t, 3, "%02x", p[i]); s += t; } return s; }
inline Bytes unhex(const std::string &s) {
    Bytes b; auto v = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    if (s.size() % 2) throw std::runtime_error("odd-length hex");
    for (size_t i = 0; i < s.size(); i += 2) { int h = v(s[i]), l = v(s[i + 1]); if (h < 0 || l < 0) throw std::runtime_error("bad hex"); b.push_back((uint8_t)(h << 4 | l)); }
    return b;
}
inline std::string qstr(const Bytes &b, size_t s, size_t e) {
    std::string r = "\""; char t[8];
    for (size_t i = s; i < e; i++) { uint8_t c = b[i]; if (c == '"' || c == '\\') { r += '\\'; r += (char)c; } else if (c < 0x20 || c >= 0x7f) { std::snprintf(t, 8, "\\x%02x", c); r += t; } else r += (char)c; }
    return r + "\"";
}
// decode [a,b) into instruction text lines; returns false if it does not tile exactly
inline bool decode(const Bytes &f, size_t a, size_t b, std::vector<std::string> &out) {
    size_t pc = a; int last = -1; out.clear();
    while (pc < b) {
        bool allz = true; for (size_t i = pc; i < b; i++) if (f[i]) { allz = false; break; }
        if ((last == 5 || last == 17 || last == 11) && allz) { out.push_back("  pad " + std::to_string(b - pc)); return true; }
        if (pc + 2 > f.size()) return false;
        unsigned op = f[pc] | f[pc + 1] << 8;
        if (op < 5 || op > 221 || !LAYOUT[op]) return false;
        std::string line = std::string("  ") + (NAME[op][0] ? NAME[op] : ("op_" + std::string(op < 100 ? "0" : "") + std::to_string(op)).c_str());
        size_t q = pc + 2;
        for (const char *l = LAYOUT[op]; *l; l++) {
            if (*l == 's') { size_t e = q; while (e < f.size() && f[e]) e++; if (e >= f.size()) return false; line += " " + qstr(f, q, e); q = e + 1; }
            else { int n = *l == 'b' ? 1 : *l == 'w' ? 2 : 4; if (q + n > b) return false; uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)f[q + i] << (8 * i); line += " " + std::to_string(v); q += n; }
        }
        if (q > b) return false;
        out.push_back(line); last = (int)op; pc = q;
    }
    return pc == b;
}
}
struct ScriptStats { int functions = 0, decoded = 0; };

inline std::string script_dump(const Bytes &f, ScriptStats *st = nullptr) {
    using namespace script_detail;
    if (f.size() < 0x24 || std::memcmp(f.data(), "MHCS", 4)) throw std::runtime_error("not an MHCS script");
    uint32_t tab = g32(f, 8); if (tab + 4 > f.size()) throw std::runtime_error("bad table offset");
    uint32_t n = g32(f, tab); if ((uint64_t)tab + 4 + 8ull * n != f.size()) throw std::runtime_error("unexpected table size");
    std::map<uint32_t, std::vector<uint32_t>> byoff;                       // offset -> keys
    for (uint32_t i = 0; i < n; i++) byoff[g32(f, tab + 8 + 8 * i)].push_back(g32(f, tab + 4 + 8 * i));
    std::ostringstream o; o << "#MHCS\n#header " << hexs(f.data(), 0x20) << "\n";
    uint32_t first = byoff.empty() ? tab : byoff.begin()->first;
    if (first < 0x20 || first > tab) throw std::runtime_error("bad function offset");
    o << "#prelude " << hexs(f.data() + 0x20, first - 0x20) << "\n";
    std::vector<uint32_t> offs; for (auto &kv : byoff) offs.push_back(kv.first);
    for (size_t i = 0; i < offs.size(); i++) {
        uint32_t a = offs[i], e = i + 1 < offs.size() ? offs[i + 1] : tab;
        o << "func"; for (uint32_t k : byoff[a]) { char t[16]; std::snprintf(t, 16, " %08x", k); o << t; } o << " @" << a << "\n";
        std::vector<std::string> lines;
        if (st) st->functions++;
        if (e >= a && decode(f, a, e, lines)) { if (st) st->decoded++; for (auto &l : lines) o << l << "\n"; }
        else o << "  raw " << hexs(f.data() + a, e - a) << "\n";
        o << "endfunc\n";
    }
    return o.str();
}

// Assemble back. Without allow_resize, every function must keep its original size (jump targets are absolute file offsets and are NOT adjusted).
inline Bytes script_build(const std::string &text, bool allow_resize = false) {
    using namespace script_detail;
    std::map<std::string, std::pair<unsigned, std::string>> byname;
    for (unsigned op = 5; op < 222; op++) { std::string nm = NAME[op][0] ? NAME[op] : ("op_" + std::string(op < 100 ? "0" : "") + std::to_string(op)); byname[nm] = {op, LAYOUT[op] ? LAYOUT[op] : ""}; }
    std::istringstream in(text); std::string line; Bytes header, prelude; bool have_h = false, have_p = false;
    struct Fn { std::vector<uint32_t> keys; uint32_t oldoff; Bytes code; };
    std::vector<Fn> fns; int ln = 0;
    while (std::getline(in, line)) {
        ln++; if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t s = line.find_first_not_of(" \t"); if (s == std::string::npos) continue; line = line.substr(s);
        auto err = [&](const std::string &m) { return std::runtime_error("line " + std::to_string(ln) + ": " + m); };
        if (line == "#MHCS") continue;
        if (line.compare(0, 8, "#header ") == 0) { header = unhex(line.substr(8)); have_h = header.size() == 0x20; if (!have_h) throw err("header must be 32 bytes"); continue; }
        if (line.compare(0, 9, "#prelude ") == 0 || line == "#prelude") { prelude = unhex(line.size() > 9 ? line.substr(9) : ""); have_p = true; continue; }
        if (line[0] == '#') continue;
        if (line.compare(0, 4, "func") == 0 && (line.size() == 4 || line[4] == ' ')) {
            Fn fn; std::istringstream t(line.substr(4)); std::string w;
            while (t >> w) { if (w[0] == '@') fn.oldoff = (uint32_t)std::stoul(w.substr(1)); else fn.keys.push_back((uint32_t)std::stoul(w, nullptr, 16)); }
            if (fn.keys.empty()) throw err("func needs at least one key");
            fns.push_back(fn); continue;
        }
        if (line == "endfunc") continue;
        if (fns.empty()) throw err("instruction outside func");
        Bytes &c = fns.back().code;
        if (line.compare(0, 4, "raw ") == 0 || line == "raw") { Bytes r = unhex(line.size() > 4 ? line.substr(4) : ""); c.insert(c.end(), r.begin(), r.end()); continue; }
        if (line.compare(0, 4, "pad ") == 0) { c.insert(c.end(), (size_t)std::stoul(line.substr(4)), 0); continue; }
        size_t sp = line.find(' '); std::string nm = line.substr(0, sp); auto it = byname.find(nm);
        if (it == byname.end()) throw err("unknown command " + nm);
        if (it->second.second.empty() && !LAYOUT[it->second.first] ) throw err(nm + " has no known operand layout");
        c.push_back(it->second.first & 0xff); c.push_back(it->second.first >> 8);
        size_t p = sp == std::string::npos ? line.size() : sp;
        for (const char *l = it->second.second.c_str(); *l; l++) {
            while (p < line.size() && line[p] == ' ') p++;
            if (p >= line.size()) throw err(nm + ": missing operand");
            if (*l == 's') {
                if (line[p] != '"') { throw err("string operand must be quoted"); }
                p++;
                while (p < line.size() && line[p] != '"') {
                    if (line[p] == '\\') {
                        p++;
                        if (line[p] == 'x') { c.push_back((uint8_t)std::stoul(line.substr(p + 1, 2), nullptr, 16)); p += 3; }
                        else { c.push_back((uint8_t)line[p++]); }
                    } else {
                        c.push_back((uint8_t)line[p++]);
                    }
                }
                if (p >= line.size()) { throw err("unterminated string"); }
                p++; c.push_back(0);
            } else {
                size_t e = p; while (e < line.size() && line[e] != ' ') e++;
                unsigned long long v = std::stoull(line.substr(p, e - p)); p = e; int n = *l == 'b' ? 1 : *l == 'w' ? 2 : 4;
                if (n < 8 && v >> (8 * n)) throw err(nm + ": operand does not fit " + std::to_string(n) + " byte(s)");
                for (int i = 0; i < n; i++) c.push_back((uint8_t)(v >> (8 * i)));
            }
        }
        while (p < line.size() && line[p] == ' ') p++;
        if (p < line.size()) throw err(nm + ": too many operands");
    }
    if (!have_h || !have_p) throw std::runtime_error("missing #header or #prelude line");
    Bytes out = header; out.insert(out.end(), prelude.begin(), prelude.end());
    std::vector<std::pair<uint32_t, uint32_t>> table;
    for (auto &fn : fns) {
        uint32_t off = (uint32_t)out.size();
        if (!allow_resize && off != fn.oldoff) throw std::runtime_error("function @" + std::to_string(fn.oldoff) + " changed size or position (now @" + std::to_string(off) + "); use --allow-resize (jump targets are not adjusted)");
        for (uint32_t k : fn.keys) table.emplace_back(k, off);
        out.insert(out.end(), fn.code.begin(), fn.code.end());
    }
    std::sort(table.begin(), table.end());
    uint32_t tab = (uint32_t)out.size(); out.resize(tab + 4 + 8 * table.size());
    p32(out, tab, (uint32_t)table.size());
    for (size_t i = 0; i < table.size(); i++) { p32(out, tab + 4 + 8 * i, table[i].first); p32(out, tab + 8 + 8 * i, table[i].second); }
    p32(out, 8, tab);
    return out;
}
} // namespace lib3
#endif
