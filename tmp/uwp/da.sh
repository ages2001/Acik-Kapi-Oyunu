D=wpfx/drive_c/REXAPPS/WINDOWSN/riched20.dll; cd /tmp/uwp; python3 -I dis.py ${3:-$D} $1 $2 | awk '{$1=$1};1' | cut -c4-100 | sed 's/dword ptr //g;s/ 0x3b/ /g' | paste -sd'|' | fold -w 230
