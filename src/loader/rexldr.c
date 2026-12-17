/*
 * rexldr.c - REXLDR.EXE : the RetroExtender launcher
 * by ages2001
 *
 * REXLDR <target.exe> [arguments...]
 *
 * It reads the per-application profile <target>.RXP, makes sure a patched twin
 * of the target exists under a "_REX" sub-folder (import-redirected to
 * REXSHIM.DLL, optionally force-loading REXCORE.DLL), deploys the runtime DLLs
 * beside it, then launches the twin with REX_PROFILE pointing at the profile.
 *
 * A shortcut created by REXSETUP can point straight at the patched twin, but
 * REXLDR is handy for launching anything on demand and for re-patching after
 * the user edits a profile.
 */
#include <windows.h>
#include "rex.h"
#include "rexini.h"
#include "rexstr.h"
#include "rexapis.h"
#include "rexuniapis.h"
#include "../core/rexpe.h"
#include "rexhost.h"
#include "rexcorel.h"
#include "rexbulk.h"

static void die(const char *msg)
{
    MessageBoxA(NULL, msg, REX_NAME " - REXLDR", MB_ICONERROR | MB_OK);
    ExitProcess(1);
}

/* Is 'a' present and at least as new as 'b'?  A missing 'a' is never newer
 * (so the caller rebuilds it); a present 'a' with a missing 'b' counts as up
 * to date. */
static int file_newer(const char *a, const char *b)
{
    WIN32_FIND_DATAA fa, fb;
    HANDLE ha, hb; int r;
    ha = FindFirstFileA(a, &fa);
    if (ha == INVALID_HANDLE_VALUE) return 0;          /* 'a' absent -> rebuild */
    hb = FindFirstFileA(b, &fb);
    if (hb == INVALID_HANDLE_VALUE) { FindClose(ha); return 1; }
    r = CompareFileTime(&fa.ftLastWriteTime, &fb.ftLastWriteTime) >= 0;
    FindClose(ha); FindClose(hb);
    return r;
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show)
{
    char self[MAX_PATH], instdir[MAX_PATH];
    char target[MAX_PATH], targdir[MAX_PATH], base[MAX_PATH];
    char twindir[MAX_PATH], twin[MAX_PATH], profile[MAX_PATH];
    char shimsrc[MAX_PATH], shimdst[MAX_PATH], coresrc[MAX_PATH], coredst[MAX_PATH];
    char cmd[2048];
    const char *args;
    rex_ini *ini = NULL;
    int force_core = 0, auto_redir = 1, uni_redir = -1;
    rex_tier_t tier;
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    (void)prev; (void)show;

    GetModuleFileNameA(NULL, self, MAX_PATH);
    rex_dirname(self, instdir, MAX_PATH);

    /* --- split the command line into <target> and the remaining args --- */
    {
        char *p = cmdline; char *t = target; int q = 0;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '"') { q = 1; p++; }
        while (*p && (q ? *p != '"' : (*p != ' ' && *p != '\t')))
            *t++ = *p++;
        *t = '\0';
        if (q && *p == '"') p++;
        while (*p == ' ' || *p == '\t') p++;
        args = p;
    }
    if (target[0] == '\0')
        die("Usage: REXLDR <target.exe> [arguments]\n\nNo target was given.");

    /* resolve to a full path */
    {
        char *fp;
        if (GetFullPathNameA(target, MAX_PATH, targdir, &fp) == 0)
            die("Cannot resolve the target path.");
        rex_strlcpy(target, targdir, MAX_PATH);
    }
    rex_dirname(target, targdir, MAX_PATH);
    rex_strlcpy(base, rex_basename(target), MAX_PATH);

    /* profile <target>.RXP */
    rex_replace_ext(target, REX_PROFILE_EXT, profile, MAX_PATH);
    ini = rex_ini_load(profile);
    if (ini) {
        force_core  = rex_ini_get_bool(ini, REX_PROFILE_SECTION, "ForceCore", 0);
        auto_redir  = rex_ini_get_bool(ini, REX_PROFILE_SECTION, "AutoRedirect", 1);
        uni_redir   = (int)rex_ini_get_long(ini, REX_PROFILE_SECTION, "UniRedirect", -1);
    }
    /* UniRedirect: explicit 0/1, or auto (-1) => on only for the Win9x host */
    tier = rex_detect_tier();
    if (uni_redir < 0) uni_redir = (tier == REX_TIER_WIN9X);

    /* twin path  <targdir>\_REX\<base> */
    rex_path_join(targdir, "_REX", twindir, MAX_PATH);
    CreateDirectoryA(twindir, NULL);
    rex_path_join(twindir, base, twin, MAX_PATH);

    /* deploy runtime DLLs next to the twin */
    rex_path_join(instdir, "REXSHIM.DLL", shimsrc, MAX_PATH);
    rex_path_join(twindir, "REXSHIM.DLL", shimdst, MAX_PATH);
    CopyFileA(shimsrc, shimdst, FALSE);
    if (force_core) {
        rex_path_join(instdir, "REXCORE.DLL", coresrc, MAX_PATH);
        rex_path_join(twindir, "REXCORE.DLL", coredst, MAX_PATH);
        CopyFileA(coresrc, coredst, FALSE);
    }

    /* (re)patch the twin if missing or stale */
    if (!file_newer(twin, target)) {
        int nredir = 0; char err[160]; int rc;
        char listbuf[4096];
        rexpe_group grp[4]; int ng = 0;
        static const char *vec[256];

        if (force_core) {   /* version spoof + dynamic fallback through REXCORE */
            grp[ng].dll = "REXCORE.DLL"; grp[ng].names = REX_CORE_APIS; grp[ng].n = REX_CORE_API_COUNT;
            grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
        }
        /* REXSHIM (auto list, or an explicit "Redirect=" list) */
        if (auto_redir) {
            /* auto list: only what this host lacks */
            grp[ng].dll = "REXSHIM.DLL"; grp[ng].names = REX_SHIM_APIS; grp[ng].n = REX_SHIM_API_COUNT;
            grp[ng].keep = rexh_lacks; grp[ng].ctx = NULL; ng++;
            grp[ng].dll = "REXSHIM.DLL"; grp[ng].names = REX_BULK_APIS; grp[ng].n = REX_BULK_API_COUNT;
            grp[ng].keep = rexh_lacks; grp[ng].ctx = REXH_BULK; ng++; /* generated "not available" functions */
        } else {
            const char *v = rex_ini_get(ini, REX_PROFILE_SECTION, "Redirect", "");
            char *tok; int c = 0;
            rex_strlcpy(listbuf, v, sizeof listbuf);
            for (tok = listbuf; *tok; ) {
                while (*tok==' '||*tok==','||*tok=='\t') *tok++ = '\0';
                if (!*tok) break;
                if (c < 256) vec[c++] = tok;
                while (*tok && *tok!=' ' && *tok!=',' && *tok!='\t') tok++;
            }
            /* explicit list: the profile author asked for these, always */
            grp[ng].dll = "REXSHIM.DLL"; grp[ng].names = vec; grp[ng].n = c;
            grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
        }
        /* group 1: REXUNI *W layer (Win9x), deploying the DLL beside the twin */
        if (uni_redir) {
            char unisrc[MAX_PATH], unidst[MAX_PATH];
            rex_path_join(instdir, "REXUNI.DLL", unisrc, MAX_PATH);
            rex_path_join(twindir, "REXUNI.DLL", unidst, MAX_PATH);
            CopyFileA(unisrc, unidst, FALSE);
            grp[ng].dll = "REXUNI.DLL"; grp[ng].names = REX_UNI_APIS; grp[ng].n = REX_UNI_API_COUNT;
            grp[ng].keep = NULL; grp[ng].ctx = NULL; ng++;
        }

        /* one pass: every group plus whole-DLL renames for DLLs the host
         * lacks, all in a single new section */
        {
            const char *ren[64][2]; int nr = 0, nrn = 0, d, ma, mi, ch;
            for (d = 0; auto_redir && d < REX_MISSING_DLL_COUNT && nr < 62; d++)
                if (!rexh_has_dll(REX_MISSING_DLLS[d][0])) {
                    ren[nr][0] = REX_MISSING_DLLS[d][0]; ren[nr][1] = REX_MISSING_DLLS[d][1]; nr++;
                }
            for (d = 0; auto_redir && d < REX_ALT_DLL_COUNT && nr < 63; d++)
                if (!rexh_has_dll(REX_ALT_DLLS[d][0]) && rexh_has_dll(REX_ALT_DLLS[d][1])) {
                    ren[nr][0] = REX_ALT_DLLS[d][0]; ren[nr][1] = REX_ALT_DLLS[d][1]; nr++;
                }
            if (auto_redir && nr < 64 && !rexh_has_dll("api-ms-win-core-synch-l1-1-0.dll")) {
                ren[nr][0] = "api-ms-win-core-*"; ren[nr][1] = "KERNEL32.DLL"; nr++;
            }
            {   /* NT 3.1 binds by FirstThunk: rebuilt import table (see rexpe.c) */
                const char *ir = rex_ini_get(ini, REX_PROFILE_SECTION, "IatRelocate", "auto");
                rexpe_set_iatrel((*ir == '1') || ((*ir == 'a' || *ir == 'A') && tier == REX_TIER_NT31));
            }
            rc = rexpe_patch_ex(target, twin, grp, ng, (const char *const (*)[2])ren, nr,
                                &nredir, &nrn, err, sizeof err);
            if (rc != REXPE_OK && rc != REXPE_ERR_NOTFOUND) {
                char m[256];
                wsprintfA(m, "Could not prepare the application:\n%s\n(%s)",
                          rexpe_strerror(rc), err);
                die(m);
            }
            if (rc == REXPE_ERR_NOTFOUND)       /* nothing to redirect: run as-is */
                CopyFileA(target, twin, FALSE);
            rexh_subsys_max(&ma, &mi);          /* e.g. 5.01 -> 5.00 on 2000 */
            rexpe_lower_subsystem(twin, ma, mi, &ch);
            if (!(GetVersion() & 0x80000000UL) && LOBYTE(LOWORD(GetVersion())) < 4)
                rexpe_one_language(twin, GetUserDefaultLangID(), &ch);      /* NT 3.x resource search, see rexpe.c */
        }
    }

    /* environment + launch */
    SetEnvironmentVariableA("REX_PROFILE", profile);
    if (args && *args) wsprintfA(cmd, "\"%s\" %s", twin, args);
    else               wsprintfA(cmd, "\"%s\"", twin);

    ZeroMemory(&si, sizeof si); si.cb = sizeof si;
    ZeroMemory(&pi, sizeof pi);
    /* twin as lpApplicationName: NT 3.1's CreateProcess does not unquote argv[0] */
    if (!CreateProcessA(twin, cmd, NULL, NULL, FALSE, 0, NULL, twindir, &si, &pi))
        die("Failed to start the patched application.");
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    if (ini) rex_ini_free(ini);
    return 0;
}
