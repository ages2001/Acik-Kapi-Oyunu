# RetroExtender architecture

## The load-time problem

When Windows starts a process it resolves every **statically imported**
function before the program's first instruction runs. If a binary imports
`kernel32!GetTickCount64` and the host `kernel32.dll` has no such export, the
loader fails the whole process. There is no running code to intercept — classic
IAT hooking is too late. Any compatibility layer therefore has to make the
import *resolve* in the first place, and must do so without altering shared OS
files (which would be fragile and is explicitly out of bounds here).

## The import-table rewrite (`src/core/rexpe.c`)

REXPATCH rewrites a copy of the binary. For a set of target import names:

1. Parse the PE (PE32 or PE32+), walk the import descriptors, and for each
   requested name locate its descriptor `D`, its thunk index `k`, and the IAT
   slot address the application code actually calls.
2. **Neutralise** `D`'s name-table (INT) entry for that function by repointing
   it at a **keeper** — another import of `D` that we are *not* stealing. A
   keeper is guaranteed to be an export of `D`'s own DLL (the app imports it),
   so `D` binds cleanly on real Windows, not just when `D` happens to be
   kernel32. That IAT slot temporarily holds the keeper's address.
3. Append a fresh **import descriptor `S`** for the target shim whose
   `OriginalFirstThunk` names the real function and whose `FirstThunk` is the
   **same IAT slot**. Because descriptors are processed in order and `S` comes
   after `D`, the shim's implementation overwrites the keeper in that exact
   slot — so the application calls the shim's function with no code change.
4. **One pass, one section, many shims.** `rexpe_patch_groups` redirects several
   groups of names — e.g. REXSHIM functions *and* REXUNI `*W` functions — to
   their respective DLLs in a single pass, emitting one `.rex` section. This is
   far more robust than patching an already-patched image repeatedly. All new
   bytes (the shim DLL names, per-function name tables, the rebuilt descriptor
   array) go in that section; the import data directory is repointed, the
   bound-import directory cleared, and `SizeOfImage`/section count updated. **No
   OS file is touched.**
5. **Whole-DLL redirect.** When an imported DLL does not exist on the target at
   all (e.g. `dwmapi.dll`, which is Vista+), `rexpe_redirect_dll` repoints that
   descriptor's *Name* to REXSHIM (which exports the DLL's functions), so the
   loader loads REXSHIM instead of the missing DLL.

This is validated on real binaries at scale: Notepad++ 8.6.9 (567 imports, a
Vista-subsystem build) is patched to 91 valid import descriptors — 72 functions
redirected to REXSHIM/REXUNI and the `dwmapi.dll` dependency removed — and runs.

This is verified against real binaries: patching an EXE that imports
`GetTickCount64`/`SetFilePointerEx` yields a binary that loads against REXSHIM
and runs; the host `kernel32` INT no longer references the stolen names.

## The runtime (`src/core/rexcore.c`)

Static redirection handles imports known at link time. For functions resolved
at runtime via `GetProcAddress`, and for version gates, REXCORE is **force-loaded
as an import dependency** by REXPATCH/REXSETUP (so it runs with no injection on
every tier). In `DllMain` it:

- reads the app profile,
- IAT-patches the main module's `GetVersion` / `GetVersionExA` / `GetVersionExW`
  to report the spoofed version, and
- IAT-patches `GetProcAddress` so a failed host lookup of a name REXSHIM
  provides returns REXSHIM's implementation.

## The shim (`src/shim/shimapi.c`)

Plain implementations of the missing APIs, each chosen to be *correct by
fallback* (never crash; degrade to the closest faithful behaviour). Exports use
the exact Win32 names via a build-time generated `.def`, while the C sources
keep prefixed names to avoid colliding with the SDK headers.

## Detection, profiles, install

- `src/common/rexos.c` classifies the host into a **tier** (Win32s → NT 3.1 →
  3.5x → 9x → NT4 → 2000 → XP → XP x64) and a **shell** (Program Manager vs
  Explorer), probing newer APIs through `GetProcAddress` so the binary still
  loads on NT 3.1.
- `src/common/rexini.c` is a self-contained INI reader used everywhere,
  including inside REXCORE where calling the host profile API during loader-lock
  would be unsafe.
- `src/setup/` performs an OS-aware install: Explorer hosts get a Desktop `.lnk`
  (IShellLink) plus an Add/Remove Programs registry entry; Program Manager hosts
  get a program group with application and uninstall items (DDE to PROGMAN). An
  `UNINST.LOG` records everything so REXUNINS reverses exactly what was created.
