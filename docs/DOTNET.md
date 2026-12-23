# .NET Framework, WPF and the Windows Installer on old Windows

RetroExtender runs Microsoft's own .NET Framework set-ups, unchanged, on
systems they were never made for.  Nothing of the framework is part of
RetroExtender: get the set-up programs from Microsoft and start them as any
other program (`REXLDR.EXE SETUP.EXE`, or the program's icon once REXSETUP has
prepared it).

## What was seen

"Seen" means: the set-up ran to its own last page (or, where it says silent, to
the installer's success) on a virtual machine, and test programs ran after it.

| | Windows NT 3.1 |
|---|---|
| .NET Framework 2.0 SP1 | set-up with its windows; Windows Forms programs |
| .NET Framework 3.5 SP1 (2.0 SP2, 3.0 SP2) | set-up with its windows; Windows Forms, WPF (controls, text, graphics, pictures, 3D, XAML), the NGEN service |
| .NET Framework 4.0, Client Profile | silent set-up; NGEN; WPF on CLR 4.0.30319 |
| .NET Framework 4.0, whole, with its windows | set-up to its page "Installation Is Complete"; NGEN; Windows Forms and WPF programs |
| .NET Framework 4.5 - 4.8 | 4.8 (offline set-up) installs on Windows NT 3.1 to its last page; its C#, Visual Basic and JScript compilers, Windows Forms, WPF (controls, text, graphics, pictures, 3D, XAML) seen there |

**Not tried yet on any other system.**  The parts are the same for all of
them, but that is a reason to expect something, not a result.

## Which Windows the set-ups see

Each set-up refuses some versions of Windows and brings something else for
others.  `packages/NETFX20` ... `NETFX45` say which one it is told; REXLDR
finds the description by a text in the set-up's own files.

| Set-up | Windows told | Why |
|---|---|---|
| 2.0 SP1 | 2000 | the only one for which it installs its GDI+ |
| 3.5 SP1 | XP | Vista gets update packages, Windows 7 a refusal |
| 4.0 | XP | the shared files (MSCOREE.DLL ...) go in on systems before Vista only |
| 4.5 - 4.8 | 7 | they accept nothing older; `/SkipMSUInstall` leaves the update of Windows 7 itself out |

The programs see Windows 7 afterwards, as all programs do.

If you start `Setup.exe` from an unpacked folder of 4.0 yourself, add
`/x86 /x64 /ia64`: the packed set-up does so, and without it Setup says "You
cannot use this setup program to install the .NET Framework".

## Another version of the runtime for a program

A program made for 2.0 - 3.5 runs on 2.0; with 4.x installed as well,
`set COMPLUS_Version=v4.0.30319` before it starts takes that one (this is
.NET's own variable, for tests).

## What RetroExtender does for it

* **Windows Installer**: `MSI.DLL` and `MSIEXEC.EXE` built from Wine's sources
  (`tools/mkwine.sh msi`), with what .NET's packages need besides: the assembly
  cache, services, patches applied while installing, rollback of files,
  registry and services when an installation fails, the log with every message
  the caller asks for.
* **Signatures**: REXNET checks the signatures of `.msi`, `.msp`, `.cab` and
  `.exe` files for real - a changed file is refused.
* **The runtime itself**: threads and stacks (the finalizer thread needs its
  stack guarantee), asynchronous procedure calls, private namespaces, I/O
  completion ports, side-by-side activation contexts, structured exceptions as
  the CLR expects them.  See the notes at the head of `src/shim/shimapi*.c`.
* **NGEN**: its service and its workers run; compiling the assemblies of .NET
  4.0 took about 20 minutes in an emulated PC.
* **WPF** draws in software (render tier 0).  On a display of 16 colours
  pictures and areas are mixed from those 16.

## What is known to be missing

* The two steps that tell WMI about WCF fail quietly: `mofcomp.exe` is not
  there before Windows 2000.  Their packages allow that.
* Windows Update packages (`*.msu`) cannot be installed: no Windows before
  Vista has what they are for.
* Performance counters of the CLR, SQL Server connections and services running
  under an account of their own were not tried with success yet.

## If something goes wrong

The set-ups write their own logs into the `TEMP` folder
(`Microsoft .NET Framework 4 Setup_*.html`, `dd_*.txt`).  With
`set REX_TRACE=C:\REX.LOG` before the start, RetroExtender adds what it did.
