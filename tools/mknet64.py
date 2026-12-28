#!/usr/bin/env python3
"""mknet64.py - which functions of the 64-bit system DLLs are REXNET.DLL's (src/rex64/api/net.txt)
by the Retro Driver Consortium (initial development: ages2001), GPL-2.0

    mknet64.py SPEC_DIR REXNET.DLL          SPEC_DIR: the patched Wine modules ($REX_NET_SRC/build/wsrc of tools/mknet.sh)

WININET, WINHTTP, URLMON, CRYPT32, CRYPTNET, CRYPTUI, WINTRUST, SECUR32, BCRYPT and ADVAPI32's CryptoAPI of x64 programs are the
x64 build of REXNET.DLL: 64-bit code, so no structure and no callback has to be converted.  tools/mk64.py makes these exports forwarders.
"""
import os, re, sys, pefile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mknetdef
# the 32-bit system knows these better: names of accounts, the random numbers that programs ask for alone
KEEP = {'GetUserNameExA', 'GetUserNameExW', 'GetComputerObjectNameA', 'GetComputerObjectNameW', 'BCryptGenRandom'}
fn = mknetdef.functions(sys.argv[1]); p = pefile.PE(sys.argv[2], fast_load=True); p.parse_data_directories([0])
have = {e.name.decode() for e in p.DIRECTORY_ENTRY_EXPORT.symbols if e.name}; by = {}
for n, (m, b, c, i) in fn.items():
    if n in have and n not in KEEP and m != 'rsaenh': by.setdefault(m.upper(), []).append(n)
num = {}
for m in by:
    for l in open('%s/%s/%s.spec' % (sys.argv[1], m.lower(), m.lower()), encoding='latin1'):
        g = re.match(r'\s*(\d+)\s+stdcall\s+(?:-\S+\s+)*([A-Za-z_]\w*)\(', l)
        if g: num[m, g.group(2)] = g.group(1)
out = ['; made by tools/mknet64.py: functions of these DLLs that are forwarded to SYSTEM64\\REXNET.DLL']
for m in sorted(by): out.append('[%s]' % m); out += ['%s%s' % (n, ' ' + num[m, n] if (m, n) in num else '') for n in sorted(by[m])]
f = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'rex64', 'api', 'net.txt')
open(f, 'w').write('\n'.join(out) + '\n'); print({m: len(by[m]) for m in by})
