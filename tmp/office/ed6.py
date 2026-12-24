import subprocess,sys
p='/home/claude/out/office/STATUS.md'
s=open(p,encoding='utf-8').read()
now=subprocess.run(['date','+%Y-%m-%d %H:%M'],capture_output=True,text=True).stdout.strip()
a=s.index("Updated:"); b=s.index("## Setup of my test VM")
top=f"""Updated: {now}

## Where Office 2007 stands (short)
* Its own Setup runs on Windows NT 3.1 with key page, licence, choice of installation and Install Now. Best run so far (07:50): 9 of its 18 packages installed (OfficeMUI, OfficeMUISet, ExcelMUI, OutlookMUI, PowerPointMUI, GrooveMUI, GrooveMUISet, InfoPathMUI, Proof.es), then Setup vanished; cause found and fixed (c7e9588).
* 09:33: the next start ended with a crash at once. Cause: Setup's DLL of texts and pictures (OSETUPUI.DLL) was refused by NT 3.1 (no relocation table, its address taken); until then it had only worked because a failed load stayed in the process, which is no longer so. Fixed generally in REXLDR (1258a68), checked on NT 3.1.
* 09:50: Setup started again with that fix, over the half-installed state, as a user would: key page and key fine, it is RUNNING NOW.
* NOT done yet: the remaining packages, the big one (EnterpriseWW, the programs themselves). Word, Excel, PowerPoint have NOT been started yet.
* After Office: Java 8 from its installer, then the official Minecraft PC Gamer Demo (both already on the VM's disk), MultiMC, Acrobat Reader, Virtual PC, IE 11.

"""
s=s[:a]+top+s[b:]
s=s.replace("* Run of 07:50 with master 1767d5b merged (3721157): 9 packages,","* Run of 09:33 (06d64a9): crash at the start, OSETUPUI.DLL refused with error 193; fixed in 1258a68.\n* Run of 07:50 with master 1767d5b merged (3721157): 9 packages,")
i=s.index("## For the coordinator")
s=s[:i]+"""## For the coordinator
* Merged with your master 0d8c9a9 (06d64a9). NOT in master yet: b2aaf34 (MSVCRT on NT 3.1, locales, quoted time formats, split-off DLLs), 1258a68 (resource DLLs without a relocation table).
* The Wine-built MSVCRT.DLL is not in runtime/rosrt: I recommend it there after a test with several programs (ReactOS's one lacks functions the script engines need).
* docs/NT31-NOTES.md corrected: a DLL's subsystem version does not matter on NT 3.1, a missing relocation table does.
"""
open(p,'w',encoding='utf-8').write(s)
