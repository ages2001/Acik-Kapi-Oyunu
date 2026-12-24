import pefile,struct,sys
p=pefile.PE(sys.argv[1]); b=p.get_memory_mapped_image(); B=p.OPTIONAL_HEADER.ImageBase
s=(sys.argv[2]).encode('utf-16-le'); i=b.find(s)
while i>=0:
    j=i
    while b[j-2:j]!=b'\0\0' and j>i-80 and b[j-1]==0: j-=2
    k=i
    while b[k:k+2]!=b'\0\0': k+=2
    refs=[]; pat=struct.pack('<I',B+j); r=b.find(pat)
    while r>=0: refs.append('M+%x'%r); r=b.find(pat,r+1)
    print('%x'%j,b[j:k].decode('utf-16-le','replace')[:80],refs[:8]); i=b.find(s,k)
