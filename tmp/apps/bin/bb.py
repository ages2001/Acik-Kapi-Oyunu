# bb.py FILE START [N] : basic blocks reachable from START inside the function (follows jumps, not calls); prints their addresses
import pefile,sys
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
p=pefile.PE(sys.argv[1],fast_load=True); base=p.OPTIONAL_HEADER.ImageBase; s0=p.sections[0]; b=s0.get_data(); va=base+s0.VirtualAddress
md=Cs(CS_ARCH_X86,CS_MODE_32); N=int(sys.argv[3]) if len(sys.argv)>3 else 400
todo=[int(sys.argv[2],16)]; seen=set(); blocks={}
while todo and len(blocks)<N:
    a=todo.pop(0)
    if a in blocks or not va<=a<va+len(b): continue
    blocks[a]=0; x=a; calls=[]
    for ins in md.disasm(b[a-va:a-va+600],a):
        blocks[a]+=1
        if ins.mnemonic=='call': calls.append(ins.op_str)
        if ins.mnemonic.startswith('ret') or ins.mnemonic in('int3',): break
        if ins.mnemonic=='jmp':
            if ins.op_str.startswith('0x'): todo.append(int(ins.op_str,16))
            break
        if ins.mnemonic[0]=='j':
            todo.append(int(ins.op_str,16)); todo.append(ins.address+ins.size); break
    blocks[a]=calls
for a in sorted(blocks): print('%x %s'%(a,' '.join(blocks[a])))
