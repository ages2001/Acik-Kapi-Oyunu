/*
 * rexnls.h - RetroExtender: names for REXNLS.DLL, in front of every source of it
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's modules call the registry in UTF-16, the heap and the critical sections
 * of NTDLL.  REXNLS.DLL runs where these are not (Windows 95/98: the wide
 * registry functions only fail there; NTDLL has next to nothing), so they get
 * the forms of rexnls2.c.
 */
#ifndef REXNLS_H
#define REXNLS_H
#define RegOpenKeyExW nls_RegOpenKeyExW
#define RegCreateKeyExW nls_RegCreateKeyExW
#define RegQueryValueExW nls_RegQueryValueExW
#define RegSetValueExW nls_RegSetValueExW
#define RegSetKeyValueW nls_RegSetKeyValueW
#define RegEnumValueW nls_RegEnumValueW
#define RegEnumKeyExW nls_RegEnumKeyExW
#define RtlAllocateHeap nls_HeapAlloc
#define RtlReAllocateHeap nls_HeapReAlloc
#define RtlFreeHeap nls_HeapFree
#define RtlEnterCriticalSection nls_Enter
#define RtlLeaveCriticalSection nls_Leave
#define RtlNtStatusToDosError nls_DosError
#define RtlInitUnicodeString nls_InitUnicodeString
#define RtlGUIDFromString nls_GUIDFromString
#define NtGetNlsSectionPtr nls_Section
#define RtlGetLocaleFileMappingAddress nls_LocaleFile
#define GetEnvironmentVariableW nls_GetEnvironmentVariableW
#define LoadStringW nls_LoadStringW
#define NtUnmapViewOfSection nls_Unmap
#define NtQueryDefaultLocale nls_DefaultLocale
/* only called by functions that are not exported (messages, time zones, MUI files): not wanted from the system */
#define RegLoadMUIStringW nls_no7
#define LoadLibraryExW nls_no3
#define FindResourceW nls_no3a
#define GetModuleHandleW nls_no1
#define FreeLibrary nls_no1a
#ifdef REXNLS_NTDLL                             /* (ntdll/locale.c has one of its own, for its file) */
#undef RtlGetLocaleFileMappingAddress
#define NtInitializeNlsFiles nls_Section0
#endif
/* functions of the module's own that others here want from the system */
#define MultiByteToWideChar kb_MultiByteToWideChar
#define WideCharToMultiByte kb_WideCharToMultiByte
#endif
