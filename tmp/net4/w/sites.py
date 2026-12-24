import pefile,struct,sys
p=pefile.PE(sys.argv[1]); B=p.OPTIONAL_HEADER.ImageBase; img=p.get_memory_mapped_image(); pat=struct.pack('<I',int(sys.argv[2],16)); S=[]
for s in p.sections:
    if not s.Characteristics&0x20: continue
    a,e=s.VirtualAddress,s.VirtualAddress+s.Misc_VirtualSize; i=a
    while 1:
        i=img.find(pat,i,e)
        if i<0: break
        if img[i-1] in (0xB8,0xB9,0xBA,0xBB,0xBE,0xBF): S.append(B+i-1)
        i+=1
print(' '.join('%x'%x for x in S))
