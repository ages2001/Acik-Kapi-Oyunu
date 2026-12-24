#!/usr/bin/env python3
"""mstr.py FILE [ID...] : Office 2007's texts (resource type 217), ID = table << 16 | number; without ID: which flags the tables have"""
import sys,struct
sys.path=[p for p in sys.path if p]
import pefile
pe=pefile.PE(sys.argv[1],fast_load=True); pe.parse_data_directories([2]); T={}
for t in pe.DIRECTORY_ENTRY_RESOURCE.entries:
    if t.id==217:
        for e in t.directory.entries:
            d=e.directory.entries[0].data.struct; T[e.id]=pe.get_data(d.OffsetToData,d.Size)
def one(i):
    b=T.get((i>>16)+1)
    if b is None: return None
    fl,_,_,n=struct.unpack_from('<4H',b,0); k=i&0xffff
    a,c=struct.unpack_from('<2H',b,8+2*k); base=8+2*n
    return fl,n,b[base+a:base+c]
if len(sys.argv)>2:
    for a in sys.argv[2:]:
        r=one(int(a,16)); print(a, r and (hex(r[0]),r[1],r[2].hex()[:80], r[2].decode('utf-16le','replace')))
else:
    import collections; c=collections.Counter(struct.unpack_from('<H',b,0)[0] for b in T.values()); print(c); print(len(T))
    for k in sorted(T)[:4]: print(k, T[k][:32].hex())
