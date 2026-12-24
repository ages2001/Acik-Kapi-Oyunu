# imp.py FILE [NAME...] : the imports of a prepared file (which DLL each name comes from)
import sys
sys.path[:0] = [p for p in ['/usr/lib/python3/dist-packages', '/usr/local/lib/python3.12/dist-packages'] if p not in sys.path]
import pefile
pe = pefile.PE(sys.argv[1], fast_load=True); pe.parse_data_directories([1])
for d in pe.DIRECTORY_ENTRY_IMPORT:
    n = [(i.name or b'#%d' % (i.ordinal or 0)).decode() for i in d.imports]
    if len(sys.argv) > 2: n = [x for x in n if x in sys.argv[2:]]
    if n: print(d.dll.decode(), len(d.imports), ' '.join(n[:12]))
