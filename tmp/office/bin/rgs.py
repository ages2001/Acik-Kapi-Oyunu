# rgs.py DLL... : the registration scripts (WINE_REGISTRY resources) in ReactOS/Wine DLLs
import sys, pefile
for f in sys.argv[1:]:
    pe = pefile.PE(f, fast_load=True); pe.parse_data_directories(directories=[2]); n = 0
    if not hasattr(pe, 'DIRECTORY_ENTRY_RESOURCE'): print(f, 'no resources'); continue
    for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        if t.name and str(t.name) == 'WINE_REGISTRY':
            for i in t.directory.entries:
                for l in i.directory.entries:
                    d = pe.get_data(l.data.struct.OffsetToData, l.data.struct.Size); n += 1
                    print('==', f, i.name or i.id, len(d)); print(d.decode('latin1').replace('\r', '') if '-v' in sys.argv or 1 else '')
    if not n: print(f, 'no WINE_REGISTRY')
