import gdb, struct, time
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote /home/claude/vm/games/gdb.sock")
o=open('/tmp/games/st4.out','w')
def w(s): o.write(s+'\n'); o.flush()
gdb.execute("hbreak *0x80116c6f if ($edx >= 0 && $edx < 0x10000)"); gdb.execute("continue")
w(gdb.execute("info registers eax ebx ecx edx esi edi ebp esp eip",to_string=True))
w(gdb.execute("x/8xw $ecx-0x10",to_string=True)); w(gdb.execute("x/16xw $esi-0x10",to_string=True)); w(gdb.execute("x/90xw $esp",to_string=True)); w(gdb.execute("x/40xw 0x80198100",to_string=True))
gdb.execute("delete"); gdb.execute("detach")
