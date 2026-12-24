import gdb, os
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
gdb.execute("target remote %s/gdb.sock" % os.environ['VM'])
b = gdb.Breakpoint('*0x23666ab', gdb.BP_HARDWARE_BREAKPOINT, internal=True)
gdb.execute("continue"); esi = int(gdb.parse_and_eval('$esi')) & 0xffffffff
print('eip %x esi %x value %x' % (int(gdb.parse_and_eval('$eip')) & 0xffffffff, esi, int(gdb.parse_and_eval('*(unsigned int*)0x%x' % (esi + 0x138)))))
gdb.execute("set *(unsigned int*)0x%x = 0xffffffff" % (esi + 0x138)); b.delete(); gdb.execute("detach")
