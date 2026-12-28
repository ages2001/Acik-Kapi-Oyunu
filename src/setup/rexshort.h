/*
 * rexshort.h - shortcut creation across shell personalities
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   Explorer shell (NT4 / Win9x / 2000 / XP):  real .lnk files via IShellLink.
 *   Program Manager (Win32s / NT 3.1 / 3.5x) :  group + items via DDE to PROGMAN.
 */
#ifndef REXSHORT_H
#define REXSHORT_H
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Create an Explorer .lnk. iconpath may be NULL (uses target's own icon). */
int  rex_desktop_dir(char *out, int cb);
int  rex_programs_dir(char *out, int cb);      /* Start menu, Programs */
int  rex_make_lnk(const char *lnkpath, const char *target, const char *args,
                  const char *workdir, const char *iconpath, int iconindex,
                  const char *description);

/* Program Manager group (DDE). Call rex_progman_group() once, then
 * rex_progman_additem() per item, then rex_progman_end(). */
int  rex_progman_begin(const char *group);
extern int rex_progman_slot;     /* the place of the next item in the group (0, 1, 2 ...), -1: Program Manager chooses */
int  rex_progman_additem(const char *cmdline, const char *name,
                         const char *iconpath, int iconindex);
int  rex_progman_delgroup(const char *group);
void rex_progman_end(void);

#ifdef __cplusplus
}
#endif
#endif /* REXSHORT_H */
