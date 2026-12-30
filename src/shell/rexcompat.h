/*
 * rexcompat.h - shared compatibility-dialog IDs and load/save logic
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Used by both REXCFG.EXE (standalone editor) and REXPROP.DLL (shell property
 * sheet) so the compatibility UI and its profile I/O are defined once.
 */
#ifndef REXCOMPAT_H
#define REXCOMPAT_H

/* dialog + control ids (shared by the .rc templates) */
#define IDD_CFG        100
#define IDD_GLOBAL     101
#define IDC_AUTOREDIR  1001
#define IDC_FORCECORE  1002
#define IDC_SINGLECPU  1003
#define IDC_NODEP      1004
#define IDC_HIDPI      1005
#define IDC_WINSXS     1006
#define IDC_SPOOF      1010
#define IDC_PATH       1011
#define IDC_GLOBAL     1012
#define IDC_GMODE      1013
#define IDC_GNOTE      1014
#define IDC_NETWORK    1015
#define IDC_DRIVER     1016       /* REXCFG only: the program's own device driver, Windows NT 3.1 (rexdrvr.h) */
#define IDC_DRVNOTE    1017
#define IDC_X64        1018       /* what a set-up is told that asks for a 64-bit Windows (shimapi530.c) */
#define IDI_APP        1

#ifndef RC_INVOKED
#include <windows.h>

/* Populate the dialog controls from the profile at 'profile'. */
void rex_compat_load(HWND dlg, const char *profile);
/* Write the dialog controls back to 'profile' (every other line of the
 * profile is kept).  Returns 1 on success. */
int  rex_compat_save(HWND dlg, const char *profile);
int  rex_compat_setmode(const char *profile, const char *mode);   /* no dialog; profile NULL = system-wide */
/* The system-wide default mode: modal dialog (IDD_GLOBAL in the caller's
 * resources).  Returns 1 when a new default was stored. */
int  rex_compat_global(HINSTANCE inst, HWND owner);
#endif

#endif /* REXCOMPAT_H */
