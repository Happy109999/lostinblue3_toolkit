# File formats (all verified against the European ROM, YL3P Rev 0)

## LZ10 / LZ11
Standard Nintendo BIOS compression. Header: byte 0x10 (LZ10) or 0x11 (LZ11), 24-bit decompressed size
(0 => a 32-bit size follows). Every entry named `*.lz` inside an SSAM archive uses it. 6,921 entries
decompress and recompress cleanly with `lib3_lz10_compress` (output is LZ10, 0.03 % smaller overall than the originals).

## SSAM archive  (51 files: `*.dat`)
    'SSAM' | u32 count | count * { u32 off, u32 size, char name[32] }
    data of entry i at  off + 8 + count*40
    first off = 0x1F8; next off = roundup(off + size + 8 + 1, 0x200) - 8   (>= 1 byte padding)
All 51 archives rebuild byte-identically from their parsed contents.

## MSD  (message data: the game's text, `msd.dat` = English, `msd_f/g/i/s.dat` = French/German/Italian/Spanish)
    'MSDA' | u32 version(0x00010000) | u32 count | u32 reserved(0)
    count * { u32 id, u16 kind, u16 pad(0xCCCC), u32 offset }      offsets from start of file, ascending
    messages: UTF-16LE text, 00 00 terminator, then a tail (normally another 00 00)
* 1,180 message files, 76,833 messages (76,823 kind 1, 10 kind 2).
* Only one control character occurs in text: 0x000A (line break).
* kind 2 messages carry a second string (Japanese) in the tail; the tool preserves tails verbatim.
* IDs look like 1600001, 1600002 ... (0x186A01...): scene/event number * 10^? + line.
All 1,180 files survive dump -> edit -> build unchanged.

## NDS ROM
Header at 0x00; ARM9 0x4000 (0xDCFD8 bytes, load 0x02000000, uncompressed); ARM7 load 0x02380000;
36 ARM9 overlays (0-33 load at 0x02120120, 34-35 at 0x0213D5E0); FAT/FNT give 62 named data files.
`tools/patch_rom.py` replaces files and fixes the header size and CRC16.

## NMDP / NTXP wrapper (837 files)
`'NMDP' | u32 0x1000 | 8 zero | u32 1 | u32 type | u32 inner_size | u32 0x30 | 16 zero | inner`.
inner = standard NSBMD (`BMD0`, type 2; type 0 on 17 files) or NSBTX (`BTX0`, type 6). Edit with standard DS model tools.
## Maps (game_main.dat: map00..map20, map51)
`mapNN_MM.chain` = u32 6 | 12 zero | 6*{offset,size} | pieces from 0x40 padded to 16. Slot 0 = NSBMD model, 3 = NSBTA, 4 = NSBMA (all 36 files have a model).
`.nsbtx` = standard texture (separate file). `_height.bin` = u8 width, u8 height, then width*height blocks of 768 bytes (all 36 files).
The meaning of the bytes inside a height block is NOT decoded (smooth data with 0x20 as a flat level; in-block grid shape unresolved).
The code that registers a map with the game has not been found.
## Script files (hich.dat)  -- see VM_SPEC.md
`MHCS` container, 199 files; function table at the offset stored at +8.
