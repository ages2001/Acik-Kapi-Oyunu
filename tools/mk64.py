#!/usr/bin/env python3
"""mk64.py - REX64: the 64-bit system DLLs and the table REX64.EXE does their calls by
by the Retro Driver Consortium (initial development: ages2001), GPL-2.0

    mk64.py OUT CC64            reads src/rex64/api/*.lst, over.txt, src/rex64/*.c, compiles src/rex64/dll/*.c

For every function of a DLL: written in dll/NAME.c (64-bit code), a SYS() function in REX64.EXE, a forward to NTDLL, or
a call the EXE carries out by the text that describes the arguments.
"""
import re, os, sys, subprocess, zlib, glob
HERE = os.path.dirname(os.path.abspath(__file__)); S = os.path.join(HERE, '..', 'src', 'rex64'); OUT, CC = sys.argv[1], sys.argv[2]
DLLS = [('NTDLL', 'NTDLL.DLL', 0x10000000), ('KERNEL32', 'KERNEL32.DLL', 0x10200000), ('USER32', 'USER32.DLL', 0x10400000), ('GDI32', 'GDI32.DLL', 0x10600000), ('ADVAPI32', 'ADVAPI32.DLL', 0x10700000),
        ('SHELL32', 'SHELL32.DLL', 0x10800000), ('VERSION', 'VERSION.DLL', 0x10900000), ('WINMM', 'WINMM.DLL', 0x10940000), ('COMDLG32', 'COMDLG32.DLL', 0x10980000), ('WS2_32', 'WS2_32.DLL', 0x109C0000),
        ('IMM32', 'IMM32.DLL', 0x10A00000), ('MSIMG32', 'MSIMG32.DLL', 0x10A40000), ('PSAPI', 'PSAPI.DLL', 0x10A80000), ('OLEAUT32', 'OLEAUT32.DLL', 0x10AC0000), ('OLE32', 'OLE32.DLL', 0x10AE0000),
        ('CRYPT32', 'CRYPT32.DLL', 0x10B00000), ('WINTRUST', 'WINTRUST.DLL', 0x10B40000), ('SENSAPI', 'SENSAPI.DLL', 0x10B60000), ('WININET', 'WININET.DLL', 0x10B80000), ('UXTHEME', 'UXTHEME.DLL', 0x10BC0000), ('DWMAPI', 'DWMAPI.DLL', 0x10BE0000), ('DBGHELP', 'DBGHELP.DLL', 0x10C00000),
        ('WINSPOOL', 'WINSPOOL.DLL', 0x10C40000), ('IPHLPAPI', 'IPHLPAPI.DLL', 0x10C80000), ('OLEACC', 'OLEACC.DLL', 0x10CC0000), ('SETUPAPI', 'SETUPAPI.DLL', 0x10D00000), ('MPR', 'MPR.DLL', 0x10D80000), ('GDIPLUS', 'GDIPLUS.DLL', 0x10DC0000), ('OLEDLG', 'OLEDLG.DLL', 0x10E40000), ('TDH', 'TDH.DLL', 0x10E80000), ('HHCTRL', 'HHCTRL.OCX', 0x10EC0000),
        ('RPCRT4', 'RPCRT4.DLL', 0x10F00000), ('PROPSYS', 'PROPSYS.DLL', 0x10F10000), ('BCRYPT', 'BCRYPT.DLL', 0x10F20000), ('BCRYPTPR', 'BCRYPTPR.DLL', 0x10F30000), ('WSOCK32', 'WSOCK32.DLL', 0x10F40000), ('KTMW32', 'KTMW32.DLL', 0x10F50000), ('WINCODEC', 'WINCODEC.DLL', 0x10F60000), ('UIAUTCOR', 'UIAUTCOR.DLL', 0x10F70000), ('CFGMGR32', 'CFGMGR32.DLL', 0x10F80000), ('USERENV', 'USERENV.DLL', 0x10F90000), ('WTSAPI32', 'WTSAPI32.DLL', 0x10FA0000), ('SECUR32', 'SECUR32.DLL', 0x10FB0000), ('DNSAPI', 'DNSAPI.DLL', 0x10FC0000), ('AVRT', 'AVRT.DLL', 0x10FD0000), ('DHCPCSVC', 'DHCPCSVC.DLL', 0x10FE0000), ('HID', 'HID.DLL', 0x10FF0000),
        ('NETAPI32', 'NETAPI32.DLL', 0x11100000), ('NCRYPT', 'NCRYPT.DLL', 0x11110000), ('CREDUI', 'CREDUI.DLL', 0x11120000), ('URLMON', 'URLMON.DLL', 0x11130000), ('DXGI', 'DXGI.DLL', 0x11140000), ('D3D11', 'D3D11.DLL', 0x11150000), ('D3D9', 'D3D9.DLL', 0x11160000), ('WINHTTP', 'WINHTTP.DLL', 0x11170000), ('CRYPTUI', 'CRYPTUI.DLL', 0x11180000), ('CRYPTNET', 'CRYPTNET.DLL', 0x11190000), ('IMAGEHLP', 'IMAGEHLP.DLL', 0x111A0000), ('POWRPROF', 'POWRPROF.DLL', 0x111B0000), ('DSOUND', 'DSOUND.DLL', 0x111C0000), ('DDRAW', 'DDRAW.DLL', 0x111D0000), ('D3D8', 'D3D8.DLL', 0x111E0000), ('DINPUT', 'DINPUT.DLL', 0x111F0000), ('DINPUT8', 'DINPUT8.DLL', 0x11200000), ('USP10', 'USP10.DLL', 0x11300000), ('MSWSOCK', 'MSWSOCK.DLL', 0x11380000)]
OWN = {'OLEAUT32', 'OLE32'}                      # only what is written here: their structures differ, a call into the 32-bit DLL would be wrong
FWD = {}
for n in ('EnterCriticalSection LeaveCriticalSection TryEnterCriticalSection InitializeCriticalSection DeleteCriticalSection SetCriticalSectionSpinCount InitializeSRWLock AcquireSRWLockExclusive AcquireSRWLockShared '
          'ReleaseSRWLockExclusive ReleaseSRWLockShared TryAcquireSRWLockExclusive TryAcquireSRWLockShared InitializeConditionVariable WakeConditionVariable WakeAllConditionVariable InitializeSListHead').split(): FWD[n] = 'Rtl' + n
FWD.update(InterlockedPushEntrySList='RtlInterlockedPushEntrySList', InterlockedPopEntrySList='RtlInterlockedPopEntrySList', InterlockedFlushSList='RtlInterlockedFlushSList', InterlockedPushListSListEx='RtlInterlockedPushListSListEx',
           QueryDepthSList='RtlQueryDepthSList', InitOnceInitialize='RtlRunOnceInitialize', WakeByAddressAll='RtlWakeAddressAll', WakeByAddressSingle='RtlWakeAddressSingle',
           AddVectoredExceptionHandler='RtlAddVectoredExceptionHandler', RemoveVectoredExceptionHandler='RtlRemoveVectoredExceptionHandler', AddVectoredContinueHandler='RtlAddVectoredContinueHandler', RemoveVectoredContinueHandler='RtlRemoveVectoredContinueHandler')
for n in 'RtlCaptureContext RtlCaptureStackBackTrace RtlAddFunctionTable RtlDeleteFunctionTable RtlInstallFunctionTableCallback RtlLookupFunctionEntry RtlVirtualUnwind RtlUnwind RtlUnwindEx RtlRestoreContext RtlPcToFileHeader RtlRaiseException RtlMoveMemory RtlFillMemory RtlZeroMemory RtlCopyMemory RtlCompareMemory __C_specific_handler __chkstk'.split(): FWD[n] = n

ORD = dict(OpenNcThemeData=49, RefreshImmersiveColorPolicyState=104, GetIsImmersiveColorUsingHighContrast=106, ShouldAppsUseDarkMode=132, AllowDarkModeForWindow=133, SetPreferredAppMode=135, FlushMenuThemes=136, IsDarkModeAllowedForWindow=137, ShouldSystemUseDarkMode=138, IsDarkModeAllowedForApp=139)      # UXTHEME's: Windows has them by number only

def load():
    api = {}; strs = {}; cur = None
    for d, f, b in DLLS:
        api[d] = {}
        if d == 'NTDLL': continue
        for l in open('%s/api/%s.lst' % (S, d)):
            l = l.split(';')[0].split()
            if not l: continue
            o = int(l.pop(0)[1:]) if l[0][0] == '#' else 0
            if l[1] != '?': api[d][l[0]] = [l[1], o]
    for l in open(S + '/api/over.txt'):
        if l[0] == ';' or not l.strip(): continue
        if l[0] == '$': n, f = l[1:].split(); strs[n] = f; continue
        if l[0] == '[': cur = l.strip()[1:-1]; continue
        n, s = l.split()[:2]
        if n == '*':                                            # every function of this DLL that has no line of its own
            for k in api[cur]: api[cur][k][0] = s
            continue
        o = api[cur].get(n, ['', 0])[1]; api[cur][n] = [s, o]
        for r in re.findall(r'\{.(\w+)\}', s):
            if r not in strs: sys.exit('over.txt: %s: no structure %s' % (n, r))
    for l in open(S + '/api/net.txt'):                          # 64-bit code of REXNET.DLL (tools/mknet64.py)
        l = l.split(';')[0].split()
        if l and l[0][0] == '[': cur = l[0][1:-1]
        elif l: api[cur][l[0]] = ['=REXNET.' + l[0], int(l[1]) if len(l) > 1 else api[cur].get(l[0], ['', 0])[1]]
    return api, strs
def syms(obj):
    o = subprocess.run(['x86_64-w64-mingw32-nm', obj], capture_output=True, text=True, check=True).stdout
    und = {l.split()[-1] for l in o.splitlines() if ' U ' in l}; df = {l.split()[-1] for l in o.splitlines() if re.search(r' [TDRB] ', l)}
    d = subprocess.run(['x86_64-w64-mingw32-objcopy', '-O', 'binary', '--only-section=.drectve', obj, OUT + '/x.txt'], capture_output=True)
    t = open(OUT + '/x.txt', 'rb').read().decode('latin1') if d.returncode == 0 and os.path.exists(OUT + '/x.txt') else ''
    return und, df, set(re.findall(r'-export:"?([\w@?$]+)', t))
def main():
    os.makedirs(OUT, exist_ok=True); api, strs = load(); sysf = {}
    for f in sorted(glob.glob(S + '/*.c')):
        for n in re.findall(r'(?m)^SYS\((\w+)\)', open(f).read()): sysf[n] = f
    build = zlib.crc32(repr((api, sorted(sysf), strs)).encode()) & 0x7fffffff
    comp = {}
    for d, f, b in DLLS:
        c = '%s/dll/%s.c' % (S, d.lower())
        if not os.path.exists(c): c = S + '/dll/empty.c'
        o = '%s/%s.o' % (OUT, d)
        subprocess.run([CC, '-c', '-O2', '-w', '-Werror=implicit-function-declaration', '-Werror=int-conversion', '-Werror=pointer-to-int-cast', '-Werror=int-to-pointer-cast', '-ffreestanding', '-fno-builtin', '-fno-stack-protector', '-mno-stack-arg-probe', '-fno-strict-aliasing', '-fno-tree-loop-distribute-patterns', '-DREX64_BUILD=%d' % build, '-I' + S + '/dll', c, '-o', o], check=True)
        comp[d] = syms(o)
    tab = [('RexReturn', '-', 0), ('RexMissing', '-', 0)]; idx = {'RexReturn': 0, 'RexMissing': 1}; where = {}
    def number(dn, n, sig):
        k = n if n in sysf else (dn, n)
        if k not in idx: idx[k] = len(tab); tab.append((n[3:] if n.startswith('Raw') else n, sig, dn))
        return idx[k]
    for i, (d, f, b) in enumerate(DLLS):
        for n in api[d]:
            if api[d][n][0][:1] != '=': where.setdefault(n, (i, api[d][n][0]))
    used = set()
    for i, (d, f, b) in enumerate(DLLS):
        und, df, ex = comp[d]; lst = dict(api[d])
        if d == 'NTDLL':
            for n in sysf:
                if n.startswith(('Rex', 'Rtl', 'Nt', 'Ldr')) and n != 'RexMissing': lst[n] = ['-', 0]
        if d in OWN: lst = {n: lst[n] for n in lst if n in ex or n in sysf}
        for n in ex: lst.setdefault(n, ['-', ORD.get(n, 0)])
        s = ['.text']; de = ['LIBRARY "%s"' % f, 'EXPORTS']; have = set()
        def thunk(n, k):
            have.add(n)
            if d == 'NTDLL' and n[:2] in ('Nt', 'Zw') and n[2:3].isupper():      # byte for byte as in 64-bit Windows 10: programs look at these functions and put their own in front (sandboxes of browsers)
                s.append('.globl "%s"\n"%s": .byte 0x4C,0x8B,0xD1,0xB8\n .long %d\n .byte 0xF6,0x04,0x25,0x08,0x03,0xFE,0x7F,0x01,0x75,0x03,0x0F,0x05,0xC3,0xCD,0x2E,0xC3\n .p2align 5' % (n, n, k)); return
            s.append('.globl "%s"\n"%s": movq %%rcx,%%r10\n movl $%d,%%eax\n int $0x2E\n ret\n .p2align 3' % (n, n, k))
        for n in sorted(lst):
            if n.startswith('Raw'): continue                    # for the C part only
            sig, o = lst[n]; od = ' @%d' % o if o else ''
            if n in ex: de.append('"%s"%s%s' % (n, od, ' DATA' if n == 'RexBuild' else '')); continue
            if sig[:1] == '=': de.append('"%s"=%s%s' % (n, sig[1:], od)); continue
            if n in FWD and d != 'NTDLL': de.append('"%s"=NTDLL.%s%s' % (n, FWD[n], od)); continue
            if n in sysf: used.add(n)
            elif sig == '-' and False: pass
            thunk(n, number(i, n, sig)); de.append('"%s"%s' % (n, od))
        imps = []
        for u in sorted(und):                                   # what the C part calls
            n = u[6:] if u.startswith('__imp_') else u
            if u.startswith('__imp_Nt') and d != 'NTDLL': continue  # NTDLL's own one, at the place where a sandbox would put its function
            if u.startswith('__imp_'): imps.append(n)
            if n in have or n in df: continue
            if FWD.get(n) == n and d != 'NTDLL': continue
            if n in FWD and d != 'NTDLL': s.append('.globl "%s"\n"%s": jmp *__imp_%s(%%rip)' % (n, n, FWD[n])); have.add(n); continue
            if d not in ('NTDLL', 'KERNEL32') and n in comp['KERNEL32'][2]: continue        # 64-bit code of KERNEL32: by its import library
            if n in sysf or n in where:
                w = where.get(n, (i, '-')); thunk(n, number(w[0], n, w[1])); used.add(n)
        s.append('.data'); s += ['.p2align 3\n.globl "__imp_%s"\n"__imp_%s": .quad "%s"' % (n, n, n) for n in imps if n in have or n in df]
        open('%s/%s_t.s' % (OUT, d), 'w').write('\n'.join(s) + '\n'); open('%s/%s.def' % (OUT, d), 'w').write('\n'.join(de) + '\n')
        subprocess.run([CC, '-c', '%s/%s_t.s' % (OUT, d), '-o', '%s/%s_t.o' % (OUT, d)], check=True)
        lib = [] if d == 'NTDLL' else [OUT + '/libNTDLL.a'] if d == 'KERNEL32' else [OUT + '/libKERNEL32.a', OUT + '/libNTDLL.a']
        subprocess.run([CC, '-shared', '-nostdlib', '-s', '-Wl,--image-base,0x%x' % b, '-Wl,-e,DllMain', '-Wl,--disable-auto-import', '-Wl,--kill-at', '-o', '%s/%s' % (OUT, f), '%s/%s.o' % (OUT, d), '%s/%s_t.o' % (OUT, d), '%s/%s.def' % (OUT, d)] + lib, check=True)
        subprocess.run(['x86_64-w64-mingw32-dlltool', '-d', '%s/%s.def' % (OUT, d), '-l', '%s/lib%s.a' % (OUT, d)], check=True)
    # KERNELBASE.DLL and the API sets of the kernel: a DLL of its own that leads to KERNEL32 - programs ask both for WaitOnAddress and draw
    # conclusions from it that KERNEL32 has none (r64ldr.c: only_base)
    k = [l.split('"')[1] for l in open(OUT + '/KERNEL32.def') if l.startswith('"')]
    open(OUT + '/KERNELBS.def', 'w').write('LIBRARY "KERNELBS.DLL"\nEXPORTS\n' + ''.join('"%s"=KERNEL32.%s\n' % (n, n) for n in k if not n.startswith('Rex')))
    subprocess.run([CC, '-shared', '-nostdlib', '-s', '-Wl,--image-base,0x11210000', '-Wl,-e,DllMain', '-Wl,--kill-at', '-o', OUT + '/KERNELBS.DLL', OUT + '/VERSION.o', OUT + '/KERNELBS.def', OUT + '/libKERNEL32.a', OUT + '/libNTDLL.a'], check=True)
    # the tables of the EXE
    t = ['/* made by tools/mk64.py */', '#include "r64.h"', 'const u32 r64_build = %du;' % build, 'const char *const r64_dlls[] = { %s, 0 };' % ', '.join('"%s"' % f for d, f, b in DLLS), 'API r64_api[] = {']
    ret = {}; cur = None                                        # how a function says no: api/ret.txt (tools/x64vm/mkret.py)
    for l in open(S + '/api/ret.txt'):
        l = l.split(';')[0].split()
        if l and l[0][0] == '[': cur = l[0][1:-1]
        elif l: ret[cur, l[0]] = l[1]
    num = set(); cur = None                                     # functions whose result is a number or a handle: api/num.txt (mkret.py too)
    for l in open(S + '/api/num.txt'):
        l = l.split(';')[0].strip()
        if l[:1] == '[': cur = l[1:-1]
        elif l: num.add((cur, l))
    for n, sig, dn in tab: t.append('  { "%s", "%s", %s, 0, %d, %s, %d },' % (n, sig, 'sys_' + n if n in sysf else '0', dn, "'%s'" % ret[DLLS[dn][0], n] if (DLLS[dn][0], n) in ret else '0', (DLLS[dn][0], n) in num))
    t += ['};', 'const int r64_napi = %d;' % len(tab)]; open(OUT + '/r64tab.c', 'w').write('\n'.join(t) + '\n')
    open(OUT + '/r64str.h', 'w').write('static const struct { const char *n, *f; } r64_str[] = {\n%s  { 0, 0 } };\n' % ''.join('  { "%s", "%s" },\n' % x for x in sorted(strs.items())))
    open(OUT + '/r64sysd.h', 'w').write(''.join('void sys_%s(CPU *c);\n' % n for n in sorted(sysf)) + ''.join('#define N_%s %d\n' % (n, idx[n]) for n in sorted(sysf) if n in idx and n.startswith('Rex')))
    print('%d functions, %d by hand, build %x' % (len(tab), len(sysf), build)); un = [n for n in sysf if n not in idx and n not in ('RexMissing',)]
    if un: print('not in any list:', *un)
main()
