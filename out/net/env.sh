export VM=/home/claude/vm/net REPO=/home/claude/wt/apps OUTDIR=/home/claude/out/net WATCOM=/opt/watcom PATH=/opt/watcom/binl64:$PATH
V="python3 /home/claude/sr/vm.py"   # (own copy: no -icount, port I/O of the disk is much slower with it)
# network: the guest's only way out is the host's HTTPS proxy at 10.0.2.100:3128 (boot ... net)
export EXTRA="-nic user,model=rtl8139,restrict=on,guestfwd=tcp:10.0.2.100:3128-cmd:/home/claude/out/net/relay.sh"
export REX_RELAY_LOG=/tmp/net/relay.log
