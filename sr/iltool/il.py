#!/usr/bin/env python3
"""il.py DLL REGEX [-l] : the IL of the methods whose Type::Name matches (static; -l only lists them)"""
import sys,re,dnfile
from dncil.cil.body import CilMethodBody
from dncil.cil.body.reader import CilMethodBodyReaderBase
from dncil.clr.token import Token,StringToken,InvalidToken
class R(CilMethodBodyReaderBase):
    def __init__(s,pe,row): s.pe=pe; s.offset=pe.get_offset_from_rva(row.Rva)
    def read(s,n): d=s.pe.get_data(s.pe.get_rva_from_offset(s.offset),n); s.offset+=n; return d
    def tell(s): return s.offset
    def seek(s,o): s.offset=o; return o
pe=dnfile.dnPE(sys.argv[1]); mt=pe.net.mdtables; own={}
for t in mt.TypeDef.rows:
    tn=(str(t.TypeNamespace)+'.' if str(t.TypeNamespace) else '')+str(t.TypeName)
    for m in t.MethodList or []: own[m.row_index]=tn
def tref(r):
    if r is None: return '?'
    if hasattr(r,'TypeName'): return (str(r.TypeNamespace)+'.' if str(r.TypeNamespace) else '')+str(r.TypeName)
    return 'spec'
def name(tok):
    if isinstance(tok,StringToken):
        u=pe.net.user_strings.get(tok.rid); return repr(u.value if u else None)
    if isinstance(tok,InvalidToken): return 'invalid'
    t=pe.net.mdtables.tables.get(tok.table) if hasattr(pe.net.mdtables,'tables') else None
    try: r=t.rows[tok.rid-1]
    except Exception: return hex(tok.value)
    if tok.table==6: return own.get(tok.rid,'?')+'::'+str(r.Name)
    if tok.table==10: return tref(r.Class.row if r.Class else None)+'::'+str(r.Name)
    if tok.table==4: return 'field '+str(r.Name)
    if tok.table in (1,2): return tref(r)
    if tok.table==43: return name(Token(((r.Method.table.number)<<24)|r.Method.row_index)) if r.Method else 'methodspec'
    return hex(tok.value)
rx=re.compile(sys.argv[2])
for i,m in enumerate(mt.MethodDef.rows,1):
    n=own.get(i,'?')+'::'+str(m.Name)
    if not rx.search(n): continue
    print('==',n,'rva',hex(m.Rva))
    if '-l' in sys.argv or not m.Rva: continue
    try: b=CilMethodBody(R(pe,m))
    except Exception as e: print('  ?',e); continue
    base=b.instructions[0].offset if b.instructions else 0
    for x in b.instructions:
        o=x.operand
        if isinstance(o,Token): o=name(o)
        elif x.opcode.name.startswith(('br','beq','bge','bgt','ble','blt','bne','leave')) and isinstance(o,int): o='-> %x'%(o-base)
        elif isinstance(o,list): o=['%x'%(y-base) for y in o]
        elif isinstance(o,int): o='%d (%x)'%(o,o&0xffffffff)
        print('  %04x %-12s %s'%(x.offset-base,x.opcode.name,'' if o is None else o))
    for h in b.exception_handlers: print('  try %x-%x handler %x-%x'%(h.try_start-base,h.try_end-base,h.handler_start-base,h.handler_end-base),h.kind if hasattr(h,'kind') else '')
