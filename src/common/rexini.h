/*
 * rexini.h - minimal self-contained INI reader for .RXP profiles
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Deliberately independent of GetPrivateProfileString so the same parser can
 * run inside the injected core (REXCORE) where calling back into the host
 * profile API during loader-lock would be unsafe.
 */
#ifndef REXINI_H
#define REXINI_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct rex_ini rex_ini;

/* Load an INI file fully into memory. Returns NULL on failure. */
rex_ini    *rex_ini_load(const char *path);
int         rex_ini_count(const rex_ini *ini);                 /* how many entries; 0 without one */

/* Parse an INI image already in memory (NUL-terminated). Takes ownership of
 * a private copy; caller keeps its own buffer. */
rex_ini    *rex_ini_parse(const char *text);

void        rex_ini_free(rex_ini *ini);

/* Case-insensitive lookup. Returns def when section/key is absent. */
const char *rex_ini_get(rex_ini *ini, const char *section,
                        const char *key, const char *def);
long        rex_ini_get_long(rex_ini *ini, const char *section,
                             const char *key, long def);
int         rex_ini_get_bool(rex_ini *ini, const char *section,
                             const char *key, int def);

#ifdef __cplusplus
}
#endif

#endif /* REXINI_H */
