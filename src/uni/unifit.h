/*
 * unifit.h - REXUNI: text that is shown, in the code page of Windows 9x
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Menus, windows and lists of Windows 9x hold ANSI text.  A character the code
 * page does not have comes out as "?" or "_" (measured on Windows 95: the
 * three items at the right end of Notepad++'s menu bar, a fullwidth plus, a
 * triangle and a cross).  rexu_fit() gives one that looks like it.  Only for
 * text on the screen - never for file names, whose characters name a file.
 * (rexuni10.c)
 */
#ifndef UNIFIT_H
#define UNIFIT_H
WCHAR rexu_fit(WCHAR c);                                 /* c itself when the code page has it */
int rexu_fit_a(LPCWSTR w, int n, char *a, int cb);       /* as WideCharToMultiByte(CP_ACP, 0, w, n, a, cb) */
#endif
