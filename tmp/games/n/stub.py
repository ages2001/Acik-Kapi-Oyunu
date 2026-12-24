# the Petite stub's code after its header: bytes from the entry point on
import pefile,capstone
p=pefile.PE('/tmp/games/g/mf2/BASS.DLL'); d=p.get_memory_mapped_image(); b=0x10000000
md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); a=0x1003e03f
for i in md.disasm(d[a-b:a-b+300],a): print('%x %s %s'%(i.address,i.mnemonic,i.op_str))
