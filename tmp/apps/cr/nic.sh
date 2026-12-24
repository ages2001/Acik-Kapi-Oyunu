#!/bin/bash
# nic.sh : after a boot with "net": is every card of the VM restricted?  If not, the VM is turned off at once.
source /tmp/apps/cr/net.env; o=$(python3 /home/claude/sr/qmp.py $VM/q.sock hmp 'info network')
if echo "$o" | grep -q 'restrict=off' || ! echo "$o" | grep -q 'restrict=on'; then echo "NOT RESTRICTED - turned off"; $V off; exit 1; fi; echo "card restricted: $(echo "$o" | grep -o 'restrict=on' | head -1)"
