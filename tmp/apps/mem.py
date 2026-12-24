import gdb
gdb.execute("set architecture i386"); gdb.execute("target remote %s/gdb.sock"%__import__('os').environ['VM'])
gdb.execute("detach")
