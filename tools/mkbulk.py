#!/usr/bin/env python3
"""mkbulk.py - generate src/shim/shimgen2.c: "not available on this Windows"
implementations for the rest of the Win32 API

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mkbulk.py            regenerate shimgen2.c, include/rexbulk.h,
                                       the exports block and tools/bulkskip.txt
    python3 tools/mkbulk.py --stats    numbers only, nothing written

REXSHIM's hand-written batches implement what the packaged programs need.
A program nobody has looked at yet can import any of the several thousand
functions that newer Windows versions added after the system it is run on -
and one unresolved import is enough for the loader to refuse the whole
program, even if that function sits on a code path that never runs.

This script closes the gap mechanically and without pretending:

  universe   every __stdcall function of the DLLs below that the mingw-w64
             import libraries know (the API up to Windows 10)
  wanted     those that at least one supported system lacks, according to
             the real export tables in tools/osexp/ (NT 3.1 ... 2000)
  skipped    names REXSHIM already exports; names with no prototype in the
             mingw-w64 headers; and every function a stub cannot be honest
             for - see RULES below.  They are listed in tools/bulkskip.txt.
  generated  a function that pops exactly its caller's arguments and returns
             the failure value its return type documents:

                BOOL / BOOLEAN            FALSE, ERROR_CALL_NOT_IMPLEMENTED
                HRESULT                   E_NOTIMPL
                NTSTATUS                  STATUS_NOT_IMPLEMENTED
                SECURITY_STATUS           SEC_E_UNSUPPORTED_FUNCTION
                RPC_STATUS                RPC_S_CANNOT_SUPPORT
                MMRESULT / CONFIGRET      MMSYSERR_NOTSUPPORTED / CR_FAILURE
                handles and pointers      NULL (INVALID_HANDLE_VALUE for the
                                          CreateFile / FindFirst families),
                                          ERROR_CALL_NOT_IMPLEMENTED
                error-code functions      ERROR_CALL_NOT_IMPLEMENTED (120),
                (Reg*, security info,     ERROR_NOT_SUPPORTED (50) or
                 tracing, IP helper,      ERROR_NO_NETWORK (1222), by family
                 networking, MSI)
                kernel32/user32/gdi32     0 (or the documented -1 / WAIT_FAILED
                counts and sizes          / GDI_ERROR), ERROR_CALL_NOT_IMPLEMENTED
                IsXxx predicates          FALSE - the truthful "no" of a
                                          system without the feature

RULES - what is never generated, because failure cannot be expressed or a
silent wrong answer would result:

  * functions returning void, 64-bit values or floating point;
  * anything that must work for a program to be correct: interlocked and
    SList operations, locks, condition variables, one-time init, TLS / FLS,
    heaps, pointer encoding, string and path helpers, character
    classification, time and counters, Rtl* / Nt* / Zw*;
  * the pure-utility DLLs (shlwapi): their functions compute, they do not
    fail - a program needs the real thing (REXSHIM's own, or the ReactOS
    runtime DLL of a package built with mkpkg.py --rosrt);
  * int-like results in DLLs with no uniform error convention.

A generated function is bound to a program only where the running system
lacks the real one (rexh_lacks() at install time), like every other REXSHIM
export.  A program that calls one gets the same answer it would get from a
Windows that has the API but not the feature - and takes the fallback path
it already has.  Nothing here ever reports success.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, "src", "shim", "shimgen2.c")
HDR = os.path.join(ROOT, "include", "rexbulk.h")
EXPORTS = os.path.join(ROOT, "src", "shim", "exports.txt")
SKIPLOG = os.path.join(HERE, "bulkskip.txt")
MINGWLIB = "/usr/i686-w64-mingw32/lib"
MARK = "# generated bulk stubs (tools/mkbulk.py)"
MARK_END = "# end of generated bulk stubs"

HEADERS = """winsock2.h ws2tcpip.h windows.h shlobj.h shellapi.h commctrl.h commdlg.h ole2.h
oleauto.h olectl.h mmsystem.h winver.h winnetwk.h winspool.h psapi.h userenv.h wtsapi32.h iphlpapi.h
wininet.h wincrypt.h setupapi.h cfgmgr32.h imm.h uxtheme.h dwmapi.h usp10.h powrprof.h lm.h sspi.h
bcrypt.h ncrypt.h avrt.h oleacc.h tlhelp32.h winsvc.h aclapi.h sddl.h wintrust.h dbghelp.h winreg.h
evntprov.h evntrace.h winperf.h ntsecapi.h wincred.h winsafer.h shobjidl.h propsys.h objbase.h urlmon.h
mswsock.h dde.h ddeml.h lzexpand.h winnls.h wincon.h vfw.h msi.h msiquery.h wlanapi.h netioapi.h
windns.h hidsdi.h ktmw32.h werapi.h appmodel.h pathcch.h shcore.h
bluetoothapis.h winusb.h winscard.h winevt.h tdh.h esent.h authz.h restartmanager.h physicalmonitorenumerationapi.h
lowlevelmonitorconfigurationapi.h highlevelmonitorconfigurationapi.h icm.h sql.h sqlext.h sqlucode.h tbs.h fltuser.h newdev.h
ndfapi.h http.h compressapi.h d3dcompiler.h virtdisk.h mfapi.h mfidl.h mfreadwrite.h mfplay.h evr.h webauthn.h adshlp.h dhcpcsdk.h mprapi.h ras.h rasdlg.h
clusapi.h ntdsapi.h sensapi.h mapi.h winhttp.h magnification.h uiautomationcoreapi.h xinput.h dsgetdc.h dmort.h odbcinst.h
wsdapi.h fwpmu.h nb30.h snmp.h mgmtapi.h resapi.h vdmdbg.h sfc.h srrestoreptapi.h p2p.h qos2.h iscsidsc.h slpublic.h
winldap.h tapi.h mscat.h loadperf.h pdh.h rpcdce.h rpcasync.h midles.h dxva2api.h gpedit.h wlantypes.h""".split()

# DLL -> what an int-like (DWORD / UINT / int / LONG / ULONG) result means there:
#   "zero"  0 is the failure (count, size, handle-like value)
#   number  the function returns a Win32 error code: this one
#   None    no uniform convention: int-like results are not generated
DLLS = {
    "kernel32": "zero", "user32": "zero", "gdi32": "zero",
    "advapi32": None, "shell32": None, "comdlg32": None, "comctl32": None, "ole32": None,
    "oleaut32": None, "winmm": "zero", "version": "zero", "mpr": 1222, "winspool": None,
    "psapi": "zero", "userenv": None, "wtsapi32": None, "iphlpapi": 50, "wininet": None,
    "crypt32": None, "setupapi": None, "imm32": "zero", "uxtheme": None, "dwmapi": None,
    "msimg32": None, "usp10": None, "powrprof": 120, "netapi32": 50, "secur32": None,
    "bcrypt": None, "ncrypt": None, "avrt": None, "oleacc": None, "wintrust": None,
    "dbghelp": "zero", "urlmon": None, "ws2_32": -1, "mswsock": -1, "shcore": None,
    "wlanapi": 50, "dnsapi": None, "hid": None, "ktmw32": None, "wer": None, "msi": 120,
    "cfgmgr32": None, "credui": None, "propsys": None, "winscard": 0x8010001D, "sensapi": None,
    "rpcrt4": None, "mscms": None, "msacm32": "zero", "avifil32": None, "msvfw32": None, "opengl32": None,
    "glu32": None, "ddraw": None, "dsound": None, "dinput": None, "dinput8": None, "d3d9": None,
    "wsock32": -1, "lz32": None, "rasapi32": 120, "tapi32": None, "odbc32": None, "mapi32": None,
    "pdh": None, "icmp": None, "wldap32": None, "ntdsapi": 120, "mprapi": 120, "winhttp": None,
    "cabinet": None, "comsvcs": None, "msdmo": None, "dxgi": None, "d3d11": None, "d2d1": None,
    "dwrite": None, "xinput1_3": 1167, "winusb": None, "bluetoothapis": None, "virtdisk": 50,
    "fltlib": None, "wevtapi": None, "mfplat": None, "esent": -112, "authz": None, "wscapi": None,
    # (ESENT: JET_errDisabledFunctionality; HTTPAPI: the driver's service does not exist)
    "httpapi": 1060, "tdh": 120, "dxva2": None, "ndfapi": None, "newdev": None, "tbs": None, "bthprops": None, "evr": None,
    "mf": None, "mfplay": None, "mfreadwrite": None, "d3dcompiler_47": None, "webauthn": None, "magnification": None, "clusapi": 120,
    "resutils": 120, "fwpuclnt": 120, "rasdlg": None, "wsdapi": None, "qwave": None, "p2p": None, "slc": None, "sfc": None,
    "srclient": None, "vdmdbg": None, "snmpapi": None, "mgmtapi": None, "iscsidsc": 120, "gpedit": None, "activeds": None,
    "dhcpcsvc": 120, "dhcpcsvc6": 120, "odbccp32": None, "rstrtmgr": 120, "uiautomationcore": None, "winhttp": None, "mapi32": None,
}
LIBNAME = {"winspool": "winspool"}          # lib<name>.a
DLLFILE = {"winspool": "winspool.drv", "bthprops": "bthprops.cpl"}

INT_TYPES = {"DWORD", "UINT", "int", "INT", "LONG", "ULONG", "WORD", "USHORT", "SHORT", "ATOM", "COLORREF",
             "LCID", "LANGID", "LRESULT", "INT_PTR", "UINT_PTR", "LONG_PTR", "DWORD_PTR", "ULONG_PTR", "SIZE_T",
             "unsigned long", "long", "unsigned int", "unsigned", "short", "unsigned short", "UCHAR", "BYTE",
             "LPARAM", "WPARAM", "HFILE", "LSTATUS", "GEOID", "u_long", "u_short", "CLIPFORMAT", "MCIDEVICEID", "JET_ERR"}
SKIP_TYPES = {"void", "VOID", "ULONGLONG", "LONGLONG", "DWORD64", "ULONG64", "LONG64", "DWORDLONG", "double",
              "float", "LARGE_INTEGER", "ULARGE_INTEGER", "TRACEHANDLE", "__int64", "unsigned __int64",
              "long long", "unsigned long long", "INT64", "UINT64", "FLOAT", "DATE", "CY"}
TYPED = {
    "PDH_STATUS": ("DWORD", "0xC0000BD3UL /* PDH_NOT_IMPLEMENTED */", False),      # (not a pointer: NULL would be ERROR_SUCCESS)
    "WINBOOL": ("BOOL", "FALSE", True), "BOOL": ("BOOL", "FALSE", True), "BOOLEAN": ("BOOLEAN", "FALSE", True),
    "HRESULT": ("HRESULT", "(HRESULT)0x80004001L /* E_NOTIMPL */", False),
    "NTSTATUS": ("LONG", "(LONG)0xC0000002L /* STATUS_NOT_IMPLEMENTED */", False),
    "SECURITY_STATUS": ("LONG", "(LONG)0x80090302L /* SEC_E_UNSUPPORTED_FUNCTION */", False),
    "RPC_STATUS": ("LONG", "1764 /* RPC_S_CANNOT_SUPPORT */", False),
    "MMRESULT": ("UINT", "8 /* MMSYSERR_NOTSUPPORTED */", False),
    "MCIERROR": ("DWORD", "274 /* MCIERR_UNSUPPORTED_FUNCTION */", False),
    "CONFIGRET": ("DWORD", "0x13 /* CR_FAILURE */", False),
    "NET_API_STATUS": ("DWORD", "50 /* ERROR_NOT_SUPPORTED */", False),
    "DNS_STATUS": ("LONG", "120 /* ERROR_CALL_NOT_IMPLEMENTED */", False),
    "SOCKET": ("UINT_PTR", "(UINT_PTR)~0 /* INVALID_SOCKET */", True),
    "INSTALLSTATE": ("int", "-1 /* INSTALLSTATE_UNKNOWN */", False),
    "SQLRETURN": ("SHORT", "-1 /* SQL_ERROR */", False),
    "RETCODE": ("SHORT", "-1 /* SQL_ERROR */", False),
    "ADSVALUE": ("DWORD", "0", True),
}
# a stub cannot be honest for these (see RULES)
UNSAFE = re.compile(
    r"^(Interlocked|Rtl|Nt[A-Z]|Zw|Ldr|Initialize(SRWLock|ConditionVariable|CriticalSection|SListHead)|"
    r"(Encode|Decode)(System)?Pointer|Tls|Fls|Enter|Leave|TryEnter|Acquire|Release|TryAcquire|Wake|"
    r"SleepConditionVariable|InitOnce|QueryDepthSList|GetLastError|SetLastError|RestoreLastError|lstr|Mul|"
    r"UInt|Int32|GetCurrent|SwitchToThread|GetTickCount|QueryPerformance|QueryUnbiased|QueryInterrupt|"
    r"GetSystemTime|Heap|Local(Alloc|Free|ReAlloc|Size|Lock|Unlock|Handle|Flags)|"
    r"Global(Alloc|Free|ReAlloc|Size|Lock|Unlock|Handle|Flags)|Virtual(Alloc|Free|Protect|Query|Lock|Unlock)$|"
    r"RaiseException|RaiseFailFast|UnhandledException|SetUnhandledException|(Add|Remove)Vectored|"
    r"Char(Next|Prev|Upper|Lower|To)|Is(Char|DBCS|BadReadPtr|BadWritePtr|BadCodePtr|BadStringPtr)|"
    r"CompareString|CompareFileTime|FoldString|LCMapString|MultiByteToWideChar|WideCharToMultiByte|"
    r"Str[A-Z]|Path[A-Z]|Chr[A-Z]|Url[A-Z]|wnsprintf|wvnsprintf|SysAllocString|SysFreeString|SysStringLen|"
    r"SysReAllocString|Variant(Init|Clear|Copy)|SafeArray|CoTaskMem|CoInitialize|CoUninitialize|OleInitialize|"
    r"OleUninitialize|Sleep$|SleepEx$|ExitProcess|ExitThread|TerminateProcess|GetProcessHeap|GetVersion|"
    r"GetModuleHandle|GetProcAddress|LoadLibrary|FreeLibrary|_)")
MINUS1 = re.compile(
    r"^(GetFileAttributes\w*|SetFilePointer|GetFileSize|GetCompressedFileSize\w*|SuspendThread|ResumeThread|"
    r"Wow64SuspendThread|GetGlyphOutline[AW]|GetFontData|GetGlyphIndices[AW]|GetTimeZoneInformation\w*|"
    r"GetDynamicTimeZoneInformation|SetDIBColorTable$)$")
WAITS = re.compile(r"^(Wait\w+|MsgWait\w+|SignalObjectAndWait)$")
INVALID = re.compile(r"^(FindFirst\w+|CreateFile([AW2]|Transacted[AW])?|CreateToolhelp32Snapshot|IcmpCreateFile|Icmp6CreateFile|"
                     r"CreateNamedPipe[AW]|CreateMailslot[AW]|CreateConsoleScreenBuffer|ReOpenFile|OpenFileById)$")
ADV_ERR = re.compile(r"^(Reg[A-Z]|(Get|Set)(Named)?SecurityInfo|SetEntriesInAcl|GetExplicitEntriesFromAcl|"
                     r"GetEffectiveRightsFromAcl|GetAuditedPermissionsFromAcl|BuildSecurityDescriptor|"
                     r"LookupSecurityDescriptorParts|TreeResetNamedSecurityInfo|TreeSetNamedSecurityInfo|"
                     r"GetInheritanceSource|FreeInheritedFromArray|Event[A-Z]|EnableTrace|ControlTrace|StartTrace|"
                     r"StopTrace|QueryTrace|QueryAllTraces|FlushTrace|UpdateTrace|RegisterTraceGuids|"
                     r"UnregisterTraceGuids|TraceEvent|TraceMessage|TraceSetInformation|TraceQueryInformation|"
                     r"EnumerateTraceGuids|CloseTrace|ProcessTrace|Perf[A-Z]|Wmi[A-Z]|Elf[A-Z]|"
                     r"(Lsa|Mqi|Cred|Safer)\w*Status)")


# libusp10.a says @0 for these: a stub made from that left the caller's stack 8 to 56 bytes off (seen on NT 3.1)
LIB_WRONG = {"ScriptApplyDigitSubstitution": 12, "ScriptCPtoX": 36, "ScriptGetFontProperties": 12, "ScriptGetLogicalWidths": 28,
             "ScriptGetProperties": 8, "ScriptTextOut": 56, "ScriptXtoCP": 36}
def stdcall_sizes(dll):
    lib = os.path.join(MINGWLIB, "lib%s.a" % LIBNAME.get(dll, dll))
    if not os.path.exists(lib):
        return {}
    out = subprocess.run(["i686-w64-mingw32-nm", lib], capture_output=True, text=True).stdout
    r = {m.group(1): int(m.group(2)) for m in re.finditer(r" T _([A-Za-z0-9_]+)@(\d+)", out)}
    r.update({k: v for k, v in LIB_WRONG.items() if k in r})
    return r


def prototypes():
    """name -> return type, from the mingw-w64 headers (preprocessed once)"""
    src = "#define _WIN32_WINNT 0x0A00\n#define WINVER 0x0A00\n#define _WIN32_IE 0x0A00\n" \
          "#define SECURITY_WIN32\n#define COBJMACROS\n"
    usable = []
    for h in HEADERS:                               # a header this toolchain lacks is simply left out
        r = subprocess.run(["i686-w64-mingw32-gcc", "-E", "-x", "c", "-"], input=src + "#include <%s>\n" % h,
                           capture_output=True, text=True)
        if r.returncode == 0:
            usable.append(h)
    r = subprocess.run(["i686-w64-mingw32-gcc", "-E", "-x", "c", "-"],
                       input=src + "".join("#include <%s>\n" % h for h in usable), capture_output=True, text=True)
    text = re.sub(r"^#.*$", "", r.stdout, flags=re.M)
    text = text.replace("__attribute__((dllimport))", " ")
    pro = {}
    for m in re.finditer(r"([A-Za-z_][A-Za-z0-9_ \t\*]*?)\s*__attribute__\(\(__stdcall__\)\)\s*"
                         r"([A-Za-z_][A-Za-z0-9_]*)\s*\(", text):
        t = re.sub(r"\b(extern|__inline__|static|const)\b", "", m.group(1))
        t = " ".join(t.split())
        if t and not t.endswith(")") and not t.startswith("typedef"):
            pro.setdefault(m.group(2), t)
    return pro


def rule(dll, name, t):
    """(C type, return expression, SetLastError?) or a string: why not"""
    if UNSAFE.match(name):
        return "must work (not stubbed)"
    if dll == "shlwapi":
        return "utility function"
    if t in SKIP_TYPES:
        return "returns %s" % t
    if t in TYPED:
        if name.startswith("Is") and t in ("WINBOOL", "BOOL", "BOOLEAN"):
            return ("BOOL", "FALSE", False)            # a predicate's truthful "no"
        return TYPED[t]
    if t == "HANDLE" and INVALID.match(name):
        return ("HANDLE", "INVALID_HANDLE_VALUE", True)
    if t.endswith("*") or re.match(r"^(H[A-Z]|LP|P[A-Z]|SC_HANDLE|SERVICE_STATUS_HANDLE|BSTR$|DPI_AWARENESS_CONTEXT)", t):
        return ("PVOID", "NULL", True)
    if t in INT_TYPES:
        conv = DLLS[dll]
        if dll == "advapi32":
            conv = 120 if ADV_ERR.match(name) else None
        if dll == "msi" and t != "UINT":
            conv = None
        if conv is None:
            return "int-like result, no uniform convention"
        if conv == "zero":
            if WAITS.match(name):
                return ("DWORD", "0xFFFFFFFFUL /* WAIT_FAILED */", True)
            if MINUS1.match(name):
                return ("DWORD", "0xFFFFFFFFUL", True)
            return ("DWORD", "0", True)
        if conv == -1:
            return ("int", "-1 /* SOCKET_ERROR */", True)
        return ("DWORD", "%d" % conv, False)
    return "return type %s not classified" % t


def main():
    stats = "--stats" in sys.argv
    sys.path.insert(0, HERE)
    import tiercheck
    db = tiercheck.load_db()
    pro = prototypes()
    lines = open(EXPORTS).read().split("\n")
    if MARK in lines:                                # drop our previous block
        a, b = lines.index(MARK), lines.index(MARK_END)
        lines = lines[:a] + lines[b + 1:]
    have = {l.split()[0] for l in lines if l.split() and not l.startswith("#")}
    # REXUNI's names (the *W layer for Windows 9x) stay REXUNI's: one import
    # name belongs to one list
    uni = os.path.join(ROOT, "src", "uni", "exports.txt")
    have |= {l.split()[0] for l in open(uni).read().split("\n") if l.split() and not l.startswith("#")}
    ws11 = set(db["nt31"].get("wsock32.dll", ()))
    gen, skipped, seen = [], [], set()
    for dll in sorted(DLLS):
        dfile = DLLFILE.get(dll, dll + ".dll")
        for name, size in sorted(stdcall_sizes(dll).items()):
            if name in have or name in seen:
                continue
            if dll in ("ws2_32", "mswsock") and name in ws11:
                continue
            lacking = [o for o in db if name not in db[o].get(dfile, ())]
            if not lacking:
                continue
            t = pro.get(name)
            if t is None:
                skipped.append((dfile, name, "no prototype in the headers"))
                continue
            r = rule(dll, name, t)
            if isinstance(r, str):
                skipped.append((dfile, name, r))
                continue
            seen.add(name)
            gen.append((dfile, name, size, r))
    print("mkbulk: %d functions generated, %d left out (%d prototypes read)" % (len(gen), len(skipped), len(pro)))
    if stats:
        import collections
        c = collections.Counter(d for d, _, _, _ in gen)
        print("  generated per DLL:", ", ".join("%s %d" % kv for kv in sorted(c.items())))
        c = collections.Counter(w for _, _, w in skipped)
        for k, v in c.most_common():
            print("  left out: %5d  %s" % (v, k))
        return
    src = ["/*", " * shimgen2.c - GENERATED by tools/mkbulk.py - do not edit", " * by the Retro Driver Consortium (initial development: ages2001)", " *",
           " * \"Not available on this Windows\" implementations for the Win32 functions",
           " * REXSHIM has no hand-written code for.  Each pops exactly its caller's",
           " * arguments and returns the documented failure of its return type; none",
           " * reports success.  The rules are in the script.", " */",
           "#include <windows.h>", "#include \"rex.h\"",
           "void rexsh_ni(const void *f);     /* shimapi142.c: ERROR_CALL_NOT_IMPLEMENTED, and the name in REX_TRACE */", ""]
    cur = None
    for dfile, name, size, (ct, rv, sle) in gen:
        if dfile != cur:
            src.append("/* ---- %s ---- */" % dfile)
            cur = dfile
        n = size // 4
        args = ", ".join("DWORD a%d" % i for i in range(n)) or "void"
        body = (" ".join("(void)a%d;" % i for i in range(n)) + " ") if n else ""
        if sle:
            body += "rexsh_ni((const void *)rexb_%s); " % name
        src.append("%s WINAPI rexb_%s(%s) { %sreturn %s; }" % (ct, name, args, body, rv))
    open(OUT, "w").write("\n".join(src) + "\n")
    names = [g[1] for g in gen]
    hdr = ["/*", " * rexbulk.h - GENERATED by tools/mkbulk.py - do not edit", " * by the Retro Driver Consortium (initial development: ages2001)", " *",
           " * Names of the generated \"not available\" functions of REXSHIM (shimgen2.c):",
           " * a second name list for REXSETUP / REXLDR, bound like REX_SHIM_APIS only",
           " * where the running system lacks the function.", " */",
           "#ifndef REXBULK_H", "#define REXBULK_H", "", "static const char *const REX_BULK_APIS[] = {"]
    line = "   "
    for nm in names:
        if len(line) + len(nm) + 4 > 110:
            hdr.append(line.rstrip())
            line = "   "
        line += ' "%s",' % nm
    hdr += [line.rstrip(), "};", "#define REX_BULK_API_COUNT ((int)(sizeof REX_BULK_APIS / sizeof REX_BULK_APIS[0]))",
            "", "#endif"]
    open(HDR, "w").write("\n".join(hdr) + "\n")
    block = [MARK] + ["%-48s rexb_%s" % (nm, nm) for nm in names] + [MARK_END]
    # our block goes before mkstubs.py's (that script rewrites everything after its own marker)
    other = "# generated stubs (tools/mkstubs.py)"
    k = lines.index(other) if other in lines else len(lines)
    lines = lines[:k] + block + lines[k:]
    open(EXPORTS, "w").write("\n".join(lines).rstrip("\n") + "\n")
    with open(SKIPLOG, "w") as fh:
        fh.write("; Functions tools/mkbulk.py did not generate, and why (see the script's RULES).\n"
                 "; A program importing one of these on a system that lacks it needs a real\n"
                 "; implementation in REXSHIM - until then that import stays unresolved there.\n")
        for dfile, name, why in sorted(skipped):
            fh.write("%-14s %-44s %s\n" % (dfile, name, why))


if __name__ == "__main__":
    main()
