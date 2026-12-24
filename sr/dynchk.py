# names of functions asked for at run time (strings in the file) that neither NT 3.1 nor REX has
import pefile,gzip,sys,re,glob,struct
R='/home/claude/RetroExtender/'
pefile.MAX_SYMBOL_COUNT=0x10000
def exps(p):
    pe=pefile.PE(p,fast_load=True); pe.parse_data_directories([0]); return {e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name}
def lst(f):
    s={}; cur=None
    for l in gzip.open(f,'rt',errors='replace'):
        for w in re.findall(r'[A-Za-z_][A-Za-z0-9_@]{3,}',l): s[w]=1
    return set(s)
nt=lst(R+'tools/osexp/nt31.gz')
later=set()
for f in glob.glob(R+'tools/osexp/*.gz'): later|=lst(f)
have=exps(R+'bin/x86/REXSHIM.dll')|exps(R+'bin/x86/REXCORE.dll')
rt=set()
for f in glob.glob(R+'bin/x86/*.dll')+glob.glob(R+'bin/RT/**/*.dll',recursive=True)+glob.glob(R+'runtime/**/*.dll',recursive=True):
    try: rt|=exps(f)
    except Exception: pass
for f in sys.argv[1:]:
    b=open(f,'rb').read()
    s={m.decode() for m in re.findall(rb'(?<![A-Za-z0-9_])[A-Z][A-Za-z0-9_]{4,60}(?=\0)',b)}
    s|={m.decode('utf-16le') for m in re.findall(rb'(?:[A-Za-z0-9_]\0){5,60}(?=\0\0)',b)}
    c={x for x in s if x in later or x+'W' in later}
    miss=sorted(x for x in c if x not in nt and x not in have and x+'W' not in have and x+'W' not in nt and x not in rt)
    print(f.split('/')[-1],len(c),miss)
