# uwp - packaged programs of today's Windows (UWP, MSIX / APPX), 32-bit first

The user, 23 Dec 09:32: "Start in parallel with modern 32-bit UWP applications as well, first of all Hill Climb Racing and WhatsApp." And 09:42: "You may make it four agents."
Worktree /home/claude/wt/uwp, branch wk-uwp, `source /home/claude/out/uwp/env.sh`, VM /home/claude/vm/uwp (NT 3.1 with drive D:), pictures and STATUS.md in /home/claude/out/uwp, batches 420-449, temporary files /tmp/uwp.

## The two programs
1. **Hill Climb Racing** (Fingersoft; Store id: look it up, https://storeedgefd.dsx.mp.microsoft.com/v9.0/products/... answers from here) - C++, DirectX (feature level 9_3 upwards), x86.
2. **WhatsApp** (Store id 9NKSQGP7F2NH). Find out what it is today: a UWP program with .NET Native, or a WebView2 frame; which architectures.
Get the packages only from Microsoft's own servers and only without a trick: fe3.delivery.mp.microsoft.com gave no connection and tlu.dl.delivery.mp.microsoft.com 403 at 09:36 (the proxy's rule: do not go around it).
If they cannot be had, write down exactly which files the user has to attach (x86 .appx / .msix / bundle, and the frameworks they need: VCLibs, .NET Native, UI.Xaml) and how he gets them on a Windows 10 / 11 PC.
Encrypted packages (.eappx, .eappxbundle) and licence checks are not opened or bypassed.

## Do not wait for them: build the layers with free packages
Reachable: aka.ms/Microsoft.VCLibs.x86.14.00.Desktop.appx, api.nuget.org (Microsoft.UI.Xaml, WindowsAppSDK, Win2D ... with x86 parts), cdn.winget.microsoft.com, download.microsoft.com, public GitHub repositories by `git clone` (samples).
Own small test programs in C / C++ (mingw, ABI-level WinRT) are the quickest probes.
1. **Packages**: REXLDR takes a .appx / .msix / .appxbundle / .msixbundle: manifest (names, architecture, entry point, activatable classes, dependencies), unpacking, logo as icon, a Program Manager group on NT 3.x, a shortcut and an Add/Remove entry elsewhere, uninstall. A clear message for another architecture or an encrypted package.
2. **Process**: the AppContainer flag of the EXE, API sets, GetCurrentPackageFullName / Info / Path, app data folders, the token questions.
3. **WinRT base** (combase): HSTRING, RoInitialize, RoGetActivationFactory (system classes and those of the package's DLLs), RoOriginateError, IAsync*, IVector / IMap, agile references. Wine 11 has parts: combase, wintypes, windows.applicationmodel, twinapi.appcore, coremessaging, windows.ui, windows.gaming.*, windows.media.* - look there first (tools/mkwine.sh shows how a Wine DLL is built for REX).
4. **CoreApplication, CoreWindow, CoreDispatcher**, DisplayInformation, pointer and key events, view state, Windows.Storage, ApplicationData settings, Launcher.
5. **Direct3D 11 / DXGI** with a swap chain for a CoreWindow: see what src/dx has (Direct3D 9 in software with shaders 2.0 and 3.0; ask the notes of `games` in out/games/STATUS.md) and decide by measurement: an own D3D11 on that rasteriser, or Wine's d3d11 + wined3d on REX's OPENGL32.
6. **XAML** (Windows.UI.Xaml): the big one. WinUI 2 and .NET Native programs need it. Find out what WhatsApp uses before starting.
Write docs/UWP.md: what is there, what is missing, with honest words.

First result wanted within the first two hours: a package of a small C++ UWP sample (built from Microsoft's samples or an own one) unpacked by REXLDR, its window on NT 3.1 with a Direct2D/Direct3D or plain picture in it - a picture for the user.
