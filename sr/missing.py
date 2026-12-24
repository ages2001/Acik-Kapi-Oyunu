# missing.py EXE [os]: imports (also delay) of a PE that neither the OS nor REXSHIM/REXCORE provide;
# "BULK" = REXSHIM has only a generated "not available" stub
import gzip, re, sys, pefile
R = '/home/claude/RetroExtender/'
os_ = sys.argv[2] if len(sys.argv) > 2 else 'nt31'
db = {}
for line in gzip.open(R + 'tools/osexp/%s.gz' % os_, 'rt'):
    w = line.split(); db[w[0].upper()] = set(w[1:])
ex = open(R + 'src/shim/exports.txt').read()
shim = set(re.findall(r'^(\S+)\s+rex_', ex, re.M)); bulk = set(re.findall(r'^(\S+)\s+rexb_', ex, re.M))
core = set(re.findall(r'^(\S+)\s+\S+', open(R + 'src/core/exports.txt').read(), re.M))
p = pefile.PE(sys.argv[1])
ds = list(getattr(p, 'DIRECTORY_ENTRY_IMPORT', [])) + list(getattr(p, 'DIRECTORY_ENTRY_DELAY_IMPORT', []))
for d in ds:
    dll = d.dll.decode(); have = db.get(dll.upper(), set())
    m = [i.name.decode() for i in d.imports if i.name and i.name.decode() not in have and i.name.decode() not in shim and i.name.decode() not in core]
    if m: print(dll, 'NODLL' if not have else '', ' '.join(n + ('(BULK)' if n in bulk else '') for n in m))
