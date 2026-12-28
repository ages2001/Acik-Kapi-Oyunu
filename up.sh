pgrep -f "[q]emu-system.*vm/pk" >/dev/null && { echo "REFUSED: guest runs"; exit 1; }
cd /home/claude/vm/pk; D=d351.raw@@32256; R=/home/claude/RetroExtender/bin/x86; mcopy -o -i $D $R/REXLDR.com ::/REXAPPS/REX/REXLDR.COM; mcopy -o -i $D $R/REXLDR.exe ::/REXAPPS/REX/REXLDR.EXE; mcopy -o -i $D $R/REXCORE.dll ::/REXAPPS/REX/REXCORE.DLL; mcopy -o -i $D $R/REXSHIM.dll ::/REXAPPS/REX/REXSHIM.DLL
