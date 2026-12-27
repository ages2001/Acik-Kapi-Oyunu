/*
 * rexnls.c - RetroExtender: REXNLS.DLL, the languages and countries of today
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Windows NT 3.1 knows 40 languages, by number only, and the questions of 1993
 * about them; Windows 95 a hundred.  Programs of today ask by name ("tr-TR"),
 * compare with CompareStringEx, want the country's code, the first day of the
 * week, the calendar's shortest day names, a Unicode string in its composed form.
 * This DLL is Wine 11.0's kernelbase/locale.c (LGPL 2.1 or later) with its data
 * - locale.nls and sortdefault.nls made from the Unicode CLDR and the published
 * weight tables, the tables for normalization - as resources.  REXSHIM hands
 * the functions the system does not have on to it (shimapi65.c); it gives its
 * answers for every language, installed or not, as Windows does since Vista.
 *
 * The user's own settings (HKCU\Control Panel\International) count for the
 * user's language as they do in the system.
 *
 * src/wine/rexnls.patch: the names of countries, which Wine leaves out, and the
 * user's country where nobody set one (the language's).
 */
#include "locale.c"

typedef LCID (WINAPI *PGETLCID)(void);
BOOL WINAPI rexnls_init( HMODULE module )
{
    HMODULE k = GetModuleHandleA( "KERNEL32.DLL" );
    PGETLCID s = (PGETLCID)GetProcAddress( k, "GetSystemDefaultLCID" ), u = (PGETLCID)GetProcAddress( k, "GetUserDefaultLCID" );
    SIZE_T size;

    kernelbase_handle = module;
    load_locale_nls();
    load_sortdefault_nls();
    if (!locale_sorts) return FALSE;
    system_lcid = s ? s() : 0x409;
    if (!(system_locale = NlsValidateLocale( &system_lcid, 0 ))) { system_lcid = 0x409; system_locale = NlsValidateLocale( &system_lcid, 0 ); }
    user_lcid = u ? u() : system_lcid;
    if (!(user_locale = NlsValidateLocale( &user_lcid, 0 ))) { user_locale = system_locale; user_lcid = system_lcid; }
    user_lcid = user_locale->ilanguage;
    NtGetNlsSectionPtr( 12, NormalizationC, NULL, (void **)&norm_info, &size );
    if (RegOpenKeyExW( HKEY_CURRENT_USER, L"Control Panel\\International", 0, KEY_READ | KEY_WRITE, &intl_key ))
        if (RegOpenKeyExW( HKEY_CURRENT_USER, L"Control Panel\\International", 0, KEY_READ, &intl_key )) intl_key = 0;
    if (RegOpenKeyExW( HKEY_LOCAL_MACHINE, L"System\\CurrentControlSet\\Control\\Nls", 0, KEY_READ, &nls_key )) nls_key = 0;
    current_locale_sort = get_language_sort( LOCALE_NAME_USER_DEFAULT );
    return TRUE;
}
