/*
 * shimapi281.c - REXSHIM batch 281: MCI's films and music where the system
 *                has no driver for them
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * "open intro.mpg type mpegvideo", "open song.mp3": MCI finds the driver in
 * the registry (MCI32, MCI Extensions), and Windows NT 3.x, NT 4.0 have none
 * for MPEG, MP3 or WMA - it comes with DirectShow.  Where the system has no
 * DirectShow of its own, RetroExtender's is behind these devices:
 *
 *   MPEGVideo   <REX>\ROSRT\REXDOOR.DLL        with the usual file types
 *   REXVideo    <REX>\ROSRT\REXDOOR.DLL avi    AVI films the system's own
 *                                              driver refuses
 *
 * Both are written into the registry once per system, when a program first
 * uses MCI, and only what is not there; HKLM\Software\RetroExtender\Mci lists
 * them for REXUNINS (REXLDR /UNREGCOM takes them out).
 *
 * AVI: NT 3.1's own MCIAVI32 plays Microsoft Video 1 and uncompressed films.
 * It refuses others at "open" (measured: Cinepak 6, "There is no driver
 * installed on your system"; an AVI with an index of the newer kind 296).
 * The same film is opened with REXVideo then, by the same command.
 */
#include <windows.h>
#include <string.h>
#include "rex.h"
#include "shimhost.h"

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);
int rexsh_dshow_native(void);                                     /* shimapi280.c */

#define NTCV281 "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\"
#define OURS281 "Software\\RetroExtender\\Mci"
static const char ext281[] = "mpg mpeg mpe m1v m2v mp2v mpv2 mpa mp2 mp3 asf wm wma wmv mp4 m4v m4a mov mkv webm flv ogg ogv flac aac ac3 vob au snd aif aiff aifc ";

static LONG nt281(void) { DWORD v = GetVersion(); return !(v & 0x80000000UL) && LOBYTE(LOWORD(v)) < 5; }

/* a value of ours into a key, if it is not there; ours: what the list for REXUNINS has */
static void put281(HKEY k, HKEY list, const char *sec, const char *name, const char *val, int renew)
{
    char old[MAX_PATH + 8], n[64]; DWORD cb = sizeof old, ty = 0; int have;
    have = RegQueryValueExA(k, name, NULL, &ty, (BYTE *)old, &cb) == ERROR_SUCCESS && cb > 1;
    if (have && (!renew || !lstrcmpiA(old, val))) return;
    if (RegSetValueExA(k, name, 0, REG_SZ, (const BYTE *)val, (DWORD)lstrlenA(val) + 1) != ERROR_SUCCESS) return;
    if (list) { wsprintfA(n, "%s\\%s", sec, name); RegSetValueExA(list, n, 0, REG_SZ, (const BYTE *)val, (DWORD)lstrlenA(val) + 1); }
}
/* is the driver a value names one of ours (REXDOOR.DLL in whatever folder), or gone? */
static int stale281(HKEY k, const char *name)
{
    char v[MAX_PATH + 8], *p; DWORD cb = sizeof v - 1, ty = 0; int i, n;
    if (RegQueryValueExA(k, name, NULL, &ty, (BYTE *)v, &cb) != ERROR_SUCCESS) return 0;
    v[cb < sizeof v ? cb : sizeof v - 1] = 0; n = lstrlenA(v);
    for (i = 0; i + 11 <= n; i++) { char t[12]; memcpy(t, v + i, 11); t[11] = 0; if (!lstrcmpiA(t, "REXDOOR.DLL")) return 1; }
    for (p = v; *p && *p != ' '; p++) ;
    *p = 0;
    return v[0] && v[1] == ':' && GetFileAttributesA(v) == 0xFFFFFFFFUL;
}
static void setup281(void)
{
    char door[MAX_PATH + 8], avi[MAX_PATH + 16], ext[8]; int k, i; HKEY m, e, l = NULL; DWORD disp; const char *p;
    k = (int)GetEnvironmentVariableA("REX_LDR", door, MAX_PATH - 24);
    if (k <= 0 || k >= MAX_PATH - 24) return;
    while (k > 0 && door[k - 1] != '\\') k--;
    lstrcpyA(door + k, "ROSRT\\REXDOOR.DLL");
    if (GetFileAttributesA(door) == 0xFFFFFFFFUL) return;
    /* (a folder with blanks in its name: the word after the first blank would be the driver's parameter) */
    for (i = 0; door[i]; i++) if (door[i] == ' ') { char s[MAX_PATH]; HMODULE kn = GetModuleHandleA("KERNEL32.DLL");
        DWORD (WINAPI *sp)(LPCSTR, LPSTR, DWORD) = (DWORD (WINAPI *)(LPCSTR, LPSTR, DWORD))GetProcAddress(kn, "GetShortPathNameA");
        if (!sp || !(i = (int)sp(door, s, MAX_PATH)) || i >= MAX_PATH) return;
        lstrcpyA(door, s); break; }
    wsprintfA(avi, "%s avi", door);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTCV281 "MCI32", 0, KEY_READ, &m) != ERROR_SUCCESS) return;
    {   /* all there already? (the usual case; a user without rights to the key gets that far) */
        char v[MAX_PATH + 16]; DWORD cb = sizeof v, ty; int ok = RegQueryValueExA(m, "REXVideo", NULL, &ty, (BYTE *)v, &cb) == ERROR_SUCCESS && !lstrcmpiA(v, avi);
        if (ok) { cb = sizeof v; ok = RegQueryValueExA(m, "MPEGVideo", NULL, &ty, (BYTE *)v, &cb) == ERROR_SUCCESS && !stale281(m, "MPEGVideo") ? 1 : !lstrcmpiA(v, door); }
        RegCloseKey(m);
        if (ok) return;
    }
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTCV281 "MCI32", 0, KEY_READ | KEY_WRITE, &m) != ERROR_SUCCESS) { rexsh_trace("MCI: no right to register the film devices", "", GetLastError(), 0); return; }
    RegCreateKeyExA(HKEY_LOCAL_MACHINE, OURS281, 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &l, &disp);
    put281(m, l, "MCI32", "MPEGVideo", door, stale281(m, "MPEGVideo"));
    put281(m, l, "MCI32", "REXVideo", avi, 1);
    RegCloseKey(m);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, NTCV281 "MCI Extensions", 0, KEY_READ | KEY_WRITE, &e) == ERROR_SUCCESS) {
        for (p = ext281; *p; p++) {
            for (i = 0; *p != ' '; p++) if (i < 7) ext[i++] = *p;
            ext[i] = 0;
            put281(e, l, "MCI Extensions", ext, "MPEGVideo", 0);
        }
        RegCloseKey(e);
    }
    if (l) RegCloseKey(l);
    rexsh_trace("MCI: film devices registered", door, 0, 0);
}
/* before a program's first command; 1: these devices are RetroExtender's */
int rexsh_mci_ready(void)
{
    static LONG once; static int ours;
    if (!nt281()) return 0;
    if (!InterlockedExchange(&once, 1)) { ours = !rexsh_dshow_native(); if (ours) setup281(); }
    return ours;
}
/* the errors of "open" after which another driver is worth a try: not a wrong
 * command, not a missing file (275; rexsh_mci_other looks whether it really is
 * missing: NT 3.1 says so for every "avivideo!film.avi" - measured) */
int rexsh_mci_again(DWORD err)
{
    if (!err) return 0;
    if (err < 256) return 1;                                      /* (of the wave device or the codecs: 6, no driver) */
    return err == 263 /* INVALID_DEVICE_NAME */ || err == 266 /* CANNOT_LOAD_DRIVER */ || err == 272 /* DRIVER_INTERNAL */ || err == 275 || err == 276 || err == 277 /* INTERNAL */ ||
           err == 281 /* EXTENSION_NOT_FOUND */ || err == 296 /* INVALID_FILE */ || err == 306 /* DEVICE_NOT_INSTALLED */ || err >= 512 || (err >= 320 && err <= 330);
}
static int is281(const WCHAR *s, int n, const char *w) { int i; for (i = 0; i < n && w[i]; i++) if ((s[i] | 32) != (w[i] | 32)) return 0; return i == n && !w[i]; }
static int aviname281(const WCHAR *s, int n) { return n > 4 && s[n - 4] == '.' && is281(s + n - 3, 3, "avi"); }
int rexsh_mci_avi(const WCHAR *type, const WCHAR *file)           /* (type NULL: none given) */
{
    return type ? is281(type, lstrlenW(type), "avivideo") : file && aviname281(file, lstrlenW(file));
}
static int there281(const WCHAR *s, int n)                       /* a file of that name (in quotes, or not) */
{
    WCHAR f[MAX_PATH]; int i;
    if (n > 1 && *s == '"') { s++; n--; }
    for (i = 0; i < n && s[i] != '"' && i < MAX_PATH - 1; i++) f[i] = s[i];
    f[i] = 0;
    return i > 0 && GetFileAttributesW(f) != 0xFFFFFFFFUL;
}
/* the command "open FILE [type avivideo] ..." again for our driver, and
 * "open DEVICE!FILE ..." as "open FILE type DEVICE ..."; 0: not such a command */
int rexsh_mci_other(const WCHAR *in, WCHAR *out, int cap, DWORD err)
{
    const WCHAR *w[24], *dev = NULL; int n[24], c = 0, i, o = 0, type = 0, avi = 0, devn = 0; static const WCHAR add[] = L" type ", ours[] = L"REXVideo";
    while (*in) {
        const WCHAR *s;
        if (*in == ' ' || *in == '\t') { in++; continue; }
        if (c == 24) return 0;
        s = in;
        if (*in == '"') { for (in++; *in && *in != '"'; in++) ; if (*in) in++; }
        else while (*in && *in != ' ' && *in != '\t') { if (*in == '"') for (in++; *in && *in != '"'; in++) ; if (*in) in++; }
        w[c] = s; n[c++] = (int)(in - s);
    }
    if (c < 2 || !is281(w[0], n[0], "open")) return 0;
    for (i = 0; i < n[1]; i++) if (w[1][i] == '!') {
        dev = w[1]; devn = i; w[1] += i + 1; n[1] -= i + 1; avi = is281(dev, devn, "avivideo"); break;
    }
    if (dev && (!devn || devn > 40 || !n[1])) return 0;
    if (err == 275 && !(dev && there281(w[1], n[1]))) return 0;
    if (!dev) {
        for (i = 2; i + 1 < c; i++) if (is281(w[i], n[i], "type")) { type = i; avi = is281(w[i + 1], n[i + 1], "avivideo"); if (!avi) return 0; break; }
        if (!avi) { int q = w[1][0] == '"' && n[1] > 2; if (!aviname281(w[1] + q, n[1] - 2 * q)) return 0; }
        avi = 1;
    }
    for (i = 0; i < c; i++) {
        if (type && (i == type || i == type + 1)) continue;
        if (o + n[i] + 60 >= cap) return 0;
        if (o) out[o++] = ' ';
        memcpy(out + o, w[i], n[i] * sizeof(WCHAR)); o += n[i];
        if (i == 1) {
            const WCHAR *t = avi ? ours : dev; int tn = avi ? (int)(sizeof ours / sizeof(WCHAR)) - 1 : devn;
            memcpy(out + o, add, sizeof add - sizeof(WCHAR)); o += sizeof add / sizeof(WCHAR) - 1;
            memcpy(out + o, t, tn * sizeof(WCHAR)); o += tn;
        }
    }
    out[o] = 0;
    rexsh_trace(avi ? "MCI: the system's AVI driver refuses the film, ours" : "MCI: the device's name in front of the file", "", err, 0);
    return 1;
}
/* the four functions are taken over where the system has them: NT 3.x and 4.0 (rexhost.h rexh_mci) */
int rexsh_mci_override(const char *name)
{
    static const char *const f[] = { "mciSendStringW", "mciSendStringA", "mciSendCommandW", "mciSendCommandA", NULL }; int i;
    if (!nt281()) return 0;
    for (i = 0; f[i]; i++) if (!lstrcmpA(f[i], name)) return 1;
    return 0;
}
