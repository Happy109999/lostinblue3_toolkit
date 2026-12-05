/* Small portability shims so the C sources build with gcc on Linux/macOS and with MinGW-w64 (and MSVC, untested) on Windows. */
#ifndef LIB3_COMPAT_H
#define LIB3_COMPAT_H
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define LIB3_MKDIR(p) _mkdir(p)
#else
#define LIB3_MKDIR(p) mkdir((p), 0777)
#endif
/* strndup is POSIX, not in MSVC / some MinGW versions */
static inline char *lib3_strndup(const char *s, size_t n)
{
    char *r = (char *)malloc(n + 1);
    if (!r) return NULL;
    memcpy(r, s, n); r[n] = 0;
    return r;
}
#endif
