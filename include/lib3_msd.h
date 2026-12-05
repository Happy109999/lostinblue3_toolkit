/* Lost in Blue 3 - .msd message-data files (the game's text, one file per scene/map/event).
 *
 * Layout (little endian):
 *   0x00  'MSDA'
 *   0x04  u32 version   (always 0x00010000)
 *   0x08  u32 count
 *   0x0C  u32 reserved  (0)
 *   0x10  count * { u32 id; u16 kind; u16 pad(0xCCCC); u32 offset; }   (offset from file start)
 *   ....  messages: UTF-16LE text, u16 0 terminator, then a tail (normally another u16 0).
 *         The only control character used in text is 0x000A (line break).
 *   kind 1 = normal message (76,823 of them), kind 2 = message with a second (Japanese) string in its tail. */
#ifndef LIB3_MSD_H
#define LIB3_MSD_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t  id;
    uint16_t  kind, pad;
    uint16_t *text;      /* UTF-16LE code units, NOT including the terminator (malloc'd) */
    size_t    text_len;  /* in code units */
    uint8_t  *tail;      /* bytes after the text terminator (malloc'd); default {0,0} */
    size_t    tail_len;
} lib3_msd_msg;

typedef struct {
    uint32_t      version, reserved;
    lib3_msd_msg *msgs;
    uint32_t      count;
    uint8_t      *pre;      /* bytes between the table and the first message (normally none) */
    size_t        pre_len;
} lib3_msd;

int      lib3_msd_parse(const uint8_t *buf, size_t len, lib3_msd *out); /* 0 = ok */
uint8_t *lib3_msd_build(const lib3_msd *m, size_t *out_len);
void     lib3_msd_free(lib3_msd *m);

/* Human-editable text form:  "#MSD ..." header, then  id<TAB>kind<TAB>escaped text[<TAB>tailhex] per line.
 * Escapes: \n \t \r \\ \uXXXX.  Text is UTF-8 in the file. */
int      lib3_msd_dump_text(const lib3_msd *m, FILE *f);
int      lib3_msd_parse_text(const char *txt, size_t len, lib3_msd *out); /* 0 = ok, else line number */

#ifdef __cplusplus
}
#endif
#endif
