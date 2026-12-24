"""mkapi.py SYSDIR OUT.json : "MODULE!NAME" -> address of every export of the DLLs in SYSDIR (at their preferred base)"""
import pefile, sys, json, os, glob
r = {}
for f in sorted(glob.glob(sys.argv[1] + '/*')):
    if not f.lower().endswith(('.dll', '.drv')): continue
    try: p = pefile.PE(f, fast_load=True); p.parse_data_directories([0])
    except Exception as e: print(f, e); continue
    m = os.path.basename(f).rsplit('.', 1)[0].upper(); b = p.OPTIONAL_HEADER.ImageBase
    for e in getattr(p, 'DIRECTORY_ENTRY_EXPORT', None).symbols if hasattr(p, 'DIRECTORY_ENTRY_EXPORT') else []:
        if e.name and not e.forwarder: r['%s!%s' % (m, e.name.decode().upper())] = b + e.address
json.dump(r, open(sys.argv[2], 'w')); print(len(r))
