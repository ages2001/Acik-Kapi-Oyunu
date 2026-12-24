# wr.py FILE VA : instructions that write to / read from a variable
import pefile,struct,sys
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
p=pefile.PE(sys.argv[1],fast_load=True); s0=p.sections[0]; b=s0.get_data(); va=p.OPTIONAL_HEADER.ImageBase+s0.VirtualAddress
md=Cs(CS_ARCH_X86,CS_MODE_32)
for a in sys.argv[2:]:
    A=int(a,16); v=struct.pack('<I',A); i=b.find(v)
    while i>=0:
        for back in (2,3,1,4):
            ins=list(md.disasm(b[i-back:i+12],va+i-back,1))
            if ins and hex(A) in ins[0].op_str:
                print(hex(ins[0].address), 'W' if ins[0].op_str.startswith(('dword ptr [0x','word ptr [0x','byte ptr [0x')) and ins[0].mnemonic not in ('cmp','test','push','call','jmp') else 'r', ins[0].mnemonic, ins[0].op_str); break
        i=b.find(v,i+1)
