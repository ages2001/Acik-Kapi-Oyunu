#!/usr/bin/env python3
"""vmctl.py - drive a running QEMU guest step by step over QMP

by the Retro Driver Consortium (initial development: ages2001)

    python3 tools/vmctl.py SOCK shot OUT.png          screen dump
    python3 tools/vmctl.py SOCK keys "TEXT<ret><alt-f>" [SECONDS OUT.png]
                                   key presses (vmtest syntax), then optionally
                                   wait and take a screen dump
    python3 tools/vmctl.py SOCK click X Y W H [double|right] [SECONDS OUT.png]
                                   mouse click at pixel (X, Y) of a W x H screen;
                                   the guest needs an absolute pointer
                                   (-usb -device usb-tablet; Windows 2000 and later)
    python3 tools/vmctl.py SOCK media DEVICE FILE     put a raw image into a removable
                                   drive of the running guest (floppy0, ide1-cd0)
    python3 tools/vmctl.py SOCK quit

The interactive companion of vmtest.py: start QEMU with
"-qmp unix:SOCK,server,nowait", look at the screen, send the keys a dialog
needs, look again.  Ancient guests (NT 3.1, 9x first boot on new hardware)
show different dialogs per image, which timed key scripts cannot anticipate.
"""
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from vmtest import Qmp  # noqa: E402


def shot(q, out):
    ppm = out + ".ppm"
    q.cmd("screendump", filename=ppm)
    time.sleep(0.4)
    subprocess.run(["convert", ppm, out], check=False)
    os.remove(ppm)


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    q = Qmp(sys.argv[1])
    op = sys.argv[2]
    if op == "shot":
        shot(q, sys.argv[3])
    elif op == "keys":
        q.keys(sys.argv[3])
        if len(sys.argv) > 5:
            time.sleep(float(sys.argv[4]))
            shot(q, sys.argv[5])
    elif op == "click":
        x, y, w, h = (int(v) for v in sys.argv[3:7])
        rest = sys.argv[7:]
        kind = rest.pop(0) if rest and rest[0] in ("double", "right") else ""
        q.cmd("input-send-event", events=[
            {"type": "abs", "data": {"axis": "x", "value": (x * 32767 + w // 2) // w}},
            {"type": "abs", "data": {"axis": "y", "value": (y * 32767 + h // 2) // h}}])
        time.sleep(0.2)
        btn = "right" if kind == "right" else "left"
        for _ in range(2 if kind == "double" else 1):
            q.cmd("input-send-event", events=[{"type": "btn", "data": {"down": True, "button": btn}}])
            time.sleep(0.06)
            q.cmd("input-send-event", events=[{"type": "btn", "data": {"down": False, "button": btn}}])
            time.sleep(0.12)
        if len(rest) > 1:
            time.sleep(float(rest[0]))
            shot(q, rest[1])
    elif op == "media":
        print(q.cmd("human-monitor-command",
                    **{"command-line": "change %s %s raw" % (sys.argv[3], sys.argv[4])}))
    elif op == "quit":
        q.cmd("quit")
    return 0


if __name__ == "__main__":
    sys.exit(main())
