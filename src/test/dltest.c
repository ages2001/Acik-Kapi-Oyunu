/*
 * dltest.c - RetroExtender probe: what a program's dialog becomes
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * DLTEST output-file program.exe dialog-id [s]
 *
 * Loads the dialog template <dialog-id> from <program.exe> (as a data file),
 * creates it modeless - with "s" through REXSHIM.DLL in the probe's folder
 * (CreateDialogIndirectParamW, as a program bound to REXSHIM gets it),
 * otherwise through USER32 - and lists the child windows that were created:
 * id, class, style, rectangle and text.  The dialog procedure logs
 * WM_INITDIALOG.  Shows which controls of a template the system leaves out.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

typedef HWND (WINAPI *P_CDIP)(HINSTANCE, LPCDLGTEMPLATEW, HWND, DLGPROC, LPARAM);
static FILE *g_out;

static INT_PTR CALLBACK dproc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    (void)w; (void)l;
    if (m == WM_INITDIALOG) { fprintf(g_out, "WM_INITDIALOG hwnd=%p first child=%p\n", (void *)h, (void *)GetWindow(h, GW_CHILD)); return TRUE; }
    return FALSE;
}

int main(int argc, char **argv)
{
    HMODULE mod, shim = NULL; HWND par = NULL; HRSRC r; HGLOBAL g; const void *t; P_CDIP cd; HWND d, c; int id;
    if (argc < 4 || (g_out = fopen(argv[1], "w")) == NULL) return 2;
    fprintf(g_out, "DLTEST version %08lx %s #%s\n", GetVersion(), argv[2], argv[3]);
    mod = LoadLibraryExA(argv[2], NULL, LOAD_LIBRARY_AS_DATAFILE);
    if (!mod) { fprintf(g_out, "cannot load %s: %lu\n", argv[2], GetLastError()); fclose(g_out); return 1; }
    id = atoi(argv[3]);
    r = FindResourceA(mod, MAKEINTRESOURCEA(id), (LPCSTR)RT_DIALOG);
    g = r ? LoadResource(mod, r) : NULL;
    t = g ? LockResource(g) : NULL;
    if (!t) { fprintf(g_out, "no dialog %d: %lu\n", id, GetLastError()); fclose(g_out); return 1; }
    fprintf(g_out, "template %s, %lu bytes\n", ((const WORD *)t)[1] == 0xFFFF ? "DIALOGEX" : "DIALOG", SizeofResource(mod, r));
    if (argc > 4 && argv[4][0] == 's') {
        char m[MAX_PATH], *p;
        GetModuleFileNameA(NULL, m, sizeof m); p = strrchr(m, '\\'); if (p) lstrcpyA(p + 1, "REXSHIM.DLL");
        shim = LoadLibraryA(m);
        fprintf(g_out, "REXSHIM %s\n", shim ? "loaded" : "not loaded");
    }
    cd = (P_CDIP)GetProcAddress(shim ? shim : GetModuleHandleA("USER32.DLL"), "CreateDialogIndirectParamW");
    {   /* a child dialog (a property page) needs a parent */
        const BYTE *b = (const BYTE *)t; DWORD st = ((const WORD *)t)[1] == 0xFFFF ? *(const DWORD *)(b + 12) : *(const DWORD *)b;
        if (st & WS_CHILD) par = CreateWindowA("STATIC", "parent", WS_OVERLAPPEDWINDOW, 0, 0, 600, 450, NULL, NULL, GetModuleHandleA(NULL), NULL);
        fprintf(g_out, "dialog style %08lx%s\n", (unsigned long)st, par ? ", made a parent" : "");
    }
    SetLastError(0);
    d = cd(GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)t, par, dproc, 0);
    fprintf(g_out, "dialog hwnd=%p err=%lu\n", (void *)d, GetLastError());
    for (c = d ? GetWindow(d, GW_CHILD) : NULL; c; c = GetWindow(c, GW_HWNDNEXT)) {
        char cls[64], txt[64]; RECT rc;
        GetClassNameA(c, cls, sizeof cls); GetWindowTextA(c, txt, sizeof txt); GetWindowRect(c, &rc);
        fprintf(g_out, "  id=0x%x class=%s style=%08lx rect=%ld,%ld,%ld,%ld text=\"%s\"\n", GetDlgCtrlID(c), cls,
                (unsigned long)GetWindowLongA(c, GWL_STYLE), rc.left, rc.top, rc.right, rc.bottom, txt);
    }
    if (d) DestroyWindow(d);
    if (par) DestroyWindow(par);
    fclose(g_out);
    return 0;
}
