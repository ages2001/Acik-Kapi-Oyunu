# rt.sh FILE...: new runtime DLLs into ROSRT\ of the VM's REX (VM off); prepared copies are deleted
cd /home/claude/vm/pk; export VM=$PWD V=/home/claude/sr/vm.py MEM=256
python3 $V state | grep -q running && { python3 $V q key ret >/dev/null; timeout 280 python3 $V off || exit 1; }
D=d351.raw@@32256
for f in "$@"; do b=$(basename "$f" | tr a-z A-Z); mdir -b -i $D ::/REXAPPS/REX/ROSRT/ | grep -i "/$b$"; mcopy -o -i $D "$f" ::/REXAPPS/REX/ROSRT/$b
 mdir -b -/ -i $D ::/ 2>/dev/null | grep -i "/$b$" | grep -iv "ROSRT/$b\|/REX64/" | while read p; do echo "del $p"; mdel -i $D "$p"; done; done
