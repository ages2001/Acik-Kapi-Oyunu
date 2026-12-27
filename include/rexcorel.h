/*
 * rexcorel.h - RetroExtender: the names REXCORE.DLL always takes over
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Imports of these functions are bound to REXCORE.DLL on every host, even
 * where the system exports them: the system's version behaves differently
 * on some of the supported Windows versions (see docs/NT31-NOTES.md).
 * REXSETUP and REXLDR patch from this one list; src/core/exports.txt and
 * g_over[] in rexcore.c must carry the same names.
 */
#ifndef REXCOREL_H
#define REXCOREL_H

static const char *const REX_CORE_APIS[] = {
    "GetVersion", "GetVersionExA", "GetVersionExW", "GetProcAddress",
    "VerifyVersionInfoA", "VerifyVersionInfoW", "RtlGetVersion", "GetProductInfo",
    "CreateProcessW", "CreateProcessA", "WinExec", "SetUnhandledExceptionFilter",
    "GetKernelObjectSecurity", "GetSecurityInfo", "GetNamedSecurityInfoW",
    "LoadLibraryExA", "LoadLibraryExW", "LoadLibraryA", "LoadLibraryW", "GetModuleHandleA", "GetModuleHandleW", "FreeLibrary",
    "GetModuleFileNameA", "GetModuleFileNameW",      /* a program on a CD runs as a prepared copy (rexcd.h) */
    "MultiByteToWideChar", "WideCharToMultiByte",
    "CreateThread", "CreateRemoteThread", "VirtualAlloc", "VirtualProtect", "VirtualProtectEx",
    "CreateWindowExW", "CreateWindowExA",
    "GetEnvironmentVariableW", "GetEnvironmentVariableA",
    "RegQueryInfoKeyW", "RegQueryInfoKeyA",
    "RegQueryValueExW", "RegQueryValueExA",
    "RegEnumKeyExW", "RegEnumKeyExA",
    "RegEnumValueW", "RegEnumValueA",
    "RegCreateKeyExW", "RegCreateKeyExA",
    "RegOpenKeyExW", "RegOpenKeyExA", "RegOpenKeyW", "RegOpenKeyA",
    "CoCreateInstance", "CoGetClassObject",
    "ShellExecuteW", "ShellExecuteA", "ShellExecuteExW", "ShellExecuteExA",   /* "runas" where there is none */
};
#define REX_CORE_API_COUNT ((int)(sizeof REX_CORE_APIS / sizeof REX_CORE_APIS[0]))

/* Bound to REXCORE.DLL only where a program gets RetroExtender's common
 * controls while the system has older ones of its own (Windows 95, NT 4.0
 * before Internet Explorer: rexh_cc_split in rexhost.h): the window classes
 * of the two are kept apart there ("Two sets of common controls", rexcore.c). */
static const char *const REX_CC_APIS[] = {
    "RegisterClassW", "RegisterClassExW", "UnregisterClassW", "GetClassInfoA", "GetClassInfoW", "GetClassInfoExA", "GetClassInfoExW",
};
#define REX_CC_API_COUNT ((int)(sizeof REX_CC_APIS / sizeof REX_CC_APIS[0]))

#endif
