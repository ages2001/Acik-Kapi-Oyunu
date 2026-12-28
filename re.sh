# re.sh : D: without REX, SETUP put on it, installed by its pages
cd /home/claude/vm/pk; D=d351.raw@@32256
for f in ::/REXAPPS ::/_REX ::/SETUP; do mdeltree -i $D $f; done 2>/dev/null; mdel -i $D "::/*.DLL" "::/*.EXE" "::/*.RXP" "::/*.TXT" 2>/dev/null
python3 /home/claude/sr/punch.py d351.raw | tail -1; mcopy -s -Q -i $D SETUP ::/ && bash inst.sh
