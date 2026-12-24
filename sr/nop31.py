import gdb
gdb.execute("target remote /home/claude/vm/C/gdb.sock")
gdb.execute("detach")
