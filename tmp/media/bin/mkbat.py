#!/usr/bin/env python3
"""mkbat.py OUT.BAT TRACEFILE|- LINE... : a batch file for D:\\MED; every LINE is 'FILM LOG [options]' for GRTEST"""
import sys
o = ["@echo off", "D:", "cd \\MED"]
if sys.argv[2] != "-": o += ["set REX_TRACE=D:\\MED\\" + sys.argv[2], "del " + sys.argv[2]]
for l in sys.argv[3:]:
    f = l.split(); o.append("C:\\REXAPPS\\REX\\REXLDR.EXE D:\\MED\\GRTEST.EXE D:\\MED\\%s /log:%s %s" % (f[0], f[1], " ".join(f[2:])))
o.append("echo done > DONE.TXT")
open(sys.argv[1], "w", newline="").write("\r\n".join(o) + "\r\n")
