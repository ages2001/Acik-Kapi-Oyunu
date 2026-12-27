/*
 * dptest.c - RetroExtender probe: replacing a dialog's procedure
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DPTEST output-file [s]
 *
 * Creates a modeless dialog from a classic template in memory, replaces its
 * dialog procedure with SetWindowLongW(DWL_DLGPROC) - what NSIS plug-ins
 * (InstallOptions, nsDialogs) do to the installer's main window - and sends
 * the dialog a message.  Written down: what SetWindowLong returned, which
 * procedure saw the message, and whether the old one can still be called
 * with CallWindowProc.  With "s" CreateDialogIndirectParamW comes from
 * REXSHIM.DLL in the probe's folder.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static int seen_old, seen_new;
static LONG oldproc;

static BOOL CALLBACK first(HWND h, UINT m, WPARAM w, LPARAM l)
{
    (void)h; (void)w; (void)l;
    if (m == WM_USER + 8) { seen_old++; return TRUE; }
    return FALSE;
}
static BOOL CALLBACK second(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_USER + 8) seen_new++;
    return (BOOL)CallWindowProcW((WNDPROC)oldproc, h, m, w, l);
}
int main(int argc, char **argv)
{
    static WORD t[64]; DLGTEMPLATE *d = (DLGTEMPLATE *)t; HWND h; HMODULE dll = NULL; char *p;
    typedef HWND (WINAPI *P)(HINSTANCE, LPCDLGTEMPLATEW, HWND, DLGPROC, LPARAM);
    P create;
    if (argc < 2 || (out = fopen(argv[1], "w")) == NULL) return 2;
    if (argc > 2 && argv[2][0] == 's') {
        char m[MAX_PATH];
        GetModuleFileNameA(NULL, m, sizeof m); p = strrchr(m, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        dll = LoadLibraryA(m);
    }
    create = dll ? (P)GetProcAddress(dll, "CreateDialogIndirectParamW") : NULL;
    if (!create) create = (P)GetProcAddress(GetModuleHandleA("USER32.DLL"), "CreateDialogIndirectParamW");
    fprintf(out, "DPTEST version %08lx %s\n", GetVersion(), dll ? "REXSHIM loaded" : "host USER32");
    memset(t, 0, sizeof t);
    d->style = WS_POPUP | WS_CAPTION; d->cx = 100; d->cy = 50;        /* no menu, class, title: three zero words follow */
    h = create(GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)d, NULL, (DLGPROC)first, 0);
    fprintf(out, "dialog %08lx err=%lu\n", (DWORD)h, h ? 0 : GetLastError());
    if (h) {
        LONG cur = GetWindowLongW(h, DWL_DLGPROC);
        fprintf(out, "DWL_DLGPROC is %s the procedure given (%08lx)\n", cur == (LONG)first ? "" : "not", cur);
        SendMessageW(h, WM_USER + 8, 0, 0);
        fprintf(out, "before: first saw %d\n", seen_old);
        seen_old = 0;
        SetLastError(0);
        oldproc = SetWindowLongW(h, DWL_DLGPROC, (LONG)second);
        fprintf(out, "SetWindowLongW(DWL_DLGPROC) returned %08lx err=%lu, now %08lx (second is %08lx)\n", oldproc, GetLastError(),
                GetWindowLongW(h, DWL_DLGPROC), (LONG)second);
        SendMessageW(h, WM_USER + 8, 0, 0);
        fprintf(out, "after: second saw %d, first saw %d (1 and 1 expected)\n", seen_new, seen_old);
        DestroyWindow(h);
    }
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
