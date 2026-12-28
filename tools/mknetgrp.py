#!/usr/bin/env python3
"""mknetgrp.py - include/rexnetgrp.h: the functions that go to REXSHIM's doors on every Windows before Vista

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/mknetgrp.py        (after tools/mknetshim.py)

WININET, WINHTTP, URLMON, CRYPT32, CRYPTNET, CRYPTUI, WINTRUST, the SSPI
functions of SECUR32 and ADVAPI32's CryptoAPI are one group: a program gets all
of them from the system or all of them from REXNET.DLL (src/shim/shimapi385.c
decides, docs/NETWORK.md explains).  So that nothing is mixed, all of them
have to come by REXSHIM.  The names are sorted: they are looked up by halves.
"""
import os, re
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
s = open(os.path.join(R, "src/shim/shimapi180.c")).read()
n = {m.group(1) for m in re.finditer(r"^[OT]\d+\(\d+, (\w+), ([0-79])[,)]", s, re.M) if not re.match(r"Lsa|GetUserNameEx|GetComputerObjectName|TranslateName|(Add|Delete)SecurityPackage|DllRegisterServerEx|Extract$|CopyStgMedium|MkParseDisplayNameEx", m.group(1))}
have = set(re.findall(r'^(\w+)\s', open(os.path.join(R, "src/shim/exports.txt")).read(), re.M))
n = sorted(x for x in n if x in have)
o = ["/* made by tools/mknetgrp.py */", "#ifndef REXNETGRP_H", "#define REXNETGRP_H", "static const char *const REX_NETGRP[] = {"]
line = "   "
for x in n:
    if len(line) + len(x) + 4 > 150: o.append(line); line = "   "
    line += ' "%s",' % x
o += [line, "};", "#define REX_NETGRP_COUNT ((int)(sizeof REX_NETGRP / sizeof REX_NETGRP[0]))", "#endif", ""]
open(os.path.join(R, "include/rexnetgrp.h"), "w").write("\n".join(o)); print("%d functions of the network group" % len(n))
