/*
 * shimapi210.c - RetroExtender shim, batch 210: the C functions of NTDLL.DLL
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * NTDLL.DLL carries a small C run time for the programs and drivers that have
 * no other.  Windows NT 3.1's has a dozen of its functions, Windows 95 / 98's
 * none; Chrome, the Windows App SDK and small tools are bound to it ("The
 * procedure entry point _wcsnicmp could not be located in the dynamic link
 * library ntdll.dll", measured on Windows NT 3.1 with Wine's own tests).  Each
 * goes on to the same function of the program's MSVCRT.DLL, or of CRTDLL.DLL,
 * which every Windows NT and 95 has; the first call looks it up.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"
#include "rexlegacy.h"

#ifndef REXAPI
#define REXAPI
#endif

void rexsh_trace(const char *what, const char *detail, DWORD a, DWORD b);

/* a function none of them has ends the program with the loader's own error */
PVOID __cdecl rexsh_crtfn(const char *name)
{
    static const char *const D[] = { "RXMSVCRT.DLL", "MSVCRT.DLL", "CRTDLL.DLL" }; int i; HMODULE m; PVOID p;
    for (i = 0; i < 3; i++) if ((m = GetModuleHandleA(D[i])) != NULL && (p = (PVOID)GetProcAddress(m, name)) != NULL) return p;
    for (i = 1; i < 3; i++) if ((m = LoadLibraryA(D[i])) != NULL && (p = (PVOID)GetProcAddress(m, name)) != NULL) return p;
    rexsh_trace("no C function", name, 0, 0);
    ExitProcess(0xC0000139UL);                                                        /* STATUS_ENTRYPOINT_NOT_FOUND */
    return NULL;
}

#ifdef _WIN64                                                                         /* (Windows XP x64's NTDLL has them all) */
#define F210(n) REXAPI void rexc_##n(void) { ExitProcess(0xC0000139UL); }
#elif defined(__WATCOMC__)
#define F210(n) static const char s_##n[] = #n; static void __cdecl first_##n(void); static PVOID p_##n = (PVOID)first_##n; \
    void __cdecl rexc_##n(void); \
    __declspec(naked) static void __cdecl first_##n(void) { __asm { push offset s_##n } __asm { call rexsh_crtfn } __asm { add esp, 4 } __asm { mov p_##n, eax } __asm { jmp eax } } \
    __declspec(naked) void __cdecl rexc_##n(void) { __asm { jmp dword ptr p_##n } }
#else
#define F210(n) extern void rexc_##n(void); \
    __asm__(".data\n\t.align 4\np_210" #n ":\t.long f_210" #n "\ns_210" #n ":\t.asciz \"" #n "\"\n.text\nf_210" #n ":\n\tpushl $s_210" #n "\n\tcall _rexsh_crtfn\n\taddl $4, %esp\n" \
            "\tmovl %eax, p_210" #n "\n\tjmp *%eax\n\t.globl _rexc_" #n "\n_rexc_" #n ":\n\tjmp *p_210" #n "\n");
#endif

F210(_CIcos) F210(_CIlog) F210(_CIpow) F210(_CIsin) F210(_CIsqrt) F210(__isascii) F210(__iscsym) F210(__iscsymf) F210(__toascii)
F210(_atoi64) F210(_errno) F210(_ftol) F210(_i64toa) F210(_i64tow) F210(_itoa) F210(_itow) F210(_lfind)
F210(_ltoa) F210(_ltow) F210(_memccpy) F210(_memicmp) F210(_setjmp) F210(_snprintf) F210(_snscanf_s) F210(_snwprintf)
F210(_snwscanf_s) F210(_splitpath) F210(_strcmpi) F210(_stricmp) F210(_strlwr) F210(_strnicmp) F210(_strupr) F210(_swprintf)
F210(_tolower) F210(_toupper) F210(_ui64toa) F210(_ui64tow) F210(_ultoa) F210(_ultow) F210(_vsnprintf) F210(_vsnwprintf)
F210(_vswprintf) F210(_wcsicmp) F210(_wcslwr) F210(_wcsnicmp) F210(_wcsupr) F210(_wtoi) F210(_wtoi64) F210(_wtol) F210(abs)
F210(atan) F210(atan2) F210(atoi) F210(atol) F210(bsearch) F210(ceil) F210(cos) F210(fabs) F210(floor) F210(isalnum)
F210(isalpha) F210(iscntrl) F210(isdigit) F210(isgraph) F210(islower) F210(isprint) F210(ispunct) F210(isspace) F210(isupper)
F210(iswalnum) F210(iswalpha) F210(iswascii) F210(iswctype) F210(iswdigit) F210(iswgraph) F210(iswlower) F210(iswprint)
F210(iswspace) F210(iswxdigit) F210(isxdigit) F210(labs) F210(log) F210(longjmp) F210(mbstowcs) F210(memchr) F210(memcmp)
F210(memcpy) F210(memmove) F210(memset) F210(pow) F210(qsort) F210(sin) F210(sprintf) F210(sqrt) F210(sscanf) F210(strcat)
F210(strchr) F210(strcmp) F210(strcpy) F210(strcspn) F210(strlen) F210(strncat) F210(strncmp) F210(strncpy) F210(strpbrk)
F210(strrchr) F210(strspn) F210(strstr) F210(strtol) F210(strtoul) F210(swprintf) F210(tan) F210(tolower) F210(toupper)
F210(towlower) F210(towupper) F210(vsprintf) F210(wcscat) F210(wcschr) F210(wcscmp) F210(wcscpy) F210(wcscspn) F210(wcslen)
F210(wcsncat) F210(wcsncmp) F210(wcsncpy) F210(wcspbrk) F210(wcsrchr) F210(wcsspn) F210(wcsstr) F210(wcstok) F210(wcstol)
F210(wcstombs) F210(wcstoul)

/* The C functions REXSHIM has (this file and shimapi209.c), in the order of
 * their letters.  A program that looks for one of them in a DLL of its own - a
 * plug-in without its "log" - must not be given these; REXCORE's
 * GetProcAddress asks here (they are there for NTDLL, MSVCRT and CRTDLL). */
static const char *const CNAME[] = {
    "??_U@YAPAXI@Z", "??_V@YAXPAX@Z", "_CIcos", "_CIlog", "_CIpow", "_CIsin", "_CIsqrt", "__CxxFrameHandler3", "___mb_cur_max_func",
    "__isascii", "__iscsym", "__iscsymf", "__toascii", "_aligned_free", "_aligned_malloc", "_aligned_msize", "_aligned_offset_malloc",
    "_aligned_offset_realloc", "_aligned_realloc", "_aligned_recalloc", "_atoi64", "_chsize_s", "_configthreadlocale", "_controlfp_s",
    "_cputws", "_difftime32", "_difftime64", "_dupenv_s", "_errno", "_except_handler4_common", "_fstat64", "_ftime64", "_ftime64_s",
    "_ftol", "_ftol2", "_ftol2_sse", "_futime64", "_get_doserrno", "_get_errno", "_getwch", "_getwche", "_gmtime32", "_gmtime32_s",
    "_gmtime64", "_gmtime64_s", "_i64toa", "_i64toa_s", "_i64tow", "_i64tow_s", "_initterm_e", "_itoa", "_itoa_s", "_itow", "_itow_s",
    "_lfind", "_localtime32", "_localtime32_s", "_localtime64", "_localtime64_s", "_ltoa", "_ltoa_s", "_ltow", "_ltow_s", "_makepath_s",
    "_memccpy", "_memicmp", "_mkgmtime32", "_mkgmtime64", "_mktime32", "_mktime64", "_putenv_s", "_putwch", "_scprintf", "_scwprintf",
    "_set_errno", "_setjmp", "_snprintf", "_snprintf_s", "_snscanf_s", "_snwprintf", "_snwprintf_s", "_snwscanf_s", "_sopen_s",
    "_splitpath", "_splitpath_s", "_stat64", "_strcmpi", "_stricmp", "_strlwr", "_strlwr_s", "_strnicmp", "_strnset_s", "_strset_s",
    "_strtoi64", "_strtoui64", "_strupr", "_strupr_s", "_swprintf", "_time32", "_time64", "_tolower", "_toupper", "_ui64toa", "_ui64toa_s",
    "_ui64tow", "_ui64tow_s", "_ultoa", "_ultoa_s", "_ultow", "_ultow_s", "_utime64", "_vscprintf", "_vscwprintf", "_vsnprintf",
    "_vsnprintf_s", "_vsnwprintf", "_vsnwprintf_s", "_vswprintf", "_wcsicmp", "_wcslwr", "_wcslwr_s", "_wcsnicmp", "_wcsnset_s",
    "_wcsset_s", "_wcstoi64", "_wcstoui64", "_wcsupr", "_wcsupr_s", "_wdupenv_s", "_wfindfirst64", "_wfindnext64", "_wfopen_s",
    "_wfreopen_s", "_wgetenv_s", "_wmakepath_s", "_wputenv_s", "_wsopen_s", "_wsplitpath_s", "_wstat64", "_wtoi", "_wtoi64", "_wtol",
    "_wutime64", "abs", "atan", "atan2", "atoi", "atol", "bsearch", "bsearch_s", "ceil", "cos", "fabs", "floor", "fopen_s", "fprintf_s",
    "freopen_s", "fwprintf_s", "getenv_s", "isalnum", "isalpha", "iscntrl", "isdigit", "isgraph", "islower", "isprint", "ispunct",
    "isspace", "isupper", "iswalnum", "iswalpha", "iswascii", "iswctype", "iswdigit", "iswgraph", "iswlower", "iswprint", "iswspace",
    "iswxdigit", "isxdigit", "labs", "log", "longjmp", "mbstowcs", "mbstowcs_s", "memchr", "memcmp", "memcpy", "memcpy_s", "memmove",
    "memmove_s", "memset", "pow", "printf_s", "qsort", "qsort_s", "rand_s", "sin", "sprintf", "sprintf_s", "sqrt", "sscanf", "sscanf_s",
    "strcat", "strcat_s", "strchr", "strcmp", "strcpy", "strcpy_s", "strcspn", "strlen", "strncat", "strncat_s", "strncmp", "strncpy",
    "strncpy_s", "strnlen", "strpbrk", "strrchr", "strspn", "strstr", "strtok_s", "strtol", "strtoul", "swprintf", "swprintf_s",
    "swscanf_s", "tan", "tolower", "toupper", "towlower", "towupper", "vfprintf_s", "vfwprintf_s", "vprintf_s", "vsprintf", "vsprintf_s",
    "vswprintf_s", "vwprintf_s", "wcscat", "wcscat_s", "wcschr", "wcscmp", "wcscpy", "wcscpy_s", "wcscspn", "wcslen", "wcsncat",
    "wcsncat_s", "wcsncmp", "wcsncpy", "wcsncpy_s", "wcsnlen", "wcspbrk", "wcsrchr", "wcsspn", "wcsstr", "wcstok", "wcstok_s", "wcstol",
    "wcstombs", "wcstombs_s", "wcstoul", "wctomb_s", "wprintf_s"
};
REXAPI BOOL WINAPI rex_CName(LPCSTR n)
{
    int lo = 0, hi = (int)(sizeof CNAME / sizeof CNAME[0]), m, c;
    while (lo < hi) { m = (lo + hi) / 2; c = rexl_ncmp(n, CNAME[m]); if (!c) return TRUE; if (c < 0) hi = m; else lo = m + 1; }
    return FALSE;
}
