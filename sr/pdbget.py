#!/usr/bin/env python3
"""pdbget.py FILE.dll [OUTDIR] - fetch the public symbols of a Microsoft DLL from the symbol server"""
import sys, pefile, subprocess, os
f = sys.argv[1]; out = sys.argv[2] if len(sys.argv) > 2 else '/home/claude/dl/pdb'
os.makedirs(out, exist_ok=True)
p = pefile.PE(f, fast_load=True); p.parse_data_directories(directories=[6])
for d in p.DIRECTORY_ENTRY_DEBUG:
    e = d.entry
    if not e or not hasattr(e, 'PdbFileName'): continue
    name = e.PdbFileName.rstrip(b'\0').decode('latin1').replace('\\', '/').split('/')[-1]
    if hasattr(e, 'Signature_Data1'):
        sig = '%08X%04X%04X' % (e.Signature_Data1, e.Signature_Data2, e.Signature_Data3)
        try: sig += '%016X' % int.from_bytes(bytes(e.Signature_Data4) if not isinstance(e.Signature_Data4, int) else e.Signature_Data4.to_bytes(8, 'big'), 'big')
        except Exception: sig = e.Signature_String
        if hasattr(e, 'Signature_String'): sig = e.Signature_String.replace('-', '').upper(); sig = sig[:32] if len(sig) > 32 else sig
        key = sig + '%X' % e.Age
    else: key = '%08X%X' % (e.Signature, e.Age)
    for n in (name, name[:-1] + '_'):
        u = 'https://msdl.microsoft.com/download/symbols/%s/%s/%s' % (name, key, n)
        o = os.path.join(out, n); r = subprocess.run(['curl', '-sS', '-L', '-m', '300', '-o', o, '-w', '%{http_code} %{size_download}', u], capture_output=True, text=True)
        print(u, r.stdout, r.stderr[:200])
        if r.stdout.startswith('200'): sys.exit(0)
