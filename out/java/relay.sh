#!/bin/sh
# QEMU guestfwd target: one connection of the guest to the host's HTTPS proxy
set -- $(python3 -c "import os,urllib.parse as u;p=u.urlparse(os.environ['HTTPS_PROXY']);print(p.hostname,p.port)")
exec python3 /home/claude/wt/java/tools/stdrelay.py "$1" "$2"
