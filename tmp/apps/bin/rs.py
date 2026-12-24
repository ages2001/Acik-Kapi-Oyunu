import struct,sys
f=open('/tmp/net/un/cft/chrome-win32/chrome.dll','rb'); h=f.read(4096); pe=struct.unpack_from('<I',h,0x3c)[0]; n=struct.unpack_from('<H',h,pe+6)[0]; o=pe+24+struct.unpack_from('<H',h,pe+20)[0]
S=[struct.unpack_from('<8sIIII',h,o+40*i) for i in range(n)]
def rd(r,k):
    for s in S:
        if s[2]<=r<s[2]+max(s[1],s[3]): f.seek(r-s[2]+s[4]); return f.read(k)
for a in sys.argv[1:]:
    r=int(a,16); r=r-0x10000000 if r>=0x10000000 else r; print(hex(r),rd(r,130).split(b'\0')[:3])
