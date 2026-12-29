/*
 * RetroExtender - REX64: files and processes opened by name (part of
 * KERNEL32.DLL).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * In 64-bit Windows these functions of KERNEL32 end in NTDLL's Nt...  A
 * sandbox puts its own function there: what the program itself may not open,
 * its parent opens for it.  Here KERNEL32 calls 32-bit Windows directly - but
 * when somebody has put a function in front of NTDLL's, it is asked, with
 * what Windows would hand to it.
 */
#define STOCK 0xB8D18B4Cu                                       /* mov r10, rcx; mov eax, ...: nobody was here */
#define HOOKED(f) (*(volatile u32*)(f) != STOCK)
#undef CreateFileA
#undef CreateFileW
typedef struct { ULONG len; HANDLE root; UNICODE_STRING *name; ULONG attr; void *sd, *qos; } OATTR;
typedef struct { u64 status, info; } IOSB;
typedef struct { u64 made, read, written, changed; u32 attr, x; } FBASIC; typedef struct { u64 made, read, written, changed, room, size; u32 attr, x; } FFULL;
/* (through the table of imports: NTDLL's own, not a copy in here) */
extern LONG (WINAPI *const __imp_NtCreateFile)(HANDLE*, u32, OATTR*, IOSB*, u64*, u32, u32, u32, u32, void*, u32); extern LONG (WINAPI *const __imp_NtOpenFile)(HANDLE*, u32, OATTR*, IOSB*, u32, u32); extern LONG (WINAPI *const __imp_NtSetInformationFile)(HANDLE, IOSB*, void*, u32, u32);
extern LONG (WINAPI *const __imp_NtQueryAttributesFile)(OATTR*, FBASIC*); extern LONG (WINAPI *const __imp_NtQueryFullAttributesFile)(OATTR*, FFULL*); extern LONG (WINAPI *const __imp_NtOpenProcess)(HANDLE*, u32, OATTR*, u64*); extern LONG (WINAPI *const __imp_NtOpenThread)(HANDLE*, u32, OATTR*, u64*);
#define NtCreateFile (*__imp_NtCreateFile)
#define NtOpenFile (*__imp_NtOpenFile)
#define NtSetInformationFile (*__imp_NtSetInformationFile)
#define NtQueryAttributesFile (*__imp_NtQueryAttributesFile)
#define NtQueryFullAttributesFile (*__imp_NtQueryFullAttributesFile)
#define NtOpenProcess (*__imp_NtOpenProcess)
#define NtOpenThread (*__imp_NtOpenThread)
LONG WINAPI RtlDosPathNameToNtPathName_U_WithStatus(PCWSTR, UNICODE_STRING*, PWSTR*, void*);
HANDLE WINAPI RawCreateFileA(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE); HANDLE WINAPI RawCreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
DWORD WINAPI RawGetFileAttributesA(LPCSTR); DWORD WINAPI RawGetFileAttributesW(LPCWSTR); BOOL WINAPI RawGetFileAttributesExA(LPCSTR, int, void*); BOOL WINAPI RawGetFileAttributesExW(LPCWSTR, int, void*); BOOL WINAPI RawDeleteFileA(LPCSTR); BOOL WINAPI RawDeleteFileW(LPCWSTR);
BOOL WINAPI RawCreateDirectoryA(LPCSTR, LPSECURITY_ATTRIBUTES); BOOL WINAPI RawCreateDirectoryW(LPCWSTR, LPSECURITY_ATTRIBUTES); BOOL WINAPI RawRemoveDirectoryA(LPCSTR); BOOL WINAPI RawRemoveDirectoryW(LPCWSTR); BOOL WINAPI RawMoveFileExA(LPCSTR, LPCSTR, DWORD); BOOL WINAPI RawMoveFileExW(LPCWSTR, LPCWSTR, DWORD);
HANDLE WINAPI RawOpenProcess(DWORD, BOOL, DWORD); HANDLE WINAPI RawOpenThread(DWORD, BOOL, DWORD);

/* a file on a drive, on another computer, or a pipe?  Its name as NTDLL has it.  Consoles and devices are not asked for this way */
static int ntname(LPCWSTR n, UNICODE_STRING *u, OATTR *o, int inherit)
{
    static const WCHAR pi[] = L"pipe\\"; u32 i, k; WCHAR *p; u->Buffer = 0; if (RtlDosPathNameToNtPathName_U_WithStatus(n, u, 0, 0) < 0) return 0; p = u->Buffer; k = u->Length / 2;
    if (p[1] == '?') { p += 4; k -= 4; } else { p += 12; k -= 12; }     /* \??\ or \DosDevices\ */
    for (i = 0; i < 5 && i < k && (p[i] | 32) == (pi[i] | 32); i++) ; if (!(k > 2 && p[1] == ':' && p[2] == '\\') && !(k > 4 && (p[0] | 32) == 'u' && (p[1] | 32) == 'n' && (p[2] | 32) == 'c' && p[3] == '\\') && i < 5) { HeapFree(GetProcessHeap(), 0, u->Buffer); return 0; }
    o->len = sizeof *o; o->root = 0; o->name = u; o->attr = 0x40 | (inherit ? 2 : 0); o->sd = o->qos = 0; return 1;
}
static void ntfree(UNICODE_STRING *u) { DWORD e = GetLastError(); HeapFree(GetProcessHeap(), 0, u->Buffer); SetLastError(e); }
static BOOL ntsay(LONG r) { if (r >= 0) return 1; SetLastError(RtlNtStatusToDosError(r)); return 0; }

EXP HANDLE WINAPI CreateFileW(LPCWSTR n, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD fl, HANDLE t)
{
    static const u8 how[6] = { 0, 2, 5, 1, 3, 4 }; UNICODE_STRING u; OATTR o; IOSB io; HANDLE h = 0; LONG r; u32 opt, end = 0, i; struct { u32 len, level; u8 track, eff; } q;
    if (!HOOKED(NtCreateFile) || !n || !d || d > 5 || t || !ntname(n, &u, &o, sa && sa->bInheritHandle)) return RawCreateFileW(n, a, sh, sa, d, fl, t);
    if (sa) o.sd = sa->lpSecurityDescriptor; if (fl & 0x100000) { q.len = 12; q.level = fl >> 16 & 3; q.track = (fl & 0x40000) != 0; q.eff = (fl & 0x80000) != 0; o.qos = &q; } if (fl & 0x1000000) o.attr &= ~0x40;
    opt = (fl & 0x80000000u ? 2 : 0) | (fl & 0x40000000 ? 0 : 0x20) | (fl & 0x20000000 ? 8 : 0) | (fl & 0x10000000 ? 0x800 : 0) | (fl & 0x8000000 ? 4 : 0) | (fl & 0x4000000 ? 0x1000 : 0) | (fl & 0x2000000 ? 0x4000 : 0x40) | (fl & 0x200000 ? 0x200000 : 0);
    if (fl & 0x4000000) a |= DELETE; for (i = 0; n[i]; i++) end = n[i] == '\\'; io.info = 0; r = NtCreateFile(&h, a | SYNCHRONIZE | FILE_READ_ATTRIBUTES, &o, &io, 0, fl & 0x7FA7 & ~FILE_ATTRIBUTE_DIRECTORY, sh, how[d], opt, 0, 0); ntfree(&u);
    if (r < 0) {
        if (r == (LONG)0xC0000034 || r == (LONG)0xC000003A) return RawCreateFileW(n, a, sh, sa, d, fl, t);      /* (places that RetroExtender has moved) */
        SetLastError(r == (LONG)0xC0000035 ? ERROR_FILE_EXISTS : r == (LONG)0xC00000BA ? end ? ERROR_PATH_NOT_FOUND : ERROR_ACCESS_DENIED : RtlNtStatusToDosError(r)); return INVALID_HANDLE_VALUE; }
    SetLastError((d == CREATE_ALWAYS && io.info == 3) || (d == OPEN_ALWAYS && io.info == 1) ? ERROR_ALREADY_EXISTS : 0); return h;
}
#define WIDE(x) WCHAR *w = a2w(n); x r; DWORD e
#define DONE e = GetLastError(); HeapFree(GetProcessHeap(), 0, w); SetLastError(e); return r
EXP HANDLE WINAPI CreateFileA(LPCSTR n, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD fl, HANDLE t) { if (!HOOKED(NtCreateFile) || !n) return RawCreateFileA(n, a, sh, sa, d, fl, t); { WIDE(HANDLE); r = CreateFileW(w, a, sh, sa, d, fl, t); DONE; } }

/* the others go the short way first: their answer differs only where the program has no right */
#define LATE(f) (GetLastError() == ERROR_ACCESS_DENIED && HOOKED(f))
EXP DWORD WINAPI GetFileAttributesW(LPCWSTR n) { DWORD r = RawGetFileAttributesW(n); UNICODE_STRING u; OATTR o; FBASIC b; if (r != 0xffffffffu || !LATE(NtQueryAttributesFile) || !ntname(n, &u, &o, 0)) return r; r = ntsay(NtQueryAttributesFile(&o, &b)) ? b.attr : 0xffffffffu; ntfree(&u); return r; }
EXP DWORD WINAPI GetFileAttributesA(LPCSTR n) { DWORD x = RawGetFileAttributesA(n); if (x != 0xffffffffu || !LATE(NtQueryAttributesFile)) return x; { WIDE(DWORD); r = GetFileAttributesW(w); DONE; } }
EXP BOOL WINAPI GetFileAttributesExW(LPCWSTR n, GET_FILEEX_INFO_LEVELS l, LPVOID p)
{
    UNICODE_STRING u; OATTR o; FFULL b; BOOL r = RawGetFileAttributesExW(n, l, p); u32 *d = p; if (r || !LATE(NtQueryFullAttributesFile) || !ntname(n, &u, &o, 0)) return r;
    if (ntsay(NtQueryFullAttributesFile(&o, &b))) { d[0] = b.attr; RtlMoveMemory(d + 1, &b.made, 24); d[7] = (u32)(b.size >> 32); d[8] = (u32)b.size; r = 1; } ntfree(&u); return r;
}
EXP BOOL WINAPI GetFileAttributesExA(LPCSTR n, GET_FILEEX_INFO_LEVELS l, LPVOID p) { if (RawGetFileAttributesExA(n, l, p)) return 1; if (!LATE(NtQueryFullAttributesFile)) return 0; { WIDE(BOOL); r = GetFileAttributesExW(w, l, p); DONE; } }
static BOOL ntdel(LPCWSTR n, u32 opt) { UNICODE_STRING u; OATTR o; IOSB io; HANDLE h; u8 y = 1; LONG r; if (!ntname(n, &u, &o, 0)) return 0; r = NtOpenFile(&h, DELETE | SYNCHRONIZE, &o, &io, 7, opt | 0x200020); if (r >= 0) { r = NtSetInformationFile(h, &io, &y, 1, 13); CloseHandle(h); } ntfree(&u); return ntsay(r); }
EXP BOOL WINAPI DeleteFileW(LPCWSTR n) { return RawDeleteFileW(n) || (LATE(NtOpenFile) && ntdel(n, 0x40)); }
EXP BOOL WINAPI DeleteFileA(LPCSTR n) { if (RawDeleteFileA(n)) return 1; if (!LATE(NtOpenFile)) return 0; { WIDE(BOOL); r = ntdel(w, 0x40); DONE; } }
EXP BOOL WINAPI RemoveDirectoryW(LPCWSTR n) { return RawRemoveDirectoryW(n) || (LATE(NtOpenFile) && ntdel(n, 1)); }
EXP BOOL WINAPI RemoveDirectoryA(LPCSTR n) { if (RawRemoveDirectoryA(n)) return 1; if (!LATE(NtOpenFile)) return 0; { WIDE(BOOL); r = ntdel(w, 1); DONE; } }
EXP BOOL WINAPI CreateDirectoryW(LPCWSTR n, LPSECURITY_ATTRIBUTES sa)
{
    UNICODE_STRING u; OATTR o; IOSB io; HANDLE h; LONG r; if (RawCreateDirectoryW(n, sa)) return 1; if (!LATE(NtCreateFile) || !ntname(n, &u, &o, 0)) return 0; if (sa) o.sd = sa->lpSecurityDescriptor;
    r = NtCreateFile(&h, 1 | SYNCHRONIZE, &o, &io, 0, 0x80, 3, 2, 0x204021, 0, 0); if (r >= 0) CloseHandle(h); ntfree(&u); return ntsay(r);
}
EXP BOOL WINAPI CreateDirectoryA(LPCSTR n, LPSECURITY_ATTRIBUTES sa) { if (RawCreateDirectoryA(n, sa)) return 1; if (!LATE(NtCreateFile)) return 0; { WIDE(BOOL); r = CreateDirectoryW(w, sa); DONE; } }
EXP BOOL WINAPI MoveFileExW(LPCWSTR n, LPCWSTR to, DWORD fl)
{
    UNICODE_STRING u, v; OATTR o, z; IOSB io; HANDLE h; LONG r; u32 *b; if (RawMoveFileExW(n, to, fl)) return 1; if (!to || (fl & MOVEFILE_DELAY_UNTIL_REBOOT) || !LATE(NtOpenFile) || !ntname(n, &u, &o, 0)) return 0; if (!ntname(to, &v, &z, 0)) { ntfree(&u); return 0; }
    r = NtOpenFile(&h, DELETE | SYNCHRONIZE, &o, &io, 7, 0x204020);
    if (r >= 0) { b = HeapAlloc(GetProcessHeap(), 8, 24 + v.Length); if (b) { b[0] = fl & 1; b[4] = v.Length; RtlMoveMemory(b + 5, v.Buffer, v.Length); r = NtSetInformationFile(h, &io, b, 24 + v.Length, 10); HeapFree(GetProcessHeap(), 0, b); } else r = 0xC0000017; CloseHandle(h); }
    ntfree(&u); ntfree(&v); return ntsay(r);
}
EXP BOOL WINAPI MoveFileExA(LPCSTR n, LPCSTR to, DWORD fl) { if (RawMoveFileExA(n, to, fl)) return 1; if (!LATE(NtOpenFile) || !to) return 0; { WCHAR *v = a2w(to); WIDE(BOOL); r = MoveFileExW(w, v, fl); e = GetLastError(); HeapFree(GetProcessHeap(), 0, v); SetLastError(e); DONE; } }
static HANDLE byid(LONG (WINAPI *f)(HANDLE*, u32, OATTR*, u64*), DWORD a, BOOL inh, u64 pid, u64 tid) { OATTR o = { sizeof o, 0, 0, inh ? 2 : 0, 0, 0 }; u64 id[2]; HANDLE h = 0; id[0] = pid; id[1] = tid; return ntsay(f(&h, a, &o, id)) ? h : 0; }
EXP HANDLE WINAPI OpenProcess(DWORD a, BOOL inh, DWORD id) { HANDLE h = RawOpenProcess(a, inh, id); return h || !LATE(NtOpenProcess) ? h : byid(NtOpenProcess, a, inh, id, 0); }
EXP HANDLE WINAPI OpenThread(DWORD a, BOOL inh, DWORD id) { HANDLE h = RawOpenThread(a, inh, id); return h || !LATE(NtOpenThread) ? h : byid(NtOpenThread, a, inh, 0, id); }
