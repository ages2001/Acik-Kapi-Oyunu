#!/usr/bin/env python3
# simrex.py - what remains missing after REX on an OS, from its real export DB
# by the Retro Driver Consortium (initial development: ages2001).  usage: simrex.py PAYLOADDIR OS [extra local dirs...]
import sys,os,re; sys.path.insert(0,''+__import__("os").path.dirname(__import__("os").path.abspath(__file__))+''); import tiercheck as t, pefile
pefile.MAX_SYMBOL_EXPORT_COUNT = 0x20000      # Qt5 DLLs export more than pefile's default cap
rosrt=None
if '--rosrt' in sys.argv:
    k=sys.argv.index('--rosrt'); rosrt=sys.argv[k+1]; del sys.argv[k:k+2]
need_over={}
while '--rosrt-need' in sys.argv:           # --rosrt-need DLL=EXPORT (as for mkpkg.py)
    k=sys.argv.index('--rosrt-need'); d,_,e=sys.argv[k+1].partition('='); need_over[d.lower()]=e; del sys.argv[k:k+2]
root, osn = sys.argv[1], sys.argv[2]
db=t.load_db(); w=db[osn]
dirs=[root]+sys.argv[3:]
pes=[]
for d,_,fs in os.walk(root):
    for f in fs:
        if f.lower().endswith(('.exe','.dll','.pyd')): pes.append(os.path.join(d,f))
local=t.local_dlls(sorted({os.path.dirname(p) for p in pes}))
# --rosrt DIR: the ReactOS runtime DLLs REXSETUP copies next to the program
# when the host lacks the DLL or the export named in ROSRT.INI (mkpkg.py)
if rosrt:
    import mkpkg
    for dll, need in mkpkg.ROSRT_SET:
        src=os.path.join(rosrt, dll); need=need_over.get(dll, need)
        if not os.path.exists(src) or dll in local: continue
        if dll in w and all(x in w[dll] for x in need.split(',') if x): continue
        local[dll]=t.exports_of(src); pes.append(src)
import os as _os; R=_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__)))+'/'
shim=t.exports_of(R+'bin/x86/REXSHIM.dll'); uni=t.exports_of(R+'bin/x86/REXUNI.dll')
api=set(re.findall(r'"([A-Za-z0-9_]+)"', open(R+'include/rexapis.h').read().split('REX_SHIM_APIS[]')[1].split('};')[0]))
if os.path.exists(R+'include/rexbulk.h'): api |= set(re.findall(r'"([A-Za-z0-9_]+)"', open(R+'include/rexbulk.h').read().split('REX_BULK_APIS[]')[1].split('};')[0]))
uapi=set(re.findall(r'"([A-Za-z0-9_]+)"', open(R+'include/rexuniapis.h').read()))
is9x = osn in ('w95','w98')
import json as _json
ORDS={('comctl32.dll','#380'):'LoadIconMetric',('comctl32.dll','#381'):'LoadIconWithScaleDown',('comctl32.dll','#344'):'TaskDialog',('comctl32.dll','#345'):'TaskDialogIndirect',('shell32.dll','#100'):'SHRestricted'}
for _m in re.finditer(r'\{ *"([^"]+)", *(\d+), *"([A-Za-z0-9_]+)" *\}', open(R+'include/rexordmap.h').read()):   # the hand-kept ordinals
    ORDS[(_m.group(1),'#'+_m.group(2))]=_m.group(3)
for _k,_v in _json.load(open(R+'tools/ords.json')).items():       # tools/mkords.py
    _d,_o=_k.split('#'); ORDS[(_d,'#'+_o)]=_v
left={}
for p in pes:
    try: pe=pefile.PE(p,fast_load=True); pe.parse_data_directories(directories=[1,13])     # (only the imports: XUL.DLL whole takes GBs)
    except Exception: continue
    if pe.FILE_HEADER.Machine!=0x14c: continue
    for e in getattr(pe,'DIRECTORY_ENTRY_IMPORT',[]):
        d=e.dll.decode().lower()
        for i in e.imports:
            # (pefile names well-known ordinals of oleaut32 / ws2_32 by itself: ask how the image imports)
            n=i.name.decode() if (i.name and not i.import_by_ordinal) else '#%d'%i.ordinal
            ORD=ORDS
            if n.startswith('#') and d=='ws2_32.dll' and i.name: n=i.name.decode()   # rexpe converts these (g_ws2ord)
            if (d,n) in ORD and not (d in local and n in local[d]):
                if ORD[(d,n)] in api and ORD[(d,n)] in shim: continue
            if is9x and n in uapi: continue
            if n in api and n in shim: continue
            miss_dlls=re.findall(r'\{ "([^"]+)", *"REXSHIM.DLL" \}', open(R+'include/rexdlls.h').read())
            # REXSETUP: an app-local DLL is judged by its own exports (api sets excepted)
            if d in local and not d.startswith('api-ms-win-core-'):
                if n in local[d]: continue
                if n in api and n in shim: continue
                left.setdefault(os.path.relpath(p,root),set()).add(d+'!'+n+'(local lacks)'); continue
            if d.startswith('api-ms-win-crt-') and 'ucrtbase.dll' in local and n in local['ucrtbase.dll']: continue
            if d in miss_dlls and d not in w:
                if n in shim or ORD.get((d,n)) in shim: continue
                left.setdefault(os.path.relpath(p,root),set()).add(d+'!'+n+'(shim lacks)'); continue
            if d=='ws2_32.dll' and d not in w and 'wsock32.dll' in w: d='wsock32.dll'
            if d.startswith('api-ms-win-core-') and d not in w: d='kernel32.dll'
            have=w.get(d) if d=='kernel32.dll' else local.get(d, w.get(d))
            # an import by ordinal from a DLL the host has: judged by the name the ordinal has (unknown: taken as present)
            if have is not None and n.startswith('#') and (ORD.get((d,n)) is None or ORD[(d,n)] in have): continue
            if have is not None and n in have:
                if is9x and n.endswith('W') and d in ('kernel32.dll','user32.dll','advapi32.dll','gdi32.dll','shell32.dll'):
                    left.setdefault('(9x W stub)',set()).add(d+'!'+n)   # exists as non-working stub on 9x
                continue
            left.setdefault(os.path.relpath(p,root),set()).add(d+'!'+n)
# delay-load imports: the delay helper LoadLibrary()s the DLL (a DLL the host
# lacks is renamed to REXSHIM by REXSETUP) and GetProcAddress()es the name,
# which REXCORE answers from the host, then from any REXSHIM export.
DORD={('shell32.dll',155):'ILFree',('shell32.dll',190):'ILCreateFromPathW',('shlwapi.dll',437):'IsOS',
      ('winspool.drv',203):'GetDefaultPrinterW',('msi.dll',8):'MsiCloseHandle',('msi.dll',32):'MsiDatabaseOpenViewW',
      ('msi.dll',70):'MsiGetProductInfoW',('msi.dll',92):'MsiOpenDatabaseW',('msi.dll',118):'MsiRecordGetStringW',
      ('msi.dll',159):'MsiViewExecute',('msi.dll',160):'MsiViewFetch',('comctl32.dll',380):'LoadIconMetric',('comctl32.dll',344):'TaskDialog',('comctl32.dll',345):'TaskDialogIndirect',
      ('comctl32.dll',381):'LoadIconWithScaleDown',('shell32.dll',100):'SHRestricted',('oledlg.dll',4):'OleUIPasteSpecialA',('oledlg.dll',1):'OleUIAddVerbMenuA',('oledlg.dll',8):'OleUIBusyA'}
miss_dlls=re.findall(r'\{ "([^"]+)", *"REXSHIM.DLL" \}', open(R+'include/rexdlls.h').read())
for p in pes:
    try: pe=pefile.PE(p,fast_load=True); pe.parse_data_directories(directories=[1,13])     # (only the imports: XUL.DLL whole takes GBs)
    except Exception: continue
    if pe.FILE_HEADER.Machine!=0x14c: continue
    for e in getattr(pe,'DIRECTORY_ENTRY_DELAY_IMPORT',[]):
        d=e.dll.decode().lower()
        for i in e.imports:
            if i.name: n=i.name.decode()
            else:
                have=local.get(d, w.get(d))
                if have is not None and '#%d'%i.ordinal in have: continue
                n=DORD.get((d,i.ordinal)) or ORDS.get((d,'#%d'%i.ordinal))
                if not n:
                    if have is not None and d in local: continue      # app-local DLL: its own ordinals
                    left.setdefault(os.path.relpath(p,root),set()).add(d+'!#%d(delay)'%i.ordinal); continue
            if is9x and n in uapi: continue
            if d in local:
                if n in local[d] or n in shim: continue
            elif d in w:
                if n in w[d] or n in shim: continue
            else:
                if n in shim and any(re.fullmatch(m.replace('.','\\.').replace('*','.*'),d) for m in miss_dlls): continue
                if n in shim: left.setdefault(os.path.relpath(p,root),set()).add(d+'!'+n+'(delay, dll not renamed)'); continue
            left.setdefault(os.path.relpath(p,root),set()).add(d+'!'+n+'(delay)')
tot=set()
for k,v in sorted(left.items()):
    print("%-28s %3d  %s"%(k,len(v),' '.join(sorted(v)))); tot|=v
print("UNIQUE MISSING:",len(tot))
