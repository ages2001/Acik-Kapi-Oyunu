/*
 * rexstr.c - small string / path helpers
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#include <string.h>
#include <ctype.h>
#include "rexstr.h"

int rex_stricmp(const char *a, const char *b)
{
    if (a == NULL) a = "";
    if (b == NULL) b = "";
    for (;;) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        if (ca == 0)  return 0;
        a++; b++;
    }
}

int rex_ends_with(const char *str, const char *suffix)
{
    size_t ls, lf;
    if (str == NULL || suffix == NULL) return 0;
    ls = strlen(str);
    lf = strlen(suffix);
    if (lf > ls) return 0;
    return rex_stricmp(str + (ls - lf), suffix) == 0;
}

const char *rex_basename(const char *path)
{
    const char *p, *last = path;
    if (path == NULL) return "";
    for (p = path; *p; p++) {
        if (*p == '\\' || *p == '/' || *p == ':')
            last = p + 1;
    }
    return last;
}

char *rex_strlcpy(char *dst, const char *src, int dstsz)
{
    int i = 0;
    if (dst == NULL || dstsz <= 0) return dst;
    if (src == NULL) src = "";
    for (; i < dstsz - 1 && src[i]; i++)
        dst[i] = src[i];
    dst[i] = '\0';
    return dst;
}

void rex_dirname(const char *path, char *dst, int dstsz)
{
    const char *base = rex_basename(path);
    int len = (int)(base - path);
    if (len > 0 && (path[len - 1] == '\\' || path[len - 1] == '/'))
        len--;                          /* drop the trailing separator        */
    if (len >= dstsz) len = dstsz - 1;
    if (len < 0) len = 0;
    memcpy(dst, path, (size_t)len);
    dst[len] = '\0';
}

void rex_replace_ext(const char *path, const char *newext, char *dst, int dstsz)
{
    const char *base = rex_basename(path);
    const char *dot  = strrchr(base, '.');
    int len;
    if (dot) len = (int)(dot - path);
    else     len = (int)strlen(path);
    if (len >= dstsz) len = dstsz - 1;
    memcpy(dst, path, (size_t)len);
    dst[len] = '\0';
    if (newext) {
        int rem = dstsz - len;
        rex_strlcpy(dst + len, newext, rem);
    }
}

void rex_path_join(const char *dir, const char *name, char *dst, int dstsz)
{
    int n;
    rex_strlcpy(dst, dir ? dir : "", dstsz);
    n = (int)strlen(dst);
    if (n > 0 && dst[n - 1] != '\\' && dst[n - 1] != '/' && n < dstsz - 1) {
        dst[n++] = '\\';
        dst[n]   = '\0';
    }
    rex_strlcpy(dst + n, name ? name : "", dstsz - n);
}
