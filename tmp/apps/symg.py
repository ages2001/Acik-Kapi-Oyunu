# gdb script: SYMS="36b41 362f3 ..." of REXSHIM.DLL in the guest -> names by matching code bytes with the current build's map
import gdb, struct, os, re
gdb.execute("set architecture i386"); gdb.execute("set pagination off"); gdb.execute("set confirm off")
VM=os.environ['VM']; REPO=os.environ['REPO']; gdb.execute("target remote %s/gdb.sock" % VM); inf=gdb.selected_inferior()
exec(open('/tmp/apps/sympart.py').read())
gdb.execute("detach")
