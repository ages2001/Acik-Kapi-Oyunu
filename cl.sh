# cl.sh : VM off, D: as after the installation, 7Z2606.EXE put anew
cd /home/claude/vm/pk; D=d351.raw@@32256; $V off | tail -1; for d in RUND SHADOW ICONS RT; do mdeltree -i $D ::/REXAPPS/REX/$d; done 2>/dev/null; mdeltree -i $D ::/_REX 2>/dev/null; mdel -i $D "::/*.DLL" "::/*.EXE" "::/*.RXP" "::/*.TXT" 2>/dev/null; mcopy -i $D 7Z2606.EXE ::/
