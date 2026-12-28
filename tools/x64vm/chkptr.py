#!/usr/bin/env python3
"""chkptr.py - REX64: descriptions (src/rex64/api/*.lst, over.txt) that hand on a structure or a place for a result as it is, although it
has another size in 32 bits than in 64
by the Retro Driver Consortium (initial development: ages2001), GPL-2.0

    chkptr.py [WORKDIR]

The prototypes are those of the mingw-w64 headers.  They are compiled for both sizes; every parameter gives the size of what it points to.
Functions written by hand (SYS in the EXE, code of the 64-bit DLL), refused ones (!) and parameters described by { }, H, F, W are left out.
"""
import re, subprocess, sys, glob, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'); S = R + '/src/rex64'; O = sys.argv[1] if len(sys.argv) > 1 else '/tmp/x64/ptr'; os.makedirs(O, exist_ok=True)
HDR = '''#define _WIN32_WINNT 0x0A00
#define WINVER 0x0A00
#define NTDDI_VERSION 0x0A000006
#define _WIN32_IE 0x0A00
#define SECURITY_WIN32
#define PSAPI_VERSION 1
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <ole2.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <mmsystem.h>
#include <imm.h>
#include <psapi.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <mscat.h>
#include <softpub.h>
#include <sensapi.h>
#include <wininet.h>
#include <uxtheme.h>
#include <dwmapi.h>
#include <winspool.h>
#include <iphlpapi.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <winnetwk.h>
#include <aclapi.h>
#include <sddl.h>
#include <winsvc.h>
#include <evntrace.h>
#include <evntprov.h>
#include <tlhelp32.h>
#include <winver.h>
#include <userenv.h>
#include <wtsapi32.h>
#include <security.h>
#include <avrt.h>
#include <lm.h>
#include <bcrypt.h>
#include <urlmon.h>
#include <hidsdi.h>
#include <oledlg.h>
#include <htmlhelp.h>
#include <oleacc.h>
#include <powrprof.h>
#include <wincred.h>
#include <winsafer.h>
'''
sysf = set()
for f in glob.glob(S + '/*.c'): sysf |= set(re.findall(r'(?m)^SYS\((\w+)\)', open(f).read()))
D = {}
for f in sorted(glob.glob(S + '/api/*.lst')):
    d = os.path.basename(f)[:-4]; c = S + '/dll/%s.c' % d.lower(); own = set(re.findall(r'(?m)^(?:static [^\n]*?)?EXP [^\n(]*?(\w+)\(', open(c).read())) if os.path.exists(c) else set()
    if os.path.exists(c): own |= set(re.findall(r'EXP [^\n(;]*?(\w+)\(', open(c).read()))
    if d == 'KERNEL32':
        for x in ('heap', 'strings'): own |= set(re.findall(r'EXP [^\n(;]*?(\w+)\(', open(S + '/dll/%s.c' % x).read()))
    if d in ('NTDLL', 'OLE32', 'OLEAUT32'): continue
    D[d] = {l.split()[-2]: l.split()[-1] for l in open(f) if l.strip() and l[0] != ';' and l.split()[-1] != '?'}; D[d] = {n: s for n, s in D[d].items() if n not in own and n not in sysf}
cur = None; star = {}; seen = {}
for l in open(S + '/api/over.txt'):
    if l[0] in ';$' or not l.strip(): continue
    if l[0] == '[': cur = l.strip()[1:-1]; continue
    n, s = l.split()[:2]
    if n == '*': star[cur] = s; D.get(cur, {}).update({k: s for k in D.get(cur, {})}); continue
    if cur in D and n not in sysf and n in D[cur]: D[cur][n] = s
F = sorted({(d, n) for d in D for n, s in D[d].items() if s[0] not in '!=' and s != '-'})
def build(fs, cc, out):
    t = HDR + 'template<class T, class = void> struct SZ { enum { v = -3 }; }; template<class T> struct SZ<T, decltype((void)sizeof(T))> { enum { v = __is_function(T) ? -4 : (int)sizeof(T) }; }; template<> struct SZ<void> { enum { v = 0 }; }; template<> struct SZ<const void> { enum { v = 0 }; };\n'
    t += 'template<class R, class...A> struct SZ<R(A...)> { enum { v = -4 }; };\n#ifndef _WIN64\ntemplate<class R, class...A> struct SZ<R __stdcall(A...)> { enum { v = -4 }; };\n#endif\n'
    t += 'template<class T> struct PP { enum { v = -1 }; }; template<class T> struct PP<T*> { enum { v = SZ<T>::v }; };\n'
    t += 'template<class T> struct A_; template<class R, class...A> struct A_<R(A...)> { static constexpr int a[40] = { (int)sizeof...(A), PP<A>::v... }; };\n#ifndef _WIN64\ntemplate<class R, class...A> struct A_<R __stdcall(A...)> { static constexpr int a[40] = { (int)sizeof...(A), PP<A>::v... }; };\n#endif\ntemplate<class R, class...A> struct A_<R(A..., ...)> { static constexpr int a[40] = { (int)sizeof...(A), PP<A>::v... }; };\n'
    t += 'struct REC { char m[8]; char n[72]; int a[40]; };\n#define R(f) template<int I> struct C_##f { static constexpr const int *p() { return A_<decltype(f)>::a; } };\n'
    t += 'template<class T> constexpr REC mk(const char *s) { REC r = { { \'R\',\'E\',\'X\',\'P\',\'T\',\'R\',\'1\',0 } }; int i = 0; for (; s[i] && i < 71; i++) r.n[i] = s[i]; for (i = 0; i < 40; i++) r.a[i] = A_<T>::a[i]; return r; }\n'
    line0 = t.count('\n') + 1
    t += ''.join('extern const constexpr REC r_%d = mk<decltype(::%s)>("%s");\n' % (i, n, n) for i, (d, n) in enumerate(fs)); open(O + '/p.cpp', 'w').write(t)
    r = subprocess.run(['clang++', '--target=' + cc, '-std=gnu++17', '-w', '-ferror-limit=0', '-fms-extensions', '-fno-exceptions', '-nostdinc++', '-c', O + '/p.cpp', '-o', out], capture_output=True, text=True)
    if r.returncode == 0: return None
    bad = {int(m) - line0 for m in re.findall(r'p\.cpp:(\d+):\d+: (?:error|note)', r.stderr)}; bad = {b for b in bad if 0 <= b < len(fs)}
    if not bad: sys.exit(r.stderr[:3000])
    return bad
fs = F; no = []
while 1:
    b = build(fs, 'x86_64-w64-mingw32', O + '/64.o') or build(fs, 'i686-w64-mingw32', O + '/32.o')
    if not b: break
    no += [fs[i] for i in b]; fs = [x for i, x in enumerate(fs) if i not in b]
import struct
def recs(f):
    x = open(f, 'rb').read(); o = {}; i = x.find(b'REXPTR1\0')
    while i >= 0: o[x[i + 8:i + 80].split(b'\0')[0].decode()] = struct.unpack('<40i', x[i + 80:i + 240]); i = x.find(b'REXPTR1\0', i + 8)
    return o
a, b = recs(O + '/32.o'), recs(O + '/64.o'); hits = 0
for d, n in fs:
    if n not in a or n not in b: continue
    s = D[d][n].split('>')[0]; p = re.findall(r'\{[^}]*\}|F\d|.', s); k = b[n][0]; w = []
    if len(p) != k and not s.endswith('~'): print('%s %s: %d parameters, described %d (%s)' % (d, n, k, len(p), s)); hits += 1; continue
    for i in range(min(k, len(p))):
        x, y = a[n][1 + i], b[n][1 + i]
        if p[i] in ('p', 'l') and (x != y and x > 0 or y == -4): w.append('%d: %s' % (i + 1, 'function' if y == -4 else '%d/%d bytes' % (x, y)))
    if w: hits += 1; print('%s %s %s - %s' % (d, n, s, ', '.join(w)))
print('%d functions looked at, %d not declared in the headers, %d to look into' % (len(fs), len(no), hits)); open(O + '/no.txt', 'w').write('\n'.join('%s %s' % x for x in sorted(no)))
