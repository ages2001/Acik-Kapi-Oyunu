p='/home/claude/out/office/CHANGELOG.part'
s=open(p,encoding='utf-8').read()
add_new="""- MSVCRT.DLL built from Wine 11.0 for Windows NT 3.1 and later (1296 functions, `tools/mkwine.sh`).
- The runtimes MFC42, MFC42U, MSVCP60, MSVCIRT, those of Visual C++ 2002 and 2003 and MSVBVM50, from Microsoft's own packages.
- The API sets of Windows 7 and later (`api-ms-win-...`) by family instead of a list of names, and the DLLs Windows 7 split off (kernelbase, sechost, cryptsp, cryptbase).
- NT 3.1: the script engines of Internet Explorer 6 to 8 (JScript, VBScript).
- NT 3.1: network components (INetCfg: install, find and remove a driver from its INF file), SetupCopyOEMInf, functions of OLEPRO32.
- EnumSystemLocales, also the W and Ex forms, lists every locale the system has data for.
"""
add_fix="""- NT 3.1: a DLL of resources only was refused (error 193) when its address was taken - the setup of Office 2007 ended at its start.
- NT 3.1: a DLL that could not be loaded stayed in the process; the next thread ran into it and the program vanished without a message (the setup of Office 2007 after nine of its eighteen packages).
- NT 3.1: LoadLibraryEx with LOAD_LIBRARY_AS_DATAFILE ran the DLL; it is mapped as data now.
- NT 3.1: quoted text in the pictures of GetDateFormat and GetTimeFormat cut the rest off.
- VirtualAlloc with MEM_WRITE_WATCH failed before Windows XP.
"""
i=s.index("\n### Changed"); 
s=s[:i].rstrip('\n')+"\n"+add_new+s[i:]
s=s.rstrip('\n')+"\n"+add_fix
open(p,'w',encoding='utf-8').write(s)
