#!/bin/bash
# sh.sh NAME args... : send args to the guest of $VM, wait until the picture stands still, save /tmp/os/NAME.png
n=$1; shift; python3 /home/claude/out/os/osvm.py q "$@" >/dev/null; python3 /home/claude/out/os/osvm.py settle ${ST:-3} ${MX:-90} >/dev/null; python3 /home/claude/out/os/osvm.py shot /tmp/os/$n.png >/dev/null
