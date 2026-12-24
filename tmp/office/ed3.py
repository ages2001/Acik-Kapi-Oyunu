p='/home/claude/wt/office/docs/NT31-NOTES.md'
s=open(p,encoding='utf-8').read()
old="| **Refuses a DLL whose subsystem version is newer than the system** (`STATUS_INVALID_IMAGE_FORMAT`, 0xC000007B). Later loaders ignore a DLL's subsystem version. | On NT 3.x REXSETUP lowers the subsystem version of DLLs as well as EXEs. |\n"
assert old in s
new="""| **Refuses a DLL without a relocation table whose preferred address is taken** (`STATUS_INVALID_IMAGE_FORMAT`, 0xC000007B, error 193): the loader's relocation routine reports "no table" with the same status as a damaged image. Linkers from Visual C++ 2002 on leave the table out of a DLL of resources only, and its usual address, 0x400000, is the program's own. Later loaders let such a DLL through. | REXLDR gives the DLL an empty relocation table in a `.rex` section (`rexpe_mark`; Windows before 2000), what the linkers of the nineties wrote themselves. Test: `src/test/resdll.c`. |
| The subsystem version is looked at in programs only. A DLL marked 6.1 loads (measured with `MSVCIRT.DLL`; an earlier version of this table said otherwise - the DLL it was seen with had no relocation table). | REXSETUP and REXLDR lower it in both, which does no harm. |
| **A DLL whose load fails stays in the process** with a reference count of 0, and so do the DLLs loaded for it. `GetModuleHandle` finds it, a later load under the same name gets it, and every thread that starts or ends calls its `DllMain` - code that may never have been bound. | REXCORE marks the list of modules before a load and takes out what a failed load left (`ldr_mark` / `ldr_sweep`, `src/core/rexdata.h`). |
| `LoadLibraryEx` knows only the flag `DONT_RESOLVE_DLL_REFERENCES`. `LOAD_LIBRARY_AS_DATAFILE` is an ordinary load: imports are bound, `DllMain` runs. | REXCORE maps the file itself for such a load and hands out a module the resource functions take (`data_load_w`). |
| An exception nobody handles ends the program with **exit code 128 and no message** when it happens on a thread before the program's own code, or in a program without a debugger entry: it goes to the subsystem process, which just ends it. | Nothing to repair; worth knowing when a program "vanishes": `ExitStatus` 0x80 in the dead process. |
"""
s=s.replace(old,new)
open(p,'w',encoding='utf-8').write(s)
