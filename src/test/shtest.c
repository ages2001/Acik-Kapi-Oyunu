/*
 * shtest.c - RetroExtender probe: shell item identifier lists, file
 *            information, the folder browser, in-process COM activation and
 *            the smaller functions of REXSHIM batches 49 and 50
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * SHTEST output-file [browse]
 *
 * Calls the functions from REXSHIM.DLL (which passes each to the system's
 * own where there is one) and writes what comes back:
 *   SHGetSpecialFolderLocation + SHGetPathFromIDListW for the desktop,
 *   Program Files, Programs and My Computer;
 *   ILCreateFromPathW, ILGetSize, ILFindLastID, ILClone, ILIsEqual,
 *   ILIsParent, ILRemoveLastID, ILCombine, ILFree;
 *   SHGetFileInfoW (display name, type name, attributes, icon, system image
 *   list index) for the system drive, the Windows folder, an .EXE, a .TXT;
 *   SHGFI_EXETYPE of the probe itself;
 *   SHGetFolderPathA, SHGetFolderPathAndSubDirW (creating a sub-folder);
 *   StrToInt64ExW, PathIsUNCW, CertNameToStrW (a DER name with a comma);
 *   CoRegisterClassObject / CoGetClassObject / CoCreateInstance /
 *   CoRevokeClassObject with a class of the probe's own, and
 *   CoCreateInstance of a class that is not registered;
 *   CLSID_ShellLink: IShellLinkW + IPersistFile::Save into Programs\\REXTEST
 *   (a Program Manager item on NT 3.x), Load of the file it wrote;
 * with "browse": SHBrowseForFolderW (title, status text, edit box, new
 * folder button, a callback that selects the Windows folder).
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

static FILE *out;
static HMODULE dll;
static FARPROC fn(const char *name)
{
    FARPROC f = dll ? GetProcAddress(dll, name) : NULL;
    if (!f) fprintf(out, "%s: missing\n", name);
    return f;
}
static void ws(const WCHAR *s)
{
    char a[600];
    if (!s) { fprintf(out, "(null)"); return; }
    WideCharToMultiByte(CP_ACP, 0, s, -1, a, sizeof a, NULL, NULL);
    fprintf(out, "%s", a);
}

typedef BYTE *PIDL;
typedef HRESULT (WINAPI *SGSFL)(HWND, int, PIDL *);
typedef BOOL (WINAPI *SGPFIL)(PIDL, LPWSTR);
typedef PIDL (WINAPI *ILCFP)(LPCWSTR);
typedef UINT (WINAPI *ILGS)(PIDL);
typedef PIDL (WINAPI *IL1)(PIDL);
typedef BOOL (WINAPI *ILEQ)(PIDL, PIDL);
typedef BOOL (WINAPI *ILPAR)(PIDL, PIDL, BOOL);
typedef PIDL (WINAPI *ILCMB)(PIDL, PIDL);
typedef void (WINAPI *ILFR)(PIDL);
typedef struct { HICON hIcon; int iIcon; DWORD dwAttributes; WCHAR szDisplayName[MAX_PATH]; WCHAR szTypeName[80]; } SFIW;
typedef DWORD_PTR (WINAPI *SGFI)(LPCWSTR, DWORD, SFIW *, UINT, UINT);

static void folder(int csidl, const char *what)
{
    SGSFL sl = (SGSFL)fn("SHGetSpecialFolderLocation");
    SGPFIL gp = (SGPFIL)fn("SHGetPathFromIDListW");
    ILFR fr = (ILFR)fn("ILFree");
    PIDL p = NULL; WCHAR path[MAX_PATH]; HRESULT hr; BOOL ok;
    if (!sl || !gp || !fr) return;
    hr = sl(NULL, csidl, &p);
    path[0] = 0;
    ok = p ? gp(p, path) : FALSE;
    fprintf(out, "folder %-14s csidl=0x%02x hr=0x%08lx pidl=%s path(ok=%d)=", what, csidl, (unsigned long)hr,
            p ? "yes" : "no", ok);
    ws(path); fprintf(out, "\n");
    if (p) fr(p);
}

static void info(const WCHAR *path, UINT extra)
{
    SGFI gi = (SGFI)fn("SHGetFileInfoW");
    SFIW s; DWORD_PTR r;
    if (!gi) return;
    memset(&s, 0, sizeof s);
    r = gi(path, 0, &s, sizeof s, 0x100 | 0x200 | 0x400 | 0x800 | 0x4000 | extra);
    fprintf(out, "info ");
    ws(path);
    fprintf(out, ": ret=%s name='", r ? "imagelist" : "0");
    ws(s.szDisplayName); fprintf(out, "' type='"); ws(s.szTypeName);
    fprintf(out, "' attrs=0x%08lx icon=%s index=%d\n", (unsigned long)s.dwAttributes, s.hIcon ? "yes" : "no", s.iIcon);
    if (s.hIcon) DestroyIcon(s.hIcon);
}

/* a class of the probe's own: IClassFactory + an object answering IUnknown */
static const GUID clsid_t = { 0x52455854, 0x5348, 0x5445, { 0x53, 0x54, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01 } };
static const GUID clsid_none = { 0x52455854, 0x5348, 0x5445, { 0x53, 0x54, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02 } };
static const GUID iid_unk = { 0, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
static const GUID iid_cf = { 1, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
typedef struct { void **vt; LONG refs; } OBJ;
static LONG made;
static HRESULT WINAPI o_qi(OBJ *o, const GUID *i, void **out)
{
    if (!memcmp(i, &iid_unk, sizeof(GUID)) || !memcmp(i, &iid_cf, sizeof(GUID))) { *out = o; o->refs++; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG WINAPI o_add(OBJ *o) { return (ULONG)++o->refs; }
static ULONG WINAPI o_rel(OBJ *o) { return (ULONG)--o->refs; }
static void *objvt[] = { (void *)o_qi, (void *)o_add, (void *)o_rel };
static OBJ inst = { objvt, 1 };
static HRESULT WINAPI f_create(OBJ *f, void *outer, const GUID *i, void **out)
{
    (void)f;
    if (outer) return CLASS_E_NOAGGREGATION;
    made++;
    return o_qi(&inst, i, out);
}
static HRESULT WINAPI f_lock(OBJ *f, BOOL l) { (void)f; (void)l; return S_OK; }
static void *cfvt[] = { (void *)o_qi, (void *)o_add, (void *)o_rel, (void *)f_create, (void *)f_lock };
static OBJ factory = { cfvt, 1 };

static int CALLBACK bcb(HWND w, UINT m, LPARAM lp, LPARAM data)
{
    (void)lp; (void)data;
    if (m == 1) {                                     /* BFFM_INITIALIZED */
        WCHAR win[MAX_PATH];
        GetWindowsDirectoryW(win, MAX_PATH);
        SendMessageW(w, WM_USER + 103, TRUE, (LPARAM)win);        /* BFFM_SETSELECTIONW */
        SendMessageW(w, WM_USER + 104, 0, (LPARAM)L"REX folder browser (SHTEST)");   /* BFFM_SETSTATUSTEXTW */
    }
    return 0;
}

int main(int argc, char **argv)
{
    WCHAR win[MAX_PATH], buf[MAX_PATH], self[MAX_PATH];
    if (argc < 2) { printf("usage: SHTEST output-file [browse]\n"); return 2; }
    out = fopen(argv[1], "w");
    if (!out) return 1;
    setvbuf(out, NULL, _IONBF, 0);          /* every line reaches the file, even if a call hangs */
    dll = LoadLibraryA("REXSHIM.DLL");
    fprintf(out, "SHTEST  version %08lx  REXSHIM %s\n", (unsigned long)GetVersion(), dll ? "loaded" : "missing");
    GetWindowsDirectoryW(win, MAX_PATH);
    GetModuleFileNameW(NULL, self, MAX_PATH);

    folder(0x00, "desktop");
    folder(0x26, "program files");
    folder(0x02, "programs");
    folder(0x1a, "appdata");
    folder(0x11, "my computer");

    {   /* the IL functions on a path's list */
        ILCFP cr = (ILCFP)fn("ILCreateFromPathW"); ILGS gs = (ILGS)fn("ILGetSize");
        IL1 last = (IL1)fn("ILFindLastID"), cl = (IL1)fn("ILClone");
        ILEQ eq = (ILEQ)fn("ILIsEqual"); ILPAR par = (ILPAR)fn("ILIsParent");
        typedef BOOL (WINAPI *RL)(PIDL);
        RL rm = (RL)fn("ILRemoveLastID"); ILCMB cmb = (ILCMB)fn("ILCombine");
        SGPFIL gp = (SGPFIL)fn("SHGetPathFromIDListW"); ILFR fr = (ILFR)fn("ILFree");
        IL1 c1 = (IL1)fn("ILCloneFirst");
        if (cr && gs && last && cl && eq && par && rm && cmb && gp && fr && c1) {
            PIDL a = cr(win), b, parent, comb, first;
            fprintf(out, "ILCreateFromPathW(");
            ws(win);
            fprintf(out, ") = %s size=%u\n", a ? "pidl" : "NULL", a ? gs(a) : 0);
            if (a) {
                b = cl(a);
                fprintf(out, "ILClone equal=%d\n", b ? eq(a, b) : -1);
                parent = cl(a); rm(parent);
                buf[0] = 0; gp(parent, buf);
                fprintf(out, "ILRemoveLastID -> "); ws(buf);
                fprintf(out, "  ILIsParent(parent, a, TRUE)=%d (a, parent)=%d\n", par(parent, a, TRUE), par(a, parent, FALSE));
                comb = cmb(parent, last(a));
                buf[0] = 0; gp(comb, buf);
                fprintf(out, "ILCombine(parent, last) -> "); ws(buf);
                fprintf(out, "  equal=%d\n", eq(comb, a));
                first = c1(a); buf[0] = 0; gp(first, buf);
                fprintf(out, "ILCloneFirst -> "); ws(buf); fprintf(out, "\n");
                fr(first); fr(comb); fr(parent); if (b) fr(b); fr(a);
            }
        }
    }

    buf[0] = win[0]; buf[1] = ':'; buf[2] = '\\'; buf[3] = 0;
    info(buf, 0);
    info(win, 0);
    info(self, 0);
    { WCHAR t[MAX_PATH]; GetTempPathW(MAX_PATH, t); lstrcatW(t, L"SHTEST.TXT");
      { HANDLE h = CreateFileW(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
      info(t, 0); info(L"X.DOC", 0x10 /* SHGFI_USEFILEATTRIBUTES */); DeleteFileW(t); }
    {
        SGFI gi = (SGFI)fn("SHGetFileInfoW");
        if (gi) fprintf(out, "SHGFI_EXETYPE(self) = 0x%08lx\n", (unsigned long)gi(self, 0, NULL, 0, 0x2000));
    }
    {
        typedef HRESULT (WINAPI *GFA)(HWND, int, HANDLE, DWORD, LPSTR);
        typedef HRESULT (WINAPI *GFS)(HWND, int, HANDLE, DWORD, LPCWSTR, LPWSTR);
        GFA ga = (GFA)fn("SHGetFolderPathA"); GFS gs2 = (GFS)fn("SHGetFolderPathAndSubDirW");
        char a[MAX_PATH]; HRESULT hr;
        if (ga) { a[0] = 0; hr = ga(NULL, 0x1a, NULL, 0, a); fprintf(out, "SHGetFolderPathA(appdata) hr=0x%08lx %s\n", (unsigned long)hr, a); }
        if (gs2) {
            buf[0] = 0; hr = gs2(NULL, 0x1a | 0x8000, NULL, 0, L"REXTEST\\SUB", buf);
            fprintf(out, "SHGetFolderPathAndSubDirW(appdata|create, REXTEST\\SUB) hr=0x%08lx ", (unsigned long)hr);
            ws(buf); fprintf(out, " exists=%d\n", GetFileAttributesW(buf) != 0xFFFFFFFFUL);
        }
    }
    {
        typedef BOOL (WINAPI *S64)(LPCWSTR, DWORD, LONGLONG *);
        typedef BOOL (WINAPI *UNC)(LPCWSTR);
        S64 s64 = (S64)fn("StrToInt64ExW"); UNC unc = (UNC)fn("PathIsUNCW");
        LONGLONG v = 0;
        if (s64) {
            BOOL r1 = s64(L"0x1F", 1, &v);
            fprintf(out, "StrToInt64ExW(0x1F, hex) ok=%d v=%ld\n", r1, (long)v);
            r1 = s64(L"  -12345678901", 0, &v);
            fprintf(out, "StrToInt64ExW(-12345678901) ok=%d v=%ld%09ld\n", r1, (long)(v / 1000000000), (long)((v < 0 ? -v : v) % 1000000000));
        }
        if (unc) fprintf(out, "PathIsUNCW(\\\\srv\\share)=%d (C:\\x)=%d\n", unc(L"\\\\srv\\share"), unc(L"C:\\x"));
    }
    {   /* SEQUENCE { SET { SEQ { 2.5.4.3, PrintableString "Test" } }, SET { SEQ { 2.5.4.10, "Ex, Inc." } },
         *            SET { SEQ { 2.5.4.6, "US" } } } */
        static BYTE der[] = { 0x30, 0x34,
            0x31, 0x0D, 0x30, 0x0B, 0x06, 0x03, 0x55, 0x04, 0x03, 0x13, 0x04, 'T', 'e', 's', 't',
            0x31, 0x11, 0x30, 0x0F, 0x06, 0x03, 0x55, 0x04, 0x0A, 0x0C, 0x08, 'E', 'x', ',', ' ', 'I', 'n', 'c', '.',
            0x31, 0x0B, 0x30, 0x09, 0x06, 0x03, 0x55, 0x04, 0x06, 0x13, 0x02, 'U', 'S',
            0x31, 0x00 };
        typedef struct { DWORD cb; BYTE *pb; } BLOB;
        typedef DWORD (WINAPI *N2S)(DWORD, BLOB *, DWORD, LPWSTR, DWORD);
        N2S n2s = (N2S)fn("CertNameToStrW");
        BLOB b; WCHAR s[256]; DWORD n;
        b.cb = sizeof der - 2; b.pb = der;
        der[1] = (BYTE)(sizeof der - 4);
        if (n2s) {
            n = n2s(1, &b, 3, s, 256); fprintf(out, "CertNameToStrW(X500) n=%lu '", (unsigned long)n); ws(s); fprintf(out, "'\n");
            n = n2s(1, &b, 1, s, 256); fprintf(out, "CertNameToStrW(SIMPLE) n=%lu '", (unsigned long)n); ws(s); fprintf(out, "'\n");
            n = n2s(1, &b, 2 | 0x02000000UL, s, 256); fprintf(out, "CertNameToStrW(OID|REVERSE) n=%lu '", (unsigned long)n); ws(s); fprintf(out, "'\n");
        }
    }
    {
        typedef HRESULT (WINAPI *INIT)(void *);
        typedef HRESULT (WINAPI *REG)(const GUID *, void *, DWORD, DWORD, DWORD *);
        typedef HRESULT (WINAPI *REV)(DWORD);
        typedef HRESULT (WINAPI *GCO)(const GUID *, DWORD, void *, const GUID *, void **);
        typedef HRESULT (WINAPI *CCI)(const GUID *, void *, DWORD, const GUID *, void **);
        INIT ci = (INIT)fn("CoInitialize"); REG reg = (REG)fn("CoRegisterClassObject"); REV rev = (REV)fn("CoRevokeClassObject");
        GCO gco = (GCO)fn("CoGetClassObject"); CCI cci = (CCI)fn("CoCreateInstance");
        DWORD cookie = 0; void *o = NULL; HRESULT hr;
        if (ci && reg && rev && gco && cci) {
            hr = ci(NULL); fprintf(out, "CoInitialize hr=0x%08lx\n", (unsigned long)hr);
            hr = reg(&clsid_t, &factory, 1 /* CLSCTX_INPROC_SERVER */, 1 /* REGCLS_MULTIPLEUSE */, &cookie);
            fprintf(out, "CoRegisterClassObject hr=0x%08lx cookie=%lu\n", (unsigned long)hr, (unsigned long)cookie);
            hr = gco(&clsid_t, 1, NULL, &iid_cf, &o);
            fprintf(out, "CoGetClassObject hr=0x%08lx same=%d\n", (unsigned long)hr, o == (void *)&factory);
            o = NULL; hr = cci(&clsid_t, NULL, 1, &iid_unk, &o);
            fprintf(out, "CoCreateInstance(own) hr=0x%08lx object=%d created=%ld\n", (unsigned long)hr, o == (void *)&inst, made);
            hr = rev(cookie); fprintf(out, "CoRevokeClassObject hr=0x%08lx\n", (unsigned long)hr);
            o = NULL; hr = cci(&clsid_t, NULL, 1, &iid_unk, &o);
            fprintf(out, "CoCreateInstance(after revoke) hr=0x%08lx\n", (unsigned long)hr);
            o = NULL; hr = cci(&clsid_none, NULL, 1, &iid_unk, &o);
            fprintf(out, "CoCreateInstance(not registered) hr=0x%08lx\n", (unsigned long)hr);
        }
    }
    {   /* the shell link object: save into Programs\REXTEST, load it back */
        static const GUID clsid_link = { 0x00021401, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
        static const GUID iid_linkw = { 0x000214F9, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
        static const GUID iid_pfile = { 0x0000010B, 0, 0, { 0xC0, 0, 0, 0, 0, 0, 0, 0x46 } };
        typedef HRESULT (WINAPI *CCI)(const GUID *, void *, DWORD, const GUID *, void **);
        typedef HRESULT (WINAPI *GFS)(HWND, int, HANDLE, DWORD, LPCWSTR, LPWSTR);
        typedef HRESULT (WINAPI *QI)(void *, const GUID *, void **);
        typedef ULONG (WINAPI *REL)(void *);
        typedef HRESULT (WINAPI *SETS)(void *, LPCWSTR);
        typedef HRESULT (WINAPI *GETS)(void *, LPWSTR, int);
        typedef HRESULT (WINAPI *GETP)(void *, LPWSTR, int, void *, DWORD);
        typedef HRESULT (WINAPI *SAVE)(void *, LPCWSTR, BOOL);
        typedef HRESULT (WINAPI *LOAD)(void *, LPCWSTR, DWORD);
        CCI cci = (CCI)fn("CoCreateInstance"); GFS gs3 = (GFS)fn("SHGetFolderPathAndSubDirW");
        void *l = NULL, *pf = NULL; HRESULT hr; WCHAR lnk[MAX_PATH], got[MAX_PATH];
        if (cci && gs3 && gs3(NULL, 0x02 | 0x8000, NULL, 0, L"REXTEST", lnk) == S_OK) {
            lstrcatW(lnk, L"\\SHTEST probe.lnk");
            hr = cci(&clsid_link, NULL, 1, &iid_linkw, &l);
            fprintf(out, "CoCreateInstance(ShellLink) hr=0x%08lx\n", (unsigned long)hr);
            if (hr >= 0 && l) {
                void **vt = *(void ***)l;
                ((SETS)vt[20])(l, self);
                ((SETS)vt[11])(l, L"out2.txt");
                ((SETS)vt[9])(l, win);
                ((SETS)vt[7])(l, L"REX shell link probe");
                hr = ((QI)vt[0])(l, &iid_pfile, &pf);
                if (hr >= 0) {
                    hr = ((SAVE)(*(void ***)pf)[6])(pf, lnk, TRUE);
                    fprintf(out, "IPersistFile::Save("); ws(lnk); fprintf(out, ") hr=0x%08lx exists=%d\n", (unsigned long)hr,
                            GetFileAttributesW(lnk) != 0xFFFFFFFFUL);
                    ((REL)(*(void ***)pf)[2])(pf);
                }
                ((REL)vt[2])(l);
                l = NULL; pf = NULL;
                if (cci(&clsid_link, NULL, 1, &iid_linkw, &l) >= 0 && l) {
                    vt = *(void ***)l;
                    if (((QI)vt[0])(l, &iid_pfile, &pf) >= 0) {
                        hr = ((LOAD)(*(void ***)pf)[5])(pf, lnk, 0);
                        got[0] = 0; ((GETP)vt[3])(l, got, MAX_PATH, NULL, 0);
                        fprintf(out, "IPersistFile::Load hr=0x%08lx path='", (unsigned long)hr); ws(got);
                        got[0] = 0; ((GETS)vt[10])(l, got, MAX_PATH);
                        fprintf(out, "' args='"); ws(got); fprintf(out, "'\n");
                        ((REL)(*(void ***)pf)[2])(pf);
                    }
                    ((REL)vt[2])(l);
                }
            }
        }
    }
    if (argc > 2 && !strcmp(argv[2], "browse")) {
        typedef struct { HWND o; PIDL root; LPWSTR name; LPCWSTR title; UINT fl; int (CALLBACK *cb)(HWND, UINT, LPARAM, LPARAM); LPARAM lp; int img; } BIW;
        typedef PIDL (WINAPI *BFF)(BIW *);
        BFF bff = (BFF)fn("SHBrowseForFolderW"); SGPFIL gp = (SGPFIL)fn("SHGetPathFromIDListW"); ILFR fr = (ILFR)fn("ILFree");
        if (bff && gp && fr) {
            BIW bi; WCHAR nm[MAX_PATH]; PIDL r;
            memset(&bi, 0, sizeof bi);
            bi.name = nm; bi.title = L"Select the folder to install the program into:";
            bi.fl = 0x1 | 0x4 | 0x10 | 0x40; bi.cb = bcb;
            nm[0] = 0;
            r = bff(&bi);
            buf[0] = 0;
            if (r) { gp(r, buf); fr(r); }
            fprintf(out, "SHBrowseForFolderW -> %s path='", r ? "pidl" : "NULL"); ws(buf);
            fprintf(out, "' name='"); ws(nm); fprintf(out, "'\n");
        }
    }
    fprintf(out, "done\n");
    fclose(out);
    return 0;
}
