/* peruser.c - RetroExtender probe: classes of one user (HKEY_CURRENT_USER\Software\Classes) as Windows 2000 and later have them
 * by the Retro Driver Consortium (initial development: ages2001)
 *   PERUSER OUT [wipe [wipe]]   takes HKCU\Software\Classes away first (and at the end), as a new user of Windows NT 3.x has none (TEST MACHINES ONLY)
 * PERUSER.DLL (-dDLL_): a class with one interface.  Every line should say 0 / right; run natively on XP for the reference. */
#include <windows.h>
#include <ole2.h>
#include <stdio.h>
#define ID "{5B2D8F10-3C41-4E0A-9B77-52444347A001}"
static const GUID CL = { 0x5B2D8F10, 0x3C41, 0x4E0A, { 0x9B, 0x77, 0x52, 0x44, 0x43, 0x47, 0xA0, 0x01 } };
typedef struct { void **v; LONG n; } OBJ; static OBJ g_o;
static HRESULT STDMETHODCALLTYPE qi(OBJ *o, const GUID *i, void **p) { if (i->Data1 > 1 || i->Data2) { *p = NULL; return E_NOINTERFACE; } *p = o; o->n++; return S_OK; }
static ULONG STDMETHODCALLTYPE ar(OBJ *o) { return ++o->n; }
static ULONG STDMETHODCALLTYPE rl(OBJ *o) { return --o->n; }
static HRESULT STDMETHODCALLTYPE ci(OBJ *o, void *u, const GUID *i, void **p) { (void)u; return qi(o, i, p); }
static HRESULT STDMETHODCALLTYPE lk(OBJ *o, BOOL b) { (void)o; (void)b; return S_OK; }
static void *g_v[5] = { qi, ar, rl, ci, lk };
#ifdef DLL_
__declspec(dllexport) HRESULT __stdcall DllGetClassObject(const GUID *c, const GUID *i, void **p) { if (memcmp(c, &CL, 16)) return CLASS_E_CLASSNOTAVAILABLE; g_o.v = g_v; return qi(&g_o, i, p); }
__declspec(dllexport) HRESULT __stdcall DllCanUnloadNow(void) { return S_FALSE; }
int WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID x) { (void)h; (void)r; (void)x; return 1; }
#else
static FILE *f;
#define IX "{5B2D8F12-3C41-4E0A-9B77-52444347A003}"
static const GUID CX = { 0x5B2D8F12, 0x3C41, 0x4E0A, { 0x9B, 0x77, 0x52, 0x44, 0x43, 0x47, 0xA0, 0x03 } };
/* started with -Embedding: the program is the server of the class CX, for half a minute */
static int server(void)
{
    MSG m; DWORD k = 0, t = GetTickCount(); HRESULT q; HANDLE l; DWORD g; char b[80];
    CoInitialize(NULL); g_o.v = g_v; q = CoRegisterClassObject(&CX, (IUnknown *)&g_o, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &k);
    l = CreateFileA("PERUSRV.TXT", GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL); wsprintfA(b, "server: CoRegisterClassObject %08lx\r\n", q); WriteFile(l, b, lstrlenA(b), &g, NULL); CloseHandle(l);
    while (GetTickCount() - t < 30000) { while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(20); }
    if (k) CoRevokeClassObject(k); CoUninitialize(); return 0;
}
static LONG del(HKEY k, const char *s) { HKEY h; char n[260]; LONG r = RegOpenKeyExA(k, s, 0, KEY_ALL_ACCESS, &h); if (r) return r; while (!RegEnumKeyA(h, 0, n, sizeof n) && !del(h, n)) ; RegCloseKey(h); return RegDeleteKeyA(k, s); }
static LONG put(HKEY k, const char *s, const char *v) { HKEY h; DWORD d; LONG r = RegCreateKeyExA(k, s, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &h, &d); if (!r) { r = RegSetValueExA(h, NULL, 0, REG_SZ, (const BYTE *)v, lstrlenA(v) + 1); RegCloseKey(h); } return r; }
static void look(const char *what, HKEY k, const char *s) { HKEY h; char v[300]; DWORD n = sizeof v, t; LONG r = RegOpenKeyExA(k, s, 0, KEY_READ, &h); v[0] = 0; if (!r) { r = RegQueryValueExA(h, NULL, NULL, &t, (BYTE *)v, &n); RegCloseKey(h); } fprintf(f, "%-58s %ld %s\n", what, r, v); fflush(f); }
int main(int c, char **v)
{
    typedef LONG (WINAPI *OV)(HKEY, HKEY); typedef HRESULT (WINAPI *TL)(ITypeLib *, OLECHAR *, OLECHAR *); HMODULE a = LoadLibraryA("ADVAPI32.DLL"), o = LoadLibraryA("OLEAUT32.DLL"); OV ov = (OV)GetProcAddress(a, "RegOverridePredefKey");
    TL tf = (TL)GetProcAddress(o, "RegisterTypeLibForUser"), un = (TL)GetProcAddress(o, "RegisterTypeLib"); HRESULT (WINAPI *lt)(const OLECHAR *, ITypeLib **) = (void *)GetProcAddress(o, "LoadTypeLib");
    char d[MAX_PATH], *b; HKEY h; LONG r; IUnknown *u = NULL; HRESULT q; CLSID g; ITypeLib *t = NULL;
    if (c > 1 && !lstrcmpiA(v[c - 1] + 1, "Embedding")) return server();
    if (c < 2 || !(f = fopen(v[1], "w"))) return 2;
    del(HKEY_LOCAL_MACHINE, "Software\\Classes\\Rex.Over");
    if (c > 2) fprintf(f, "HKCU\\Software\\Classes taken away: %ld\n", del(HKEY_CURRENT_USER, "Software\\Classes"));
    r = RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Classes", 0, KEY_ALL_ACCESS, &h); fprintf(f, "%-58s %ld\n", "open HKCU\\Software\\Classes, all rights", r); if (!r) RegCloseKey(h);
    GetModuleFileNameA(NULL, d, sizeof d); b = strrchr(d, '\\'); lstrcpyA(b + 1, "PERUSER.DLL");
    fprintf(f, "%-58s %ld %ld %ld\n", "write a class for this user", put(HKEY_CURRENT_USER, "Software\\Classes\\CLSID\\" ID, "per user"), put(HKEY_CURRENT_USER, "Software\\Classes\\CLSID\\" ID "\\InprocServer32", d), put(HKEY_CURRENT_USER, "Software\\Classes\\Rex.PerUser\\CLSID", ID));
    look("HKCR\\CLSID\\{id}", HKEY_CLASSES_ROOT, "CLSID\\" ID); look("HKCR\\CLSID\\{id}\\InprocServer32", HKEY_CLASSES_ROOT, "CLSID\\" ID "\\InprocServer32"); look("HKCR\\Rex.PerUser\\CLSID", HKEY_CLASSES_ROOT, "Rex.PerUser\\CLSID"); look("HKCR\\.txt (the computer's)", HKEY_CLASSES_ROOT, ".txt");
    CoInitialize(NULL); q = CLSIDFromProgID(L"Rex.PerUser", &g); fprintf(f, "%-58s %08lx %d\n", "CLSIDFromProgID", q, !memcmp(&g, &CL, 16));
    q = CoCreateInstance(&CL, NULL, CLSCTX_INPROC_SERVER, &IID_IUnknown, (void **)&u); fprintf(f, "%-58s %08lx\n", "CoCreateInstance", q); fflush(f);
    {   /* a class whose server is a program */
        char x[MAX_PATH]; DWORD t; GetModuleFileNameA(NULL, x, sizeof x); u = NULL;
        fprintf(f, "%-58s %ld\n", "write a class with a program for this user", put(HKEY_CURRENT_USER, "Software\\Classes\\CLSID\\" IX "\\LocalServer32", x)); fflush(f); t = GetTickCount();
        q = CoCreateInstance(&CX, NULL, CLSCTX_LOCAL_SERVER, &IID_IUnknown, (void **)&u); fprintf(f, "%-58s %08lx after %lu ms\n", "CoCreateInstance, its program", q, GetTickCount() - t); fflush(f); if (u) u->lpVtbl->Release(u);
        del(HKEY_CURRENT_USER, "Software\\Classes\\CLSID\\" IX);
    }
    if (ov) {
        RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Classes", 0, KEY_ALL_ACCESS, &h); r = ov(HKEY_CLASSES_ROOT, h); fprintf(f, "%-58s %ld\n", "RegOverridePredefKey HKCR -> the user's", r);
        fprintf(f, "%-58s %ld\n", "write HKCR\\Rex.Over", put(HKEY_CLASSES_ROOT, "Rex.Over", "over")); fprintf(f, "%-58s %ld\n", "RegOverridePredefKey back", ov(HKEY_CLASSES_ROOT, NULL)); RegCloseKey(h);
        look("it is in HKCU\\Software\\Classes\\Rex.Over", HKEY_CURRENT_USER, "Software\\Classes\\Rex.Over"); look("not in HKLM\\Software\\Classes\\Rex.Over (2)", HKEY_LOCAL_MACHINE, "Software\\Classes\\Rex.Over");
    } else fprintf(f, "no RegOverridePredefKey\n");
    {   /* a type library of our own, made here: registered for this user, then found by its id */
        static const GUID LI = { 0x5B2D8F11, 0x3C41, 0x4E0A, { 0x9B, 0x77, 0x52, 0x44, 0x43, 0x47, 0xA0, 0x02 } }; WCHAR w[MAX_PATH]; ICreateTypeLib *ct = NULL; ITypeLib *t2 = NULL; struct { GUID g; LCID l; int sys; WORD maj, mnr, fl; } *ta;       /* (not TLIBATTR: Watcom's enumerations are one byte) */
        HRESULT (WINAPI *mk)(int, const OLECHAR *, ICreateTypeLib **) = (void *)GetProcAddress(o, "CreateTypeLib"); HRESULT (WINAPI *lr)(const GUID *, WORD, WORD, LCID, ITypeLib **) = (void *)GetProcAddress(o, "LoadRegTypeLib");
        HRESULT (WINAPI *ur)(const GUID *, WORD, WORD, LCID, int) = (void *)GetProcAddress(o, "UnRegisterTypeLibForUser");
        lstrcpyA(b + 1, "PERUSER.TLB"); DeleteFileA(d); MultiByteToWideChar(CP_ACP, 0, d, -1, w, MAX_PATH);
        q = mk ? mk(1 /* SYS_WIN32 */, w, &ct) : E_FAIL; if (ct) { ct->lpVtbl->SetGuid(ct, &LI); ct->lpVtbl->SetVersion(ct, 3, 7); ct->lpVtbl->SetName(ct, L"PerUserLib"); ct->lpVtbl->SetLcid(ct, 0); q = ct->lpVtbl->SaveAllChanges(ct); ct->lpVtbl->Release(ct); }
        fprintf(f, "%-58s %08lx\n", "a type library, version 3.7, made", q); q = lt ? lt(w, &t) : E_FAIL; fprintf(f, "%-58s %08lx\n", "LoadTypeLib", q);
        q = lr ? lr(&LI, 3, 0, 0x409, &t2) : E_FAIL; fprintf(f, "%-58s %08lx\n", "LoadRegTypeLib before (8002801d)", q); t2 = NULL;
        if (t && tf) {
            q = tf(t, w, NULL); fprintf(f, "%-58s %08lx\n", "RegisterTypeLibForUser", q); look("HKCU\\...\\TypeLib\\{id}\\3.7\\0\\win32", HKEY_CURRENT_USER, "Software\\Classes\\TypeLib\\{5B2D8F11-3C41-4E0A-9B77-52444347A002}\\3.7\\0\\win32");
            q = lr ? lr(&LI, 3, 0, 0x409, &t2) : E_FAIL; fprintf(f, "%-58s %08lx", "LoadRegTypeLib 3.0, English", q); if (t2 && t2->lpVtbl->GetLibAttr(t2, (TLIBATTR **)&ta) >= 0) fprintf(f, "  version %d.%d", ta->maj, ta->mnr); fprintf(f, "\n");
            q = ur ? ur(&LI, 3, 7, 0, 1) : E_FAIL; fprintf(f, "%-58s %08lx\n", "UnRegisterTypeLibForUser", q); look("the key is gone (2)", HKEY_CURRENT_USER, "Software\\Classes\\TypeLib\\{5B2D8F11-3C41-4E0A-9B77-52444347A002}");
        } else fprintf(f, "no RegisterTypeLibForUser (%d)\n", un != NULL);
    }
    if (c > 3) del(HKEY_CURRENT_USER, "Software\\Classes"); else del(HKEY_CURRENT_USER, "Software\\Classes\\CLSID\\" ID); del(HKEY_CURRENT_USER, "Software\\Classes\\Rex.PerUser"); del(HKEY_CURRENT_USER, "Software\\Classes\\Rex.Over"); fprintf(f, "end\n"); fclose(f); return 0;
}
#endif
