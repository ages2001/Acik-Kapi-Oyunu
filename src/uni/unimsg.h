/*
 * unimsg.h - REXUNI: what the window part's files share (rexuni5, 8, 9)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#ifndef UNIMSG_H
#define UNIMSG_H

#include <windows.h>

/* text converted for one call: in b, or on the heap when it is longer */
typedef struct { char *heap; char b[260]; } UBUFA;
typedef struct { WCHAR *heap; WCHAR b[260]; } UBUFW;
char  *rexu8_a(UBUFA *o, LPCWSTR w, int n);             /* n: characters, -1 = up to the NUL; NULL stays NULL */
WCHAR *rexu8_w(UBUFW *o, LPCSTR a, int n);
void   rexu8_fa(UBUFA *o);
void   rexu8_fw(UBUFW *o);

/* how a converted message goes on: SendMessage, CallWindowProc, the program's procedure ... */
typedef LRESULT (*UCALL)(void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp);
LRESULT rexu8_a2w(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp);      /* ANSI in, call wants UTF-16 */
LRESULT rexu8_w2a(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp);      /* UTF-16 in, call wants ANSI */
WNDPROC rexu8_tosys(WNDPROC p);
WNDPROC rexu8_toapp(WNDPROC p);

/* rexuni5.c: the common controls' messages and notifications; dialog procedures */
int rexu5_ctl(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *res);      /* a W message to a 4.00 control */
int rexu5_notify(UCALL call, void *ctx, HWND h, WPARAM wp, LPARAM lp, LRESULT *res);           /* an A notification to a W procedure */
DLGPROC *rexu5_dlgproc(HWND h);                         /* where the dialog's procedure is kept, or NULL */

/* rexuni9.c: the common dialogs */
int rexu9_cdmsg(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *res);    /* FINDMSGSTRING ... to the owner */
int rexu9_cdm(UCALL call, void *ctx, HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *res);      /* CDM_GETFILEPATH ... to the dialog */

#endif
