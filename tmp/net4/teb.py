import sys,io,contextlib,struct
pid,tid=int(sys.argv[1]),int(sys.argv[2]); sys.argv=['x','/tmp/net4/n.mem','384',str(pid)]; g={}
with contextlib.redirect_stdout(io.StringIO()): exec(open('/tmp/wpf/fthr31.py').read(),g)
v,c=g['proc'](g['P'][pid][0][2]); rd=g['rd']
for pg in range(0x7f000,0x7fff0):
    b=rd(pg<<12,0x1000,c)
    if len(b)==0x1000:
        w=struct.unpack('<1024I',b)
        if w[6]==pg<<12 and w[9]==tid:
            print('teb %x base %x limit %x'%(pg<<12,w[1],w[2]))
            for i in range(8,1024):
                if w[i] and (0xe0c-32<=4*i<0xf20 or w[i]>>16==(w[1]-1)>>20<<4 or w[i]>>16==0x37d): print('  +%03x %08x'%(4*i,w[i]))
            print('  dealloc',['%08x'%x for x in w[0xe08//4:0xe14//4]])
