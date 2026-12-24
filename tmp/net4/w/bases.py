import subprocess,struct,sys
a=int(sys.argv[1],16)
for l in open('/tmp/net4/w/dlls.txt'):
    f=l.strip()
    p=subprocess.Popen(['mtype','-i','/home/claude/vm/V/w31.raw@@32256',f],stdout=subprocess.PIPE,stderr=subprocess.DEVNULL); h=p.stdout.read(4096); p.kill(); p.wait()
    try:
        o=struct.unpack_from('<I',h,0x3c)[0]; b=struct.unpack_from('<I',h,o+52)[0]; n=struct.unpack_from('<I',h,o+80)[0]
        if b<=a<b+n: print(f,hex(b),hex(n),'rva',hex(a-b))
    except Exception as e: pass
