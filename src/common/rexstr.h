/*
 * rexstr.h - small string / path helpers (8.3-aware)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef REXSTR_H
#define REXSTR_H

#ifdef __cplusplus
extern "C" {
#endif

/* Case-insensitive compare (ASCII). */
int   rex_stricmp(const char *a, const char *b);

/* Does 'str' end with 'suffix' (case-insensitive)? */
int   rex_ends_with(const char *str, const char *suffix);

/* Pointer to the final path component ("C:\\A\\B.EXE" -> "B.EXE"). */
const char *rex_basename(const char *path);

/* Copy the directory part (without trailing slash) into dst. */
void  rex_dirname(const char *path, char *dst, int dstsz);

/* Replace or append an extension. "APP.EXE" + ".RXP" -> "APP.RXP". */
void  rex_replace_ext(const char *path, const char *newext, char *dst, int dstsz);

/* Join "dir" + "name" with a single backslash into dst. */
void  rex_path_join(const char *dir, const char *name, char *dst, int dstsz);

/* Bounded copy that always NUL-terminates. Returns dst. */
char *rex_strlcpy(char *dst, const char *src, int dstsz);

#ifdef __cplusplus
}
#endif

#endif /* REXSTR_H */
