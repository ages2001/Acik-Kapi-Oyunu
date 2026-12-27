/*
 * rexnls2.c - RetroExtender: what Wine's language module needs around it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Only functions that Windows NT 3.1 and Windows 95 have: the DLL is loaded by
 * REXSHIM without REXLDR's help, on every system.
 */
#include <windows.h>

static HMODULE g_me; static int g_nine;
BOOL WINAPI rexnls_init( HMODULE module );

/* ---- the C library's part ---- */
void *memcpy( void *d, const void *s, size_t n ) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memmove( void *d, const void *s, size_t n ) { char *a = d; const char *b = s; if (a <= b) while (n--) *a++ = *b++; else while (n--) a[n] = b[n]; return d; }
void *memset( void *d, int c, size_t n ) { char *a = d; while (n--) *a++ = (char)c; return d; }
int memcmp( const void *x, const void *y, size_t n ) { const unsigned char *a = x, *b = y; for (; n; n--, a++, b++) if (*a != *b) return *a - *b; return 0; }
size_t strlen( const char *s ) { const char *p = s; while (*p) p++; return p - s; }
size_t wcslen( const WCHAR *s ) { const WCHAR *p = s; while (*p) p++; return p - s; }
WCHAR *wcscpy( WCHAR *d, const WCHAR *s ) { WCHAR *p = d; while ((*p++ = *s++)) ; return d; }
WCHAR *wcscat( WCHAR *d, const WCHAR *s ) { wcscpy( d + wcslen( d ), s ); return d; }
int wcscmp( const WCHAR *a, const WCHAR *b ) { while (*a && *a == *b) { a++; b++; } return *a < *b ? -1 : *a > *b; }
int wcsncmp( const WCHAR *a, const WCHAR *b, size_t n ) { while (n && *a && *a == *b) { a++; b++; n--; } return !n ? 0 : *a < *b ? -1 : *a > *b; }
WCHAR *wcschr( const WCHAR *s, WCHAR c ) { for (;; s++) { if (*s == c) return (WCHAR *)s; if (!*s) return NULL; } }
size_t wcsspn( const WCHAR *s, const WCHAR *set ) { const WCHAR *p = s; while (*p && wcschr( set, *p )) p++; return p - s; }
static WCHAR low( WCHAR c ) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }                       /* (names of languages and keys: ASCII) */
int _wcsicmp( const WCHAR *a, const WCHAR *b ) { while (*a && low( *a ) == low( *b )) { a++; b++; } return low( *a ) - low( *b ); }
unsigned long wcstoul( const WCHAR *s, WCHAR **end, int base )
{
    unsigned long v = 0; int d, neg = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { neg = 1; s++; } else if (*s == '+') s++;
    if ((base == 16 || !base) && s[0] == '0' && low( s[1] ) == 'x') { s += 2; base = 16; }
    if (!base) base = *s == '0' ? 8 : 10;
    for (;; s++) { d = *s >= '0' && *s <= '9' ? *s - '0' : low( *s ) >= 'a' && low( *s ) <= 'z' ? low( *s ) - 'a' + 10 : 99; if (d >= base) break; v = v * base + d; }
    if (end) *end = (WCHAR *)s;
    return neg ? 0 - v : v;
}
long wcstol( const WCHAR *s, WCHAR **end, int base ) { return (long)wcstoul( s, end, base ); }
/* %[0][width][l|h](d|u|x|X|c|s): what the module writes */
int _vsnwprintf( WCHAR *out, size_t len, const WCHAR *f, va_list a )
{
    size_t n = 0; WCHAR t[24];
#define PUT(c) do { if (n < len) out[n] = (c); n++; } while (0)
    for (; *f; f++) {
        int zero = 0, width = 0, k = 0, neg = 0, wide = 1; unsigned long v; const WCHAR *s;
        if (*f != '%') { PUT( *f ); continue; }
        f++; if (*f == '%') { PUT( '%' ); continue; }
        if (*f == '0') { zero = 1; f++; }
        while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
        while (*f == 'l' || *f == 'h' || *f == 'I') { if (*f == 'h') wide = 0; f++; }
        switch (*f) {
        case 'c': PUT( (WCHAR)va_arg( a, int ) ); break;
        case 's': (void)wide; s = va_arg( a, const WCHAR * ); while (*s) { PUT( *s ); s++; } break;
        case 'd': case 'i': case 'u': case 'x': case 'X':
            v = va_arg( a, unsigned long ); if ((*f == 'd' || *f == 'i') && (long)v < 0) { neg = 1; v = 0 - v; }
            do { unsigned d = *f == 'x' || *f == 'X' ? v % 16 : v % 10; t[k++] = d < 10 ? '0' + d : (*f == 'X' ? 'A' : 'a') + d - 10; v = *f == 'x' || *f == 'X' ? v / 16 : v / 10; } while (v && k < 20);
            if (neg && zero) { PUT( '-' ); width--; } else if (neg) t[k++] = '-';
            for (; width > k; width--) PUT( zero ? '0' : ' ' );
            while (k) PUT( t[--k] );
            break;
        default: return -1;
        }
    }
    if (n < len) out[n] = 0;
    return n <= len ? (int)n : -1;
#undef PUT
}

/* ---- the registry: in the user's code page on Windows 95/98 ---- */
static char *nar( const WCHAR *w ) { int n; char *a; if (!w) return NULL; n = WideCharToMultiByte( CP_ACP, 0, w, -1, NULL, 0, NULL, NULL ); a = HeapAlloc( GetProcessHeap(), 0, n + 1 ); if (a) WideCharToMultiByte( CP_ACP, 0, w, -1, a, n, NULL, NULL ); return a; }
static void nfree( char *a ) { if (a) HeapFree( GetProcessHeap(), 0, a ); }
LSTATUS WINAPI nls_RegOpenKeyExW( HKEY k, LPCWSTR s, DWORD o, REGSAM m, PHKEY out ) { char *a; LSTATUS r; if (!g_nine) return RegOpenKeyExW( k, s, o, m, out ); a = nar( s ); r = RegOpenKeyExA( k, a, o, m, out ); nfree( a ); return r; }
LSTATUS WINAPI nls_RegCreateKeyExW( HKEY k, LPCWSTR s, DWORD z, LPWSTR c, DWORD o, REGSAM m, LPSECURITY_ATTRIBUTES sa, PHKEY out, LPDWORD disp )
{
    char *a; LSTATUS r; DWORD d; if (!disp) disp = &d;                       /* (NT 3.1 wants the place) */
    if (!g_nine) return RegCreateKeyExW( k, s, z, c, o, m, sa, out, disp );
    a = nar( s ); r = RegCreateKeyExA( k, a, z, NULL, o, m, sa, out, disp ); nfree( a ); return r;
}
LSTATUS WINAPI nls_RegQueryValueExW( HKEY k, LPCWSTR s, LPDWORD z, LPDWORD type, LPBYTE d, LPDWORD n )
{
    char *a, b[1024]; DWORD t, m = sizeof b; LSTATUS r; int w;
    if (!k) return ERROR_FILE_NOT_FOUND;
    if (!g_nine) return RegQueryValueExW( k, s, z, type, d, n );
    a = nar( s ); r = RegQueryValueExA( k, a, NULL, &t, (LPBYTE)b, &m ); nfree( a ); if (r) return r;
    if (type) *type = t;
    if (t != REG_SZ && t != REG_EXPAND_SZ && t != REG_MULTI_SZ) { if (d && n && *n < m) r = ERROR_MORE_DATA; else if (d && n) memcpy( d, b, m ); if (n) *n = m; return r; }
    w = MultiByteToWideChar( CP_ACP, 0, b, m, NULL, 0 ); if (d && n && *n < w * sizeof(WCHAR)) r = ERROR_MORE_DATA; else if (d && n) MultiByteToWideChar( CP_ACP, 0, b, m, (WCHAR *)d, w ); if (n) *n = w * sizeof(WCHAR);
    return r;
}
LSTATUS WINAPI nls_RegSetValueExW( HKEY k, LPCWSTR s, DWORD z, DWORD type, const BYTE *d, DWORD n )
{
    char *a, b[1024]; int m; LSTATUS r;
    if (!g_nine) return RegSetValueExW( k, s, z, type, d, n );
    a = nar( s ); if (type == REG_SZ) { m = WideCharToMultiByte( CP_ACP, 0, (const WCHAR *)d, n / sizeof(WCHAR), b, sizeof b, NULL, NULL ); r = RegSetValueExA( k, a, 0, type, (const BYTE *)b, m ); } else r = RegSetValueExA( k, a, 0, type, d, n );
    nfree( a ); return r;
}
LSTATUS WINAPI nls_RegSetKeyValueW( HKEY k, LPCWSTR sub, LPCWSTR v, DWORD type, const void *d, DWORD n )      /* (Windows Vista) */
{
    HKEY h = k; LSTATUS r;
    if (sub && *sub && (r = nls_RegCreateKeyExW( k, sub, 0, NULL, 0, KEY_WRITE, NULL, &h, NULL ))) return r;
    r = nls_RegSetValueExW( h, v, 0, type, d, n ); if (h != k) RegCloseKey( h );
    return r;
}
LSTATUS WINAPI nls_RegEnumKeyExW( HKEY k, DWORD i, LPWSTR s, LPDWORD n, LPDWORD z, LPWSTR c, LPDWORD cn, PFILETIME ft )
{
    char b[256]; DWORD m = sizeof b; LSTATUS r; FILETIME t; int w;
    if (!g_nine) return RegEnumKeyExW( k, i, s, n, z, c, cn, ft ? ft : &t );
    r = RegEnumKeyExA( k, i, b, &m, NULL, NULL, NULL, &t ); if (r) return r;
    w = MultiByteToWideChar( CP_ACP, 0, b, -1, s, *n ); if (!w) return ERROR_MORE_DATA; *n = w - 1; return 0;
}
LSTATUS WINAPI nls_RegEnumValueW( HKEY k, DWORD i, LPWSTR s, LPDWORD n, LPDWORD z, LPDWORD type, LPBYTE d, LPDWORD dn )
{
    char b[256], v[1024]; DWORD m = sizeof b, vm = sizeof v, t; LSTATUS r; int w;
    if (!k) return ERROR_NO_MORE_ITEMS;
    if (!g_nine) return RegEnumValueW( k, i, s, n, z, type, d, dn );
    r = RegEnumValueA( k, i, b, &m, NULL, &t, (LPBYTE)v, &vm ); if (r) return r;
    w = MultiByteToWideChar( CP_ACP, 0, b, -1, s, *n ); if (!w) return ERROR_MORE_DATA; *n = w - 1; if (type) *type = t;
    if (dn) { if (t == REG_SZ) { w = MultiByteToWideChar( CP_ACP, 0, v, vm, NULL, 0 ); if (d && *dn < w * sizeof(WCHAR)) return ERROR_MORE_DATA; if (d) MultiByteToWideChar( CP_ACP, 0, v, vm, (WCHAR *)d, w ); *dn = w * sizeof(WCHAR); } else { if (d && *dn < vm) return ERROR_MORE_DATA; if (d) memcpy( d, v, vm ); *dn = vm; } }
    return 0;
}

/* ---- NTDLL ---- */
PVOID WINAPI nls_HeapAlloc( HANDLE h, ULONG f, SIZE_T n ) { return HeapAlloc( h, f, n ); }
PVOID WINAPI nls_HeapReAlloc( HANDLE h, ULONG f, PVOID p, SIZE_T n ) { return HeapReAlloc( h, f, p, n ); }
BOOLEAN WINAPI nls_HeapFree( HANDLE h, ULONG f, PVOID p ) { return p ? HeapFree( h, f, p ) != 0 : TRUE; }
static CRITICAL_SECTION g_cs;                                                /* (Wine's is set up by hand: Windows 95 and NT 3.1 do not know each other's layout) */
NTSTATUS WINAPI nls_Enter( void *c ) { (void)c; EnterCriticalSection( &g_cs ); return 0; }
NTSTATUS WINAPI nls_Leave( void *c ) { (void)c; LeaveCriticalSection( &g_cs ); return 0; }
ULONG WINAPI nls_DosError( NTSTATUS st )
{
    static const struct { ULONG st; DWORD e; } t[] = { { 0xC0000023, ERROR_INSUFFICIENT_BUFFER }, { 0xC000000D, ERROR_INVALID_PARAMETER }, { 0xC00000EF, ERROR_INVALID_PARAMETER }, { 0xC00000F0, ERROR_INVALID_PARAMETER }, { 0xC00000F1, ERROR_INVALID_PARAMETER },
        { 0xC0000017, ERROR_NOT_ENOUGH_MEMORY }, { 0xC0000716, ERROR_INVALID_NAME }, { 0xC0000717, ERROR_NO_UNICODE_TRANSLATION }, { 0xC0000162, ERROR_NO_UNICODE_TRANSLATION }, { 0xC0000003, ERROR_INVALID_PARAMETER }, { 0xC0000034, ERROR_FILE_NOT_FOUND }, { 0xC0000002, ERROR_INVALID_FUNCTION }, { 0, 0 } };
    int i; if (!st) return 0;
    for (i = 0; t[i].st; i++) if (t[i].st == (ULONG)st) return t[i].e;
    return ERROR_GEN_FAILURE;
}
typedef struct { USHORT len, max; PWSTR s; } US;
void WINAPI nls_InitUnicodeString( US *u, PCWSTR s ) { u->s = (PWSTR)s; u->len = s ? wcslen( s ) * sizeof(WCHAR) : 0; u->max = s ? u->len + sizeof(WCHAR) : 0; }
static int hex( const WCHAR *s, int n, ULONG *v ) { *v = 0; while (n--) { WCHAR c = low( *s++ ); if (c >= '0' && c <= '9') *v = *v * 16 + c - '0'; else if (c >= 'a' && c <= 'f') *v = *v * 16 + c - 'a' + 10; else return 0; } return 1; }
NTSTATUS WINAPI nls_GUIDFromString( const US *u, GUID *g )
{
    const WCHAR *s = u->s; ULONG v; int i;
    if (u->len < 38 * sizeof(WCHAR) || s[0] != '{' || s[9] != '-' || s[14] != '-' || s[19] != '-' || s[24] != '-' || s[37] != '}') return 0xC000000D;
    if (!hex( s + 1, 8, &v )) return 0xC000000D; g->Data1 = v; if (!hex( s + 10, 4, &v )) return 0xC000000D; g->Data2 = (USHORT)v; if (!hex( s + 15, 4, &v )) return 0xC000000D; g->Data3 = (USHORT)v;
    for (i = 0; i < 8; i++) { if (!hex( s + (i < 2 ? 20 : 21) + 2 * i, 2, &v )) return 0xC000000D; g->Data4[i] = (BYTE)v; }
    return 0;
}
DWORD WINAPI nls_GetEnvironmentVariableW( LPCWSTR n, LPWSTR b, DWORD l ) { (void)n; (void)b; (void)l; return 0; }          /* (Wine's own variables) */
int WINAPI nls_LoadStringW( HINSTANCE h, UINT id, LPWSTR b, int n ) { (void)h; (void)id; (void)b; (void)n; return 0; }

NTSTATUS WINAPI nls_Unmap( HANDLE p, PVOID a ) { (void)p; (void)a; return 0; }                                              /* (a table two threads loaded at once: it is a resource) */
/* asked at run time: the import library's own stub would be a second GetUserDefaultLCID in this DLL */
NTSTATUS WINAPI nls_DefaultLocale( BOOLEAN user, LCID *l )
{
    LCID (WINAPI *f)(void) = (void *)GetProcAddress( GetModuleHandleA( "KERNEL32.DLL" ), user ? "GetUserDefaultLCID" : "GetSystemDefaultLCID" );
    *l = f ? f() : 0x409; return 0;
}
int rn_dbg_level = 0;                                                        /* no trace: REXSHIM's does that */
int rn_dbg_printf( const char *f, ... ) { (void)f; return 0; }
const char *rn_dbgstr_guid( const GUID *g ) { (void)g; return ""; }
const char *rn_dbgstr_wn( const WCHAR *s, int n ) { (void)s; (void)n; return ""; }

LSTATUS WINAPI nls_no7( HKEY k, LPCWSTR v, LPWSTR b, DWORD n, LPDWORD u, DWORD f, LPCWSTR d ) { return ERROR_FILE_NOT_FOUND; }
HMODULE WINAPI nls_no3( LPCWSTR n, HANDLE h, DWORD f ) { return NULL; }
HRSRC WINAPI nls_no3a( HMODULE m, LPCWSTR n, LPCWSTR t ) { return NULL; }
HMODULE WINAPI nls_no1( LPCWSTR n ) { return NULL; }
BOOL WINAPI nls_no1a( HMODULE m ) { return FALSE; }

/* the data: resources of this DLL */
static void *res( int id, SIZE_T *size )
{
    HRSRC r = FindResourceA( g_me, MAKEINTRESOURCEA( id ), (LPCSTR)RT_RCDATA ); HGLOBAL g = r ? LoadResource( g_me, r ) : NULL;
    if (size) *size = r ? SizeofResource( g_me, r ) : 0;
    return g ? LockResource( g ) : NULL;
}
NTSTATUS WINAPI nls_Section( ULONG type, ULONG id, void *unknown, void **ptr, SIZE_T *size )
{
    int n = type == 9 ? 2 : type != 12 ? 0 : id == 1 ? 3 : id == 2 ? 4 : id == 5 ? 5 : id == 6 ? 6 : id == 13 ? 7 : 0;
    (void)unknown; *ptr = n ? res( n, size ) : NULL;
    return *ptr ? 0 : type == 12 ? 0xC00000EF : 0xC0000034;
}
NTSTATUS WINAPI nls_LocaleFile( void **ptr, LCID *lcid, LARGE_INTEGER *size ) { SIZE_T n; *ptr = res( 1, &n ); *lcid = 0x409; size->QuadPart = n; return *ptr ? 0 : 0xC0000034; }

BOOL WINAPI DllMain( HINSTANCE h, DWORD why, LPVOID r )
{
    (void)r;
    if (why == DLL_PROCESS_ATTACH) { g_me = h; g_nine = (GetVersion() & 0x80000000) != 0; InitializeCriticalSection( &g_cs ); return rexnls_init( h ); }
    if (why == DLL_PROCESS_DETACH) DeleteCriticalSection( &g_cs );
    return TRUE;
}
