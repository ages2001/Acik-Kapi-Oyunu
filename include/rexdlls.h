/*
 * rexdlls.h - RetroExtender: DLLs REXSHIM (or an older system DLL) stands in for
 * by the Retro Driver Consortium (initial development: ages2001)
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
    { "shcore.dll",  "REXSHIM.DLL" },   /* Windows 8.1: resolution per monitor (shimapi205.c) */
    /* parts of Windows Vista and later that Chromium loads when it needs them (shimapi193.c) */
    { "wevtapi.dll", "REXSHIM.DLL" }, { "ndfapi.dll", "REXSHIM.DLL" }, { "tbs.dll", "REXSHIM.DLL" }, { "d3d12.dll", "REXSHIM.DLL" },
    { "dcomp.dll", "REXSHIM.DLL" }, { "winusb.dll", "REXSHIM.DLL" }, { "bthprops.cpl", "REXSHIM.DLL" }, { "esent.dll", "REXSHIM.DLL" },
    { "bcryptprimitives.dll", "REXSHIM.DLL" },   /* Windows 7: ProcessPrng (shimapi205.c) */
    { "pstorec.dll", "REXSHIM.DLL" },   /* IE 4+: the store for passwords (shimapi471.c) */
    { "rstrtmgr.dll", "REXSHIM.DLL" },  /* Vista+: Restart Manager (shimapi173.c) */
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
    { "api-ms-win-core-winrt-roparameterizediid-l1-1-0.dll", "REXSHIM.DLL" },   /* Win8+ (shimapi421.c) */
    { "api-ms-win-core-winrt-robuffer-l1-1-0.dll", "REXSHIM.DLL" },   /* Win8+ (the same) */
    /* absent on NT 3.x and/or Windows 95 RTM (and 98 for some) */
    { "shlwapi.dll",  "REXSHIM.DLL" }, { "crypt32.dll",  "REXSHIM.DLL" },
    { "wintrust.dll", "REXSHIM.DLL" }, { "wininet.dll",  "REXSHIM.DLL" },
    { "usp10.dll",    "REXSHIM.DLL" }, { "iphlpapi.dll", "REXSHIM.DLL" },
    { "dnsapi.dll",   "REXSHIM.DLL" }, { "userenv.dll",  "REXSHIM.DLL" },
    { "secur32.dll",  "REXSHIM.DLL" }, { "msimg32.dll",  "REXSHIM.DLL" },
    { "hid.dll",      "REXSHIM.DLL" }, { "wtsapi32.dll", "REXSHIM.DLL" },
    { "oleacc.dll",   "REXSHIM.DLL" }, { "dbghelp.dll",  "REXSHIM.DLL" },
    { "setupapi.dll", "REXSHIM.DLL" }, { "cfgmgr32.dll", "REXSHIM.DLL" }, { "imm32.dll",    "REXSHIM.DLL" },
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
    { "utildll.dll",  "REXSHIM.DLL" },   /* (Task Manager of XP: shimapi335.c) */
    { "winsta.dll",   "REXSHIM.DLL" },   /* Terminal Services: NT 4.0 TSE / 2000+ (shimapi78.c) */
    { "batmeter.dll",   "REXSHIM.DLL" },   /* Terminal Services: NT 4.0 TSE / 2000+ (shimapi78.c) */
    /* shimapi171.c: font embedding, directory services, dial-up networking, tracing, file protection */
    { "t2embed.dll",  "REXSHIM.DLL" }, { "ntdsapi.dll",  "REXSHIM.DLL" }, { "activeds.dll", "REXSHIM.DLL" },
    { "rasdlg.dll",   "REXSHIM.DLL" }, { "rasapi32.dll", "REXSHIM.DLL" }, { "mprapi.dll",   "REXSHIM.DLL" },
    { "rtutils.dll",  "REXSHIM.DLL" }, { "snmpapi.dll",  "REXSHIM.DLL" }, { "sfc.dll",      "REXSHIM.DLL" }, { "sfc_os.dll", "REXSHIM.DLL" }
};

/* DLLs of later systems a program can only be bound to: its import table (or
 * its delay-import table) names them, and it would not start without them.
 * REXLDR and REXSETUP lead such an import to REXSHIM, whose functions compute
 * what can be computed and say otherwise that the device or service is not
 * there (shimapi215.c, the generated stubs).  A program that loads one of them
 * at run time to see whether it is there is told that it is not. */
static const char *const REX_ABSENT_DLLS[] = {
    "d3d12.dll", "d2d1.dll", "dxva2.dll", "dcomp.dll", "evr.dll", "mfplay.dll", "d3dcompiler_47.dll", "wevtapi.dll", "bthprops.cpl", "bluetoothapis.dll",
    "winusb.dll", "winscard.dll", "tbs.dll", "esent.dll", "ndfapi.dll", "ninput.dll", "httpapi.dll", "fltlib.dll", "ksuser.dll", "newdev.dll", "tdh.dll",
    "vssapi.dll", "dbgeng.dll", "rometadata.dll", "wintypes.dll", "ext-ms-win-windowing-internal-l1-1-0.dll", "wlanapi.dll", "webauthn.dll", "virtdisk.dll",
    "msctf.dll", "magnification.dll", "mscms.dll", "wer.dll", "wscapi.dll", "fwpuclnt.dll", "ntdsapi.dll", "dsuiext.dll", "netshell.dll", "p2p.dll",
    "wsdapi.dll", "wcmapi.dll", "qwave.dll", "vdmdbg.dll", "sfc.dll", "srclient.dll", "resutils.dll", "clusapi.dll", "mprapi.dll", "rasdlg.dll", "slc.dll",
    "slwga.dll", "sppc.dll", "wdscore.dll", "websocket.dll", "windowscodecsext.dll", "xpsprint.dll", "xpsservices.dll", "prntvpt.dll", "sensapi.dll"
};
#define REX_ABSENT_COUNT (int)(sizeof(REX_ABSENT_DLLS)/sizeof(REX_ABSENT_DLLS[0]))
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
    /* parts of ADVAPI32 and KERNEL32 that have DLLs of their own since Windows 7 */
    { "cryptsp.dll", "ADVAPI32.DLL" }, { "cryptbase.dll", "ADVAPI32.DLL" }, { "sechost.dll", "ADVAPI32.DLL" }, { "kernelbase.dll", "KERNEL32.DLL" },
    { "d3d9.dll",   "REXDX.DLL" }, { "d3d8.dll",    "REXDX.DLL" }, { "ddraw.dll",  "REXDX.DLL" },
    { "dsound.dll", "REXDX.DLL" }, { "dinput8.dll", "REXDX.DLL" }, { "dinput.dll", "REXDX.DLL" },
    { "dplayx.dll", "REXDX.DLL" }, { "dplay.dll", "REXDX.DLL" }, { "dmusic.dll", "REXDX.DLL" }
};
/* API sets are names for functions of ordinary system DLLs: "api-ms-win-..."
 * of Windows 7 and later, "api-ms-win-downlevel-..." of its updates (Internet
 * Explorer 10 / 11).  What the name begins with, and the DLL that has the
 * functions on a system without sets; the longer beginnings come first.
 * (api-ms-win-crt-* is the C runtime, UCRTBASE.DLL, and handled apart.) */
static const char *const REX_SETS[][2] = {
    { "api-ms-win-downlevel-advapi32-", "ADVAPI32.DLL" }, { "api-ms-win-downlevel-kernel32-", "KERNEL32.DLL" },
    { "api-ms-win-downlevel-normaliz-", "NORMALIZ.DLL" }, { "api-ms-win-downlevel-ole32-", "OLE32.DLL" },
    { "api-ms-win-downlevel-shell32-", "SHELL32.DLL" }, { "api-ms-win-downlevel-shlwapi-", "SHLWAPI.DLL" },
    { "api-ms-win-downlevel-user32-", "USER32.DLL" }, { "api-ms-win-downlevel-version-", "VERSION.DLL" },
    { "api-ms-win-security-", "ADVAPI32.DLL" }, { "api-ms-win-service-", "ADVAPI32.DLL" }, { "api-ms-win-eventing-", "ADVAPI32.DLL" },
    { "api-ms-win-core-registry-", "ADVAPI32.DLL" }, { "api-ms-win-core-com-", "OLE32.DLL" }, { "api-ms-win-core-version-", "VERSION.DLL" },
    { "api-ms-win-mm-", "WINMM.DLL" }, { "api-ms-win-power-", "POWRPROF.DLL" }, { "api-ms-win-shcore-", "SHCORE.DLL" },
    { "api-ms-win-rtcore-ntuser-", "USER32.DLL" }, { "api-ms-win-ntuser-", "USER32.DLL" },
    /* extension sets: not there on every Windows; programs ask for them and have another way when there is none */
    { "ext-ms-win-ntuser-", "USER32.DLL" }, { "ext-ms-win-rtcore-ntuser-", "USER32.DLL" }, { "ext-ms-win-gdi-", "GDI32.DLL" }, { "ext-ms-win-rtcore-gdi-", "GDI32.DLL" },
    { "ext-ms-win-shell-shell32-", "SHELL32.DLL" }, { "ext-ms-win-advapi32-", "ADVAPI32.DLL" }, { "ext-ms-win-kernel32-", "KERNEL32.DLL" },
    { "api-ms-win-core-", "KERNEL32.DLL" }
};
#define REX_SET_COUNT (int)(sizeof(REX_SETS)/sizeof(REX_SETS[0]))
/* DLLs of later systems with nothing but functions of an older one in them:
 * KERNELBASE (Windows 7), COMBASE, SECHOST ...  Newer import libraries name
 * them, and Wine's conformance tests do. */
static const char *const REX_KIN[][2] = {
    { "kernelbase.dll", "KERNEL32.DLL" }, { "kernel.appcore.dll", "KERNEL32.DLL" }, { "combase.dll", "OLE32.DLL" }, { "sechost.dll", "ADVAPI32.DLL" },
    { "cryptbase.dll", "ADVAPI32.DLL" }, { "cryptsp.dll", "ADVAPI32.DLL" }, { "gdi32full.dll", "GDI32.DLL" }, { "win32u.dll", "USER32.DLL" }
};
#define REX_KIN_COUNT (int)(sizeof(REX_KIN)/sizeof(REX_KIN[0]))
static const char *rex_set_host(const char *dll)             /* NULL: not one of them */
{
    int i, k;
    for (i = 0; i < REX_KIN_COUNT; i++) {
        const char *b = REX_KIN[i][0];
        for (k = 0; b[k]; k++) { int c = (unsigned char)dll[k]; if (c >= 'A' && c <= 'Z') c += 32; if (c != b[k]) break; }
        if (!b[k] && !dll[k]) return REX_KIN[i][1];
    }
    if (dll[0] == 0 || dll[1] == 0 || dll[2] == 0 || dll[3] != '-') return NULL;
    if (((dll[0] | 32) != 'a' || (dll[1] | 32) != 'p' || (dll[2] | 32) != 'i') && ((dll[0] | 32) != 'e' || (dll[1] | 32) != 'x' || (dll[2] | 32) != 't')) return NULL;
    for (i = 0; i < REX_SET_COUNT; i++) {
        const char *b = REX_SETS[i][0];
        for (k = 0; b[k]; k++) { int c = (unsigned char)dll[k]; if (c >= 'A' && c <= 'Z') c += 32; if (c != b[k]) break; }
        if (!b[k]) return REX_SETS[i][1];
    }
    return NULL;
}
#define REX_ALT_DLL_COUNT (int)(sizeof(REX_ALT_DLLS)/sizeof(REX_ALT_DLLS[0]))
#define REX_MISSING_DLL_COUNT (int)(sizeof(REX_MISSING_DLLS)/sizeof(REX_MISSING_DLLS[0]))

#endif /* REXDLLS_H */
