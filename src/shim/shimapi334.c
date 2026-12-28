/*
 * shimapi334.c - RetroExtender shim, batch 334: what Windows' own programs of 2000 and XP ask for
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 *   GetSiteSidFromToken      (ADVAPI32) the site a restricted token was made for.  Tokens have been restricted since
 *                            Windows 2000; before that no token belongs to a site, and the answer is NULL, as it is on
 *                            2000 for every ordinary program
 *   VDMEnumTaskWOWEx         (VDMDBG) the 16-bit programs of an NTVDM with their names: the list is Windows NT's own
 *                            (VDMEnumTaskWOW), the names are read from the module's header in NTVDM's memory
 *   VDMTerminateTaskWOW      ends one of them; there is no way in from outside before NT 4.0: refused, said so
 *   RunFileDlg               (SHELL32, number 61) the shell's "Run" box: "New Task" of the Task Manager
 *   _chkstk                  (NTDLL) the stack's probe
 *
 * Task Manager of Windows 2000 did not start on NT 3.1 without them (seen: "The procedure entry point
 * GetSiteSidFromToken could not be located").
 */
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string.h>
#include <wchar.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"
#ifndef REXAPI
#define REXAPI
#endif

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

REXAPI PSID WINAPI rex_GetSiteSidFromToken(HANDLE tok)
{
    typedef PSID (WINAPI *P)(HANDLE); P f = (P)rexl_proc("ADVAPI32.DLL", "GetSiteSidFromToken");
    if (f) return f(tok);
    SetLastError(ERROR_SUCCESS); return NULL;
}

/* ---- NTVDM ---------------------------------------------------------------------------------------- */
typedef BOOL (WINAPI *EN334)(DWORD, WORD, WORD, LPARAM); typedef BOOL (WINAPI *EX334)(DWORD, WORD, WORD, LPSTR, LPSTR, LPARAM);
typedef struct { EX334 fn; LPARAM l; HANDLE p; FARPROC ptr; } W334;
/* a module's header: at 0Ah the near address of its OFSTRUCT (the file's name at 8), at 26h that of its table of names, whose
 * first is the module's own (a length, then the letters) */
static void names334(const W334 *w, WORD mod, char *name, char *file)
{
    typedef DWORD (WINAPI *P)(HANDLE, HANDLE, WORD, DWORD, BOOL); BYTE b[128]; DWORD base; SIZE_T n; WORD of, na; int i;
    name[0] = file[0] = 0;
    if (!w->p || !w->ptr || !(base = ((P)w->ptr)(w->p, NULL, mod, 0, TRUE)) || !ReadProcessMemory(w->p, (LPCVOID)(ULONG_PTR)base, b, 64, &n) || n != 64 || b[0] != 'N' || b[1] != 'E') return;
    of = *(WORD *)(b + 0x0A); na = *(WORD *)(b + 0x26);
    if (ReadProcessMemory(w->p, (LPCVOID)(ULONG_PTR)(base + na), b, 64, &n) && n == 64 && b[0] < 60) { for (i = 0; i < b[0]; i++) name[i] = (char)b[1 + i]; name[i] = 0; }
    if (ReadProcessMemory(w->p, (LPCVOID)(ULONG_PTR)(base + of), b, 128, &n) && n == 128 && b[0] > 8 && b[0] < 127) { for (i = 0; i < b[0] - 7 && b[8 + i]; i++) file[i] = (char)b[8 + i]; file[i] = 0; }
}
static BOOL WINAPI each334(DWORD tid, WORD mod, WORD task, LPARAM l)
{
    const W334 *w = (const W334 *)l; char name[64], file[128];
    names334(w, mod, name, file);
    return w->fn(tid, mod, task, name, file, w->l);
}
REXAPI INT WINAPI rex_VDMEnumTaskWOWEx(DWORD pid, EX334 fn, LPARAM l)
{
    typedef INT (WINAPI *PX)(DWORD, EX334, LPARAM); typedef INT (WINAPI *PE)(DWORD, EN334, LPARAM); PX x = (PX)rexl_proc("VDMDBG.DLL", "VDMEnumTaskWOWEx"); PE e; W334 w; INT r; DWORD err;
    if (x) return x(pid, fn, l);
    e = (PE)rexl_proc("VDMDBG.DLL", "VDMEnumTaskWOW");
    if (!e || !fn) { SetLastError(e ? ERROR_INVALID_PARAMETER : ERROR_CALL_NOT_IMPLEMENTED); return 0; }
    w.fn = fn; w.l = l; w.ptr = rexl_proc("VDMDBG.DLL", "VDMGetPointer"); w.p = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    r = e(pid, each334, (LPARAM)&w); err = GetLastError();
    if (w.p) CloseHandle(w.p);
    SetLastError(err); return r;
}
REXAPI BOOL WINAPI rex_VDMTerminateTaskWOW(DWORD pid, WORD task)
{
    typedef BOOL (WINAPI *P)(DWORD, WORD); P f = (P)rexl_proc("VDMDBG.DLL", "VDMTerminateTaskWOW");
    if (f) return f(pid, task);
    rexsh_trace("a 16-bit program cannot be ended from outside on this system", NULL, pid, task);
    SetLastError(ERROR_CALL_NOT_IMPLEMENTED); return FALSE;
}

/* ---- the "Run" box --------------------------------------------------------------------------------- */
#define RUN_NOBROWSE 1
#define RUN_NODEFAULT 2
#define ID_WHAT 101
#define ID_OPEN 102
#define ID_BROWSE 103
#define ID_PIC 104
#define RFN_VALIDATE334 ((UINT)-510)
typedef struct { NMHDR hdr; LPCWSTR file, dir; int show; } NMRUN334;
typedef struct { HWND own; HICON ico; LPCWSTR dir, title, text; UINT fl; } RUN334;
static const char K_MRU[] = "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU";
BOOL WINAPI rex_ShellExecuteExW(LPSHELLEXECUTEINFOW e);
INT_PTR WINAPI rex_DialogBoxIndirectParamW(HINSTANCE hi, LPCDLGTEMPLATEW t, HWND par, DLGPROC p, LPARAM l);
BOOL WINAPI rex_GetOpenFileNameW(LPOPENFILENAMEW o);

/* the lines used last: values a to z, their order in MRUList, each with "\1" at its end (as Windows keeps them) */
static void mru334(HWND cb, const WCHAR *neu)
{
    HKEY k; DWORD d, n, t; char ord[28], o2[28], v = 0; WCHAR s[MAX_PATH + 2], nm[2]; int i, j, m;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, K_MRU, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &k, &d) != ERROR_SUCCESS) return;
    n = sizeof ord - 1; if (RegQueryValueExA(k, "MRUList", NULL, &t, (BYTE *)ord, &n) != ERROR_SUCCESS || t != REG_SZ) n = 0;
    ord[n] = 0; m = lstrlenA(ord); nm[1] = 0;
    for (i = j = 0; i < m; i++) {
        int L; if (ord[i] < 'a' || ord[i] > 'z') continue;
        nm[0] = (WCHAR)ord[i]; n = MAX_PATH * sizeof(WCHAR);
        if (RegQueryValueExW(k, nm, NULL, &t, (BYTE *)s, &n) != ERROR_SUCCESS || t != REG_SZ) continue;
        s[n / sizeof(WCHAR)] = 0; L = lstrlenW(s); if (L > 2 && s[L - 2] == '\\' && s[L - 1] == '1') s[L - 2] = 0;
        if (!neu) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)s);
        else if (!lstrcmpiW(s, neu)) { v = ord[i]; continue; }
        o2[j++] = ord[i];
    }
    if (neu && lstrlenW(neu) < MAX_PATH - 2) {
        if (!v) { if (j == 26) v = o2[--j]; else for (v = 'a'; v < 'z' && memchr(o2, v, (size_t)j); v++) ; }
        lstrcpyW(s, neu); lstrcatW(s, L"\\1"); nm[0] = (WCHAR)v;
        RegSetValueExW(k, nm, 0, REG_SZ, (const BYTE *)s, (DWORD)(lstrlenW(s) + 1) * sizeof(WCHAR));
        ord[0] = v; memcpy(ord + 1, o2, (size_t)j); ord[j + 1] = 0; RegSetValueExA(k, "MRUList", 0, REG_SZ, (const BYTE *)ord, (DWORD)j + 2);
    }
    RegCloseKey(k);
}
/* the line as a program and its arguments: the whole when it is a file, else up to the blank (or the closing quotation mark) */
static int start334(HWND h, const RUN334 *r, const WCHAR *line)
{
    WCHAR x[MAX_PATH * 2], m[MAX_PATH * 2 + 200], *a = x, *e; SHELLEXECUTEINFOW s; NMRUN334 n; LRESULT q;
    x[0] = 0; if (!ExpandEnvironmentStringsW(line, x, MAX_PATH * 2 - 1) || !x[0]) lstrcpyW(x, line);
    while (*a == ' ' || *a == '\t') a++;
    if (*a == '"') { e = ++a; while (*e && *e != '"') e++; if (*e) *e++ = 0; while (*e == ' ') e++; }
    else if (GetFileAttributesW(a) != 0xFFFFFFFFUL) e = a + lstrlenW(a);
    else { e = a; while (*e && *e != ' ') e++; if (*e) *e++ = 0; while (*e == ' ') e++; }
    memset(&n, 0, sizeof n); n.hdr.hwndFrom = h; n.hdr.code = RFN_VALIDATE334; n.file = a; n.dir = r->dir; n.show = SW_SHOWNORMAL;
    q = r->own ? SendMessageW(r->own, WM_NOTIFY, 0, (LPARAM)&n) : 0;                /* the owner may want to do it (1), or have it typed again (2) */
    if (q == 1) return 1;
    if (q == 2) return 0;
    memset(&s, 0, sizeof s); s.cbSize = sizeof s; s.hwnd = h; s.fMask = 0x400 /* SEE_MASK_FLAG_NO_UI */; s.lpFile = a; s.lpParameters = *e ? e : NULL; s.lpDirectory = r->dir; s.nShow = SW_SHOWNORMAL;
    if (rex_ShellExecuteExW(&s)) return 1;
    lstrcpyW(m, L"Windows cannot find '"); lstrcatW(m, a); lstrcatW(m, L"'. Make sure you typed the name correctly, and then try again."); MessageBoxW(h, m, a, MB_OK | MB_ICONSTOP);
    return 0;
}
static INT_PTR CALLBACK run334(HWND h, UINT m, WPARAM w, LPARAM l)
{
    RUN334 *r = (RUN334 *)GetPropA(h, "RexRun"); WCHAR t[MAX_PATH + 3]; HWND c; OPENFILENAMEW o; int i;
    switch (m) {
    case WM_INITDIALOG:
        r = (RUN334 *)l; SetPropA(h, "RexRun", (HANDLE)r); c = GetDlgItem(h, ID_OPEN);
        if (r->title) SetWindowTextW(h, r->title);
        if (r->text) SetDlgItemTextW(h, ID_WHAT, r->text);
        if (r->ico) SendDlgItemMessageA(h, ID_PIC, STM_SETICON, (WPARAM)r->ico, 0);
        SendMessageA(c, CB_LIMITTEXT, MAX_PATH - 1, 0); mru334(c, NULL);
        if (!(r->fl & RUN_NODEFAULT)) SendMessageA(c, CB_SETCURSEL, 0, 0);
        EnableWindow(GetDlgItem(h, IDOK), GetWindowTextLengthA(c) > 0);
        if (r->fl & RUN_NOBROWSE) ShowWindow(GetDlgItem(h, ID_BROWSE), SW_HIDE);
        SetFocus(c); SendMessageA(c, CB_SETEDITSEL, 0, MAKELPARAM(0, -1));
        return FALSE;
    case WM_COMMAND:
        c = GetDlgItem(h, ID_OPEN);
        switch (LOWORD(w)) {
        case ID_OPEN:
            if (HIWORD(w) == CBN_EDITCHANGE) EnableWindow(GetDlgItem(h, IDOK), GetWindowTextLengthA(c) > 0);
            else if (HIWORD(w) == CBN_SELCHANGE) EnableWindow(GetDlgItem(h, IDOK), TRUE);
            return TRUE;
        case ID_BROWSE:
            memset(&o, 0, sizeof o); t[0] = 0; o.lStructSize = 76; o.hwndOwner = h; o.lpstrFile = t; o.nMaxFile = MAX_PATH - 2; o.lpstrInitialDir = r->dir; o.lpstrTitle = L"Browse";
            o.lpstrFilter = L"Programs\0*.exe;*.com;*.bat;*.cmd;*.pif\0All Files\0*.*\0"; o.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | 0x00080000UL /* OFN_EXPLORER */;
            if (rex_GetOpenFileNameW(&o)) {
                for (i = 0; t[i] && t[i] != ' '; i++) ;
                if (t[i]) { memmove(t + 1, t, (size_t)(lstrlenW(t) + 1) * sizeof(WCHAR)); t[0] = '"'; lstrcatW(t, L"\""); }
                SetWindowTextW(c, t); EnableWindow(GetDlgItem(h, IDOK), TRUE); SetFocus(c);
            }
            return TRUE;
        case IDOK:
            t[0] = 0; GetWindowTextW(c, t, MAX_PATH); t[MAX_PATH] = 0;
            if (t[0] && start334(h, r, t)) { mru334(NULL, t); EndDialog(h, 1); }
            else { SetFocus(c); SendMessageA(c, CB_SETEDITSEL, 0, MAKELPARAM(0, -1)); }
            return TRUE;
        case IDCANCEL: EndDialog(h, 0); return TRUE;
        }
        break;
    case WM_NCDESTROY: RemovePropA(h, "RexRun"); break;
    }
    return FALSE;
}
static WORD *ws334(WORD *p, const char *s) { do *p++ = (WORD)(BYTE)*s; while (*s++); return p; }
static WORD *ctl334(WORD *p, DLGTEMPLATE *t, DWORD style, int x, int y, int cx, int cy, int id, WORD cls, const char *text)
{
    DLGITEMTEMPLATE i;
    p = (WORD *)(((ULONG_PTR)p + 3) & ~(ULONG_PTR)3);
    i.style = style | WS_CHILD | WS_VISIBLE; i.dwExtendedStyle = 0; i.x = (short)x; i.y = (short)y; i.cx = (short)cx; i.cy = (short)cy; i.id = (WORD)id;
    memcpy(p, &i, sizeof i); p = (WORD *)((BYTE *)p + 18);
    *p++ = 0xFFFF; *p++ = cls; p = ws334(p, text); *p++ = 0; t->cdit++;
    return p;
}
REXAPI void WINAPI rex_RunFileDlg(HWND own, HICON ico, LPCWSTR dir, LPCWSTR title, LPCWSTR text, UINT fl)
{
    typedef void (WINAPI *P)(HWND, HICON, LPCWSTR, LPCWSTR, LPCWSTR, UINT); DWORD tb[256], v = GetVersion(); DLGTEMPLATE *t = (DLGTEMPLATE *)tb; WORD *q; RUN334 r; HMODULE m; P f;
    if ((v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4) {                             /* (the number is this function's since Windows 95; NT 3.x has another one there) */
        m = LoadLibraryA("SHELL32.DLL"); f = m ? (P)GetProcAddress(m, (LPCSTR)61) : NULL; if (f) { f(own, ico, dir, title, text, fl); return; }
    }
    r.own = own; r.ico = ico ? ico : LoadIconA(NULL, (LPCSTR)IDI_APPLICATION); r.dir = dir; r.title = title; r.text = text; r.fl = fl;
    memset(tb, 0, sizeof tb); t->style = WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME | DS_SETFONT | WS_VISIBLE; t->cx = 227; t->cy = 95;
    q = (WORD *)((BYTE *)t + 18); *q++ = 0; *q++ = 0; q = ws334(q, "Run"); *q++ = 8; q = ws334(q, (v & 0x80000000UL) || LOBYTE(LOWORD(v)) >= 4 ? "MS Shell Dlg" : "MS Sans Serif");
    q = ctl334(q, t, SS_ICON, 7, 11, 18, 20, ID_PIC, 0x82, "");
    q = ctl334(q, t, SS_LEFT | SS_NOPREFIX, 36, 11, 182, 18, ID_WHAT, 0x82, "Type the name of a program, folder, document, or Internet resource, and Windows will open it for you.");
    q = ctl334(q, t, SS_LEFT, 7, 39, 26, 10, -1, 0x82, "&Open:");
    q = ctl334(q, t, CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL | WS_TABSTOP, 36, 37, 183, 100, ID_OPEN, 0x85, "");
    q = ctl334(q, t, BS_DEFPUSHBUTTON | WS_TABSTOP, 62, 63, 50, 14, IDOK, 0x80, "OK"); q = ctl334(q, t, BS_PUSHBUTTON | WS_TABSTOP, 116, 63, 50, 14, IDCANCEL, 0x80, "Cancel");
    ctl334(q, t, BS_PUSHBUTTON | WS_TABSTOP, 170, 63, 50, 14, ID_BROWSE, 0x80, "&Browse...");
    rex_DialogBoxIndirectParamW(GetModuleHandleA(NULL), (LPCDLGTEMPLATEW)t, own, (DLGPROC)run334, (LPARAM)&r);
}

/* ---- _chkstk: EAX bytes of stack, a page at a time ---- */
#ifndef _WIN64
/* ---- _allshl _allshr _aullshr: EDX:EAX by CL; _alldvrm _aulldvrm: quotient in EDX:EAX, remainder in EBX:ECX, the four words
 * taken off the stack.  NTDLL has them since Windows XP or 2000; Inno Setup's programs of today import them. ---- */
__declspec(naked) void __cdecl rex_ntshl(void)
{
    __asm {
        cmp cl, 64
        jae none
        cmp cl, 32
        jae high
        shld edx, eax, cl
        shl eax, cl
        ret
    high:
        mov edx, eax
        xor eax, eax
        and cl, 31
        shl edx, cl
        ret
    none:
        xor eax, eax
        xor edx, edx
        ret
    }
}
__declspec(naked) void __cdecl rex_ntushr(void)
{
    __asm {
        cmp cl, 64
        jae none
        cmp cl, 32
        jae high
        shrd eax, edx, cl
        shr edx, cl
        ret
    high:
        mov eax, edx
        xor edx, edx
        and cl, 31
        shr eax, cl
        ret
    none:
        xor eax, eax
        xor edx, edx
        ret
    }
}
__declspec(naked) void __cdecl rex_ntshr(void)
{
    __asm {
        cmp cl, 64
        jae none
        cmp cl, 32
        jae high
        shrd eax, edx, cl
        sar edx, cl
        ret
    high:
        mov eax, edx
        sar edx, 31
        and cl, 31
        sar eax, cl
        ret
    none:
        sar edx, 31
        mov eax, edx
        ret
    }
}
static LONGLONG WINAPI dv334(LONGLONG a, LONGLONG b, LONGLONG *r) { *r = a % b; return a / b; }
static ULONGLONG WINAPI udv334(ULONGLONG a, ULONGLONG b, ULONGLONG *r) { *r = a % b; return a / b; }
LONGLONG (WINAPI *rexsh_dv334)(LONGLONG, LONGLONG, LONGLONG *) = dv334;
ULONGLONG (WINAPI *rexsh_udv334)(ULONGLONG, ULONGLONG, ULONGLONG *) = udv334;
__declspec(naked) void __cdecl rex_ntdvrm(void)
{
    __asm {
        sub esp, 8
        push esp
        push dword ptr [esp + 28]
        push dword ptr [esp + 28]
        push dword ptr [esp + 28]
        push dword ptr [esp + 28]
        call dword ptr rexsh_dv334
        pop ecx
        pop ebx
        ret 16
    }
}
__declspec(naked) void __cdecl rex_ntudvrm(void)
{
    __asm {
        sub esp, 8
        push esp
        push dword ptr [esp + 28]
        push dword ptr [esp + 28]
        push dword ptr [esp + 28]
        push dword ptr [esp + 28]
        call dword ptr rexsh_udv334
        pop ecx
        pop ebx
        ret 16
    }
}
__declspec(naked) void __cdecl rex_ntchkstk(void)
{
    __asm {
        push ecx
        lea ecx, [esp + 8]
    more:
        cmp eax, 1000h
        jb last
        sub ecx, 1000h
        test dword ptr [ecx], eax
        sub eax, 1000h
        jmp more
    last:
        sub ecx, eax
        test dword ptr [ecx], eax
        mov eax, esp
        mov esp, ecx
        mov ecx, dword ptr [eax]
        mov eax, dword ptr [eax + 4]
        push eax
        ret
    }
}
#else
void rex_ntchkstk(void) { }                                       /* (64-bit code calls __chkstk; the name is there for the list of exports) */
void rex_ntshl(void) { } void rex_ntshr(void) { } void rex_ntushr(void) { } void rex_ntdvrm(void) { } void rex_ntudvrm(void) { }
#endif
