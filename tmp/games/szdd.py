# decompress a Microsoft COMPRESS.EXE (SZDD, mode A) file
import sys
def szdd(b):
    assert b[:8]==b'SZDD\x88\xf0\x27\x33' and b[8]==0x41, b[:10]
    n=int.from_bytes(b[10:14],'little'); w=bytearray(b' '*4096); p=4096-16; o=bytearray(); i=14
    while i<len(b) and len(o)<n:
        f=b[i]; i+=1
        for k in range(8):
            if i>=len(b) or len(o)>=n: break
            if f>>k&1:
                c=b[i]; i+=1; o.append(c); w[p]=c; p=(p+1)&4095
            else:
                if i+1>=len(b): break
                a=b[i]|((b[i+1]&0xF0)<<4); l=(b[i+1]&15)+3; i+=2
                for j in range(l):
                    c=w[(a+j)&4095]; o.append(c); w[p]=c; p=(p+1)&4095
    return bytes(o[:n])
if __name__=='__main__': open(sys.argv[2],'wb').write(szdd(open(sys.argv[1],'rb').read()))
