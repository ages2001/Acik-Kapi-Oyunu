/*
 * rexdlls.h - RetroExtender: DLLs REXSHIM (or an older system DLL) stands in for
 * by ages2001
 *
 * One list for the three places that need it: REXSETUP / REXLDR rename the
 * import descriptors of an image at install time, and REXCORE answers
 * LoadLibrary for the same names at run time (delay-load helpers that are
 * not in the PE delay-import directory, programs that probe for a DLL).
 */
#ifndef REXDLLS_H
#define REXDLLS_H

/*
 * Whole DLLs that are absent on older Windows and must be redirected to REXSHIM
 * as a unit (REXSHIM exports their functions).  REXLDR/REXSETUP apply these
 * with rexpe_redirect_dll.  Each pair is {missing-dll, replacement}.
 */
static const char *const REX_MISSING_DLLS[][2] = {
    { "dwmapi.dll",  "REXSHIM.DLL" },   /* Vista+: absent on XP and older   */
    { "uxtheme.dll", "REXSHIM.DLL" },   /* XP+: absent on 2000 and older    */
    { "ncrypt.dll",  "REXSHIM.DLL" },   /* Vista+ CNG key storage           */
    { "bcrypt.dll",  "REXSHIM.DLL" },   /* Vista+ CNG primitives (RNG, hash) */
    { "ktmw32.dll",  "REXSHIM.DLL" },   /* Vista+ Kernel Transaction Manager */
    { "propsys.dll", "REXSHIM.DLL" },   /* Vista+ property system            */
    { "loadperf.dll", "REXSHIM.DLL" },  /* NT 4.0+: names of counters        */
    { "shfolder.dll", "REXSHIM.DLL" },  /* SHGetFolderPath: IE 5+, Windows 2000+ */
    { "avrt.dll",    "REXSHIM.DLL" },   /* Vista+ MMCSS                      */
    { "credui.dll",  "REXSHIM.DLL" },   /* XP+ credential UI                 */
    { "d3d11.dll",   "REXSHIM.DLL" },   /* Vista+ (WDDM): "unsupported"      */
    { "dxgi.dll",    "REXSHIM.DLL" },   /* Vista+ (WDDM): "unsupported"      */
    { "api-ms-win-core-winrt-l1-1-0.dll",        "REXSHIM.DLL" },   /* Win8+ */
    { "api-ms-win-core-winrt-string-l1-1-0.dll", "REXSHIM.DLL" },   /* Win8+ */
    /* absent on NT 3.x and/or Windows 95 RTM (and 98 for some) */
    { "shlwapi.dll",  "REXSHIM.DLL" }, { "crypt32.dll",  "REXSHIM.DLL" },
    { "wintrust.dll", "REXSHIM.DLL" }, { "wininet.dll",  "REXSHIM.DLL" },
    { "usp10.dll",    "REXSHIM.DLL" }, { "iphlpapi.dll", "REXSHIM.DLL" },
    { "dnsapi.dll",   "REXSHIM.DLL" }, { "userenv.dll",  "REXSHIM.DLL" },
    { "secur32.dll",  "REXSHIM.DLL" }, { "msimg32.dll",  "REXSHIM.DLL" },
    { "hid.dll",      "REXSHIM.DLL" }, { "wtsapi32.dll", "REXSHIM.DLL" },
    { "oleacc.dll",   "REXSHIM.DLL" }, { "dbghelp.dll",  "REXSHIM.DLL" },
    { "setupapi.dll", "REXSHIM.DLL" }, { "imm32.dll",    "REXSHIM.DLL" },
    { "psapi.dll",    "REXSHIM.DLL" }, { "dhcpcsvc.dll", "REXSHIM.DLL" }, { "msi.dll",      "REXSHIM.DLL" },
    { "ole32.dll",    "REXSHIM.DLL" }, { "oleaut32.dll", "REXSHIM.DLL" },
    { "oledlg.dll",   "REXSHIM.DLL" },   /* the OLE dialogs: NT 3.1 has no OLE 2 */
    { "powrprof.dll", "REXSHIM.DLL" },   /* power management: Windows 2000+ (shimapi35.c) */
    { "winhttp.dll",  "REXSHIM.DLL" },   /* proxy settings: Windows 2000 SP3+ (shimapi35.c) */
    { "uiautomationcore.dll", "REXSHIM.DLL" }, { "pdh.dll", "REXSHIM.DLL" },   /* shimapi37.c */
    { "cryptui.dll",  "REXSHIM.DLL" }, { "mf.dll", "REXSHIM.DLL" },
    { "mfplat.dll",   "REXSHIM.DLL" }, { "mfreadwrite.dll", "REXSHIM.DLL" },
    { "mmdevapi.dll", "REXSHIM.DLL" },
    { "msacm32.dll",  "REXSHIM.DLL" },   /* the ACM: NT 3.1 has none (shimapi54.c) */
    { "avifil32.dll", "REXSHIM.DLL" },   /* AVIFile: NT 3.1 has none */
    { "wmvcore.dll",  "REXSHIM.DLL" },   /* Windows Media Format: before WMP 9 (shimapi54.c) */
    { "wldap32.dll",  "REXSHIM.DLL" },   /* LDAP client: not on NT 3.x / 95 (shimapi55.c) */
    { "aclui.dll",    "REXSHIM.DLL" },   /* security editor: Windows 2000+ (shimapi78.c) */
    { "mspatcha.dll", "REXSHIM.DLL" }, { "sxs.dll", "REXSHIM.DLL" }, { "apphelp.dll", "REXSHIM.DLL" },
    /* ReactOS's NT 6 helpers its own DLLs import (msi.dll) */
    { "kernel32_vista.dll", "REXSHIM.DLL" }, { "advapi32_vista.dll", "REXSHIM.DLL" },
    { "urlmon.dll",   "REXSHIM.DLL" },   /* URL monikers: IE 3+, not on NT 3.x (shimapi78.c) */
    /* the rest of REXNET.DLL's (shimapi182.c): SSPI under its other names, certificate retrieval */
    { "schannel.dll", "REXSHIM.DLL" }, { "security.dll", "REXSHIM.DLL" }, { "sspicli.dll", "REXSHIM.DLL" },
    { "cryptnet.dll", "REXSHIM.DLL" }, { "normaliz.dll", "REXSHIM.DLL" },
    { "winsta.dll",   "REXSHIM.DLL" }    /* Terminal Services: NT 4.0 TSE / 2000+ (shimapi78.c) */
};

/* DLLs served by another DLL when absent - used only where the replacement
 * exists: Winsock 2 -> Winsock 1.1 (the Winsock 2-only names are redirected to
 * REXSHIM first); DirectWrite (Windows 7+) -> REXDW.DLL, RetroExtender's build
 * of Wine's dwrite with FreeType, when the package carries it
 * (tools/mkdwrite.sh, mkpkg.py --dwrite; docs/DIRECTWRITE.md); DirectX ->
 * REXDX.DLL (src/dx), for programs that load it at run time (an import goes
 * to REXSHIM's entry points, shimapi120.c, which call it) */
static const char *const REX_ALT_DLLS[][2] = {
    { "ws2_32.dll", "WSOCK32.DLL" },
    { "dwrite.dll", "REXDW.DLL" },
    { "d3d9.dll",   "REXDX.DLL" }, { "d3d8.dll",    "REXDX.DLL" }, { "ddraw.dll",  "REXDX.DLL" },
    { "dsound.dll", "REXDX.DLL" }, { "dinput8.dll", "REXDX.DLL" }, { "dinput.dll", "REXDX.DLL" }
};
#define REX_ALT_DLL_COUNT (int)(sizeof(REX_ALT_DLLS)/sizeof(REX_ALT_DLLS[0]))
#define REX_MISSING_DLL_COUNT (int)(sizeof(REX_MISSING_DLLS)/sizeof(REX_MISSING_DLLS[0]))

#endif /* REXDLLS_H */
