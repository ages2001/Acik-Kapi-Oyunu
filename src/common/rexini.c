/*
 * rexini.c - minimal self-contained INI reader
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Supports: [sections], key=value, ';' and '#' comments, leading/trailing
 * whitespace trimming, and case-insensitive section/key lookup.  No external
 * dependencies beyond the C runtime, so it is identical on NT 3.1 and XP x64.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "rexini.h"

typedef struct rex_pair {
    char *section;
    char *key;
    char *value;
} rex_pair;

struct rex_ini {
    char     *buf;      /* owned copy of the source text, chopped in place    */
    rex_pair *pairs;
    int       count;
    int       cap;
};

static char *rex_dup(const char *s)
{
    size_t n;
    char  *p;
    if (s == NULL) s = "";
    n = strlen(s) + 1;
    p = (char *)malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

static int rex_ci_eq(const char *a, const char *b)
{
    if (a == NULL || b == NULL) return 0;
    while (*a && *b) {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return 0;
        a++; b++;
    }
    return *a == *b;
}

static char *rex_trim(char *s)
{
    char *end;
    while (*s && isspace((unsigned char)*s)) s++;
    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) *--end = '\0';
    return s;
}

static int rex_push(rex_ini *ini, const char *section,
                    const char *key, const char *value)
{
    if (ini->count >= ini->cap) {
        int       ncap = ini->cap ? ini->cap * 2 : 32;
        rex_pair *np   = (rex_pair *)realloc(ini->pairs,
                                             (size_t)ncap * sizeof(rex_pair));
        if (np == NULL) return 0;
        ini->pairs = np;
        ini->cap   = ncap;
    }
    ini->pairs[ini->count].section = rex_dup(section);
    ini->pairs[ini->count].key     = rex_dup(key);
    ini->pairs[ini->count].value   = rex_dup(value);
    ini->count++;
    return 1;
}

rex_ini *rex_ini_parse(const char *text)
{
    rex_ini *ini;
    char    *copy, *line, *next;
    char     cur[128];

    if (text == NULL) return NULL;
    ini = (rex_ini *)calloc(1, sizeof(rex_ini));
    if (ini == NULL) return NULL;

    copy = rex_dup(text);
    if (copy == NULL) { free(ini); return NULL; }
    ini->buf = copy;
    cur[0]   = '\0';

    for (line = copy; line && *line; line = next) {
        char *p;
        /* split into a single logical line */
        next = line;
        while (*next && *next != '\n' && *next != '\r') next++;
        if (*next) { *next = '\0'; next++; while (*next=='\n'||*next=='\r') next++; }

        p = rex_trim(line);
        if (*p == '\0' || *p == ';' || *p == '#')
            continue;

        if (*p == '[') {
            char *end = strchr(p, ']');
            if (end) {
                *end = '\0';
                p = rex_trim(p + 1);
                strncpy(cur, p, sizeof(cur) - 1);
                cur[sizeof(cur) - 1] = '\0';
            }
            continue;
        }

        {
            char *eq = strchr(p, '=');
            if (eq) {
                char *k, *v;
                *eq = '\0';
                k = rex_trim(p);
                v = rex_trim(eq + 1);
                if (*k) rex_push(ini, cur, k, v);
            }
        }
    }
    return ini;
}

rex_ini *rex_ini_load(const char *path)
{
    FILE   *f;
    long    sz;
    char   *buf;
    rex_ini *ini;

    f = fopen(path, "rb");
    if (f == NULL) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    sz = ftell(f);
    if (sz < 0 || sz > (4L * 1024L * 1024L)) { fclose(f); return NULL; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }

    buf = (char *)malloc((size_t)sz + 1);
    if (buf == NULL) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) { free(buf); fclose(f); return NULL; }
    buf[sz] = '\0';
    fclose(f);

    ini = rex_ini_parse(buf);
    free(buf);
    return ini;
}

int rex_ini_count(const rex_ini *ini) { return ini ? ini->count : 0; }

void rex_ini_free(rex_ini *ini)
{
    int i;
    if (ini == NULL) return;
    for (i = 0; i < ini->count; i++) {
        free(ini->pairs[i].section);
        free(ini->pairs[i].key);
        free(ini->pairs[i].value);
    }
    free(ini->pairs);
    free(ini->buf);
    free(ini);
}

const char *rex_ini_get(rex_ini *ini, const char *section,
                        const char *key, const char *def)
{
    int i;
    if (ini == NULL) return def;
    for (i = 0; i < ini->count; i++) {
        if (rex_ci_eq(ini->pairs[i].section, section) &&
            rex_ci_eq(ini->pairs[i].key, key))
            return ini->pairs[i].value;
    }
    return def;
}

long rex_ini_get_long(rex_ini *ini, const char *section,
                      const char *key, long def)
{
    const char *v = rex_ini_get(ini, section, key, NULL);
    if (v == NULL || *v == '\0') return def;
    if ((v[0] == '0') && (v[1] == 'x' || v[1] == 'X'))
        return strtol(v + 2, NULL, 16);
    return strtol(v, NULL, 10);
}

int rex_ini_get_bool(rex_ini *ini, const char *section,
                     const char *key, int def)
{
    const char *v = rex_ini_get(ini, section, key, NULL);
    if (v == NULL || *v == '\0') return def;
    if (rex_ci_eq(v, "1") || rex_ci_eq(v, "yes") ||
        rex_ci_eq(v, "true") || rex_ci_eq(v, "on"))
        return 1;
    return 0;
}
