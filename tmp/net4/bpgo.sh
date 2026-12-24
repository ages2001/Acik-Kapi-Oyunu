cd /tmp/net4; BASE=0x3b670000 BPS=$1 MAXN=$2 timeout $3 gdb -q -batch -x /tmp/net4/bpw2.py > /tmp/net4/bpw2.log 2>&1
