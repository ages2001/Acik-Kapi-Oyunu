p='/home/claude/wt/office/docs/IE11.md'; s=open(p,encoding='utf-8').read()
s=s.replace('''Microsoft's `IE-REDIST.EXE` (IE 11.0.9600.16428 for Windows 7 x86, 317 files).
Nothing of it has been run yet.
''','''Microsoft's `IE-REDIST.EXE` (IE 11.0.9600.16428 for Windows 7 x86, 317 files).

**Reached so far (step 1 below):** the script engines of this package run on
Windows NT 3.1, unchanged but for what REXLDR does to every file.  Its setup,
its browser window and MSHTML have not been run.
''')
s=s.replace('''| 2 | 11 of its DLLs import from `api-ms-win-downlevel-*` and `api-ms-win-core-winrt-*` sets | the first group is only names for ADVAPI32, OLE32, SHELL32, SHLWAPI, USER32, VERSION and NORMALIZ: a table |
| 3 | MSVCRT.DLL of Windows 7: the `_s` functions, `_except_handler4_common`, `__CxxFrameHandler3`, `__libm_sse2_*` | ReactOS's MSVCRT lacks them, Wine 11's has them (tools/mkwine.sh) |
''','''| 2 | 11 of its DLLs import from `api-ms-win-downlevel-*` and `api-ms-win-core-winrt-*` sets | done: `REX_SETS` in `include/rexdlls.h` names the DLL behind each family |
| 3 | MSVCRT.DLL of Windows 7: the `_s` functions, `_except_handler4_common`, `__CxxFrameHandler3`, `__libm_sse2_*` | done: `tools/mkwine.sh msvcrt` builds one from Wine 11.0 (not in `runtime/rosrt/` yet, it lies beside the engines) |
''')
s=s.replace('''   `IActiveScript` and runs a script.  Useful by itself (Windows Script Host,
   installers with script actions).
''','''   `IActiveScript` and runs a script.  Useful by itself (Windows Script Host,
   installers with script actions).

   *Measured on NT 3.1* (`src/test/engtest.c`): JSCRIPT.DLL 5.8.9600.16428,
   18 of 18 checks (arithmetic, strings, regular expressions, dates, exceptions,
   objects of the host); VBSCRIPT.DLL 5.8.9600.16428, 10 of 10.  JSCRIPT9.DLL
   loads and makes its engine, then `SetScriptSite` gave E_OUTOFMEMORY: it
   reserves its heap with `MEM_WRITE_WATCH` (Windows XP).  REXCORE does without
   the flag now and REXSHIM's `GetWriteWatch` calls every page written; under
   Wine the engine passes 20 checks with that, on NT 3.1 it is still to be run.
''')
open(p,'w',encoding='utf-8').write(s)
