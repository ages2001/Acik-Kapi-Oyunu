NEXT STEP (23:40): Notepad 11.2204.12 (XAML islands, src/winrt/wrtisle.c; stops at IUIElement10.get_XamlRoot = NULL in Notepad.exe+35338, `APP=WINDOWSN bash /tmp/uwp/go2.sh`), then NT 3.1; Paint 3D, Sticky Notes; 5-8 Store programs; x64-only ones on XP x64. My VM has WINVBE now (800x600, 32 bit); G.BAT starts without a trace.
ORDER (coordinator 16:20): (1) Calculator, Notepad 11.2204, Paint 3D, Sticky Notes. (2) 5 to 8 of the newest free Store programs with an x86 package, really different ones (list: /tmp/net4/cat.py, storeget.py; candidates: Snipping Tool / Snip & Sketch, Media Player / Groove, Photos (last x86), Alarms & Clock, Voice Recorder, Solitaire Collection, Spotify, VLC's UWP); never .eappx / .emsix, no sign-in data. (3) only x64: WhatsApp 9NKSQGP7F2NH, new Paint 9PCFS5B6T72H, new Notepad on Windows XP x64 (VM: os worker a0e823ab65a378107 knows the path; one VM at a time); WhatsApp needs Microsoft's WebView2 runtime (fixed version, x64); stop at its login page. A picture for each step that works, a line with the reason for each program that does not.

ATTENTION (23 Dec 11:53): my compiler run (g++, 1.4 GB) used up the shared memory, and the kernel killed a QEMU that was not mine (process 9478, 1.5 GB, whose VM I could not tell). Whoever lost a VM at that time: that was me, not your program. A disk image that was being written may need a check. Since then this file is compiled with clang (0.9 GB peak), started only with more than 2.5 GB free.

# uwp - status (newest on top)

## 13. Fonts and the Calculator again (batches 426, 427) - pictures 32 to 35
* **Menu button, keep-on-top button, bold result:** SEEN on NT 3.1 (16 colours: 32, 33; 32 bit with WINVBE: 35). Before: picture 28. The button beside the name opens the small window that stays on top and goes back again (SEEN on NT 3.1).
* **Programmer at 640 x 480** was empty below the numbers (rows that share the rest were kept as large as their contents): repaired, SEEN on NT 3.1. "From" / "To" of the date page are there when the program starts with it.
* **Texts:** XAML's own font is Segoe UI if it is there, else RexUI (all weights that have a file); line height 1.33. From 32768 colours on the letters are smooth, by REXWRT itself (wrttext.c), as NT 3.1 cannot; with 16 and 256 colours they are GDI's. Letters RexUI has not come from the next font that has them.
* **Signs:** RexSym (runtime/fonts/REXSYM.TTF, 598 signs) is made from Microsoft's fluentui-system-icons (MIT) by tools/mkrexsym.py and tools/rexsym.map; with few colours the signs drawn as lines (wrtsym.c) are used where there is one. Real SEGMDL2 / Segoe Fluent Icons files in REXFONTS come first (SEEN under Wine, only in my test prefix).
* **DirectWrite (REXDW.DLL):** Segoe UI, Segoe UI Variable (Text, Display, Small), Tahoma, Calibri, Consolas and so on are found as families.
* **For wk-me:** RexUI Semibold is heavier than Segoe UI Semibold (a stem of 5.95 instead of 5.23 at 46 pixels; Regular and Bold are the same): a mixture of Regular and Bold (0.45) would be right. Its Semilight has weight 300 instead of 350.

## 11. Windows 10's Calculator 2016.421 (10.1604.21020, x86, Microsoft Store, 23 Dec) on NT 3.1 - IT WORKS (pictures 19 to 24)
* SEEN on NT 3.1 (16 colours, 640 x 480): installing from the bundle, Standard (4 + 0 x 9 = 36, as this mode reckons), history, menu, Programmer (HEX, DEC, OCT, BIN), converter (75 cm = 29.52756 in), the list of units. SEEN under Wine also: Scientific, RoL/RoR behind the arrow, typing.
* What it needed is new in REXWRT: control templates, visual states, bindings and {x:Bind}, lists with containers, groups and selection, ComboBox, Pivot, SplitView, popups, elements made later, everything resources.pri has for an x:Uid, the signs of "Segoe MDL2 Assets" (209 of them drawn anew, wrtsym.c), looks of controls written for REX (defaults.xaml), XAML from text.
* Not there: animations (their end is shown at once), emoji (left out), Settings page not tried yet.

## 10. Hill Climb Racing 1.41.1.0 (x86, Microsoft Store, 23 Dec) on NT 3.1 - IT PLAYS (pictures 12 to 18)
* SEEN: installing from the bundle with its four frameworks, menu, a race with the mouse (gas pedal, dirt, rev counter, coins, the bridge at 116 m), pause menu, back to the menu, the tuning workshop, closing, and after a new start the 345 coins and the gem are still there.
* HEARD (recorded, measured): music and engine sound through XAudio2 with the user's own AUDIONT on an AC97 card; without a sound card it plays in silence.
* Speed: 1 to 5 pictures a second in QEMU without KVM, two processors for all of us. No measurement on a real computer. Half of the time goes into the ground's shader (texture times a curve), which has no fast way yet.
* What it needed: long exe names, resource maps, .NET Native (mrt100_app), Windows' names of boxed values, FLS callbacks at the right time, settings with arrays, XAudio2 without a sound card, Windows.Data.Xml.Dom (live tiles), Windows.Storage.Compression (its cloud save).
* Not there: advertisements (WebView.NavigateToString), the place (IGeolocator), live tiles are made but not shown, purchases, the cloud save stays on the computer.
* Its licence question (CurrentApp) is answered "not known"; it plays all the same.
* Needs D3DCOMPILER_47.DLL: on this VM it comes from another program (REXAPPS). REX has no source for it in its packages yet.
* Seen only on NT 3.1, at 640 x 480 in 16 colours.

## 9. Sound as games for the Store make it, on NT 3.1 (23 Dec) - SEEN AND HEARD (11-nt31-uwp-xaudio2-sound.png)
* `SOUNDAPP.APPX` (own): Media Foundation's source reader (new: batch 422, on REXMEDIA.DLL) reads a WAVE, an MP3 and an AAC file, the last through StorageFile.OpenReadAsync and MFCreateMFByteStreamOnStreamEx; XAudio2 2.9 (XAUDIO2_9.DLL is REX's 2.8 under another name) plays them. The recording of the sound card, measured: 440 Hz left / 660 Hz right; an octave lower 220 / 330 Hz; the third only on the left, 440 Hz. As it should be.
* src/test/mfrtest.c on NT 3.1: 450 checks right, 0 wrong; WAVE byte for byte, the sums of MP3, AAC and MPEG-4 the same as under Wine; also with a callback, as float, in one channel, and jumps.
* Not there: streams undecoded, files from the network, IMFMediaSource, IMFMediaEngine, sink writers.
* A fault of my own found: batch 421 had joined two names in include/rexapis.h (a comma was missing), so ReadDirectoryChangesW was not in the list any more. Repaired in this commit.
* For the coordinator: /home/claude/sr/vm.py puts XAUDIO2_7/8, X3DAUDIO, XAPOFX, XACTENGINE into ROSRT under long names NT 3.1 does not see ("XAUDIO28.DLL could not be found"); packages have the short names. My copy /home/claude/out/uwp/vm.py takes them from tools/mkpkg.py now (4 lines in deploy()), and has 'REXWRT.dll' in the list.

## 8. The network: Windows.Web.Http on NT 3.1 (23 Dec) - SEEN (10-nt31-uwp-httpclient.png)
* HttpClient, HttpRequestMessage, HttpResponseMessage, four kinds of content, all header collections, HttpBaseProtocolFilter (and filters of a program's own), cookies, redirections (src/winrt/wrthttp.c, on REXNET's WinHTTP). `HTTPAPP.APPX` on NT 3.1 with TCP/IP: **27 checks right, 0 wrong** against tools/webtest.py's server, then https://pypi.org/pypi/six/json over TLS through the proxy: status 200, 40256 letters. The same checks without a package: src/test/webtest.cpp (27 / 0 under Wine).
* Not as on Windows 10: an answer is read to its end before the program gets it; cookies are forgotten when the program ends; no packed answers; errors of a certificate are never ignored, also when the program asks for it.
* Store, OnlineId, AdvertisingId, devices behind a permission (wrtsvc.c): always "no" or an error, never a licence. Package.SignatureKind now comes from the package's signature file (it always said "Store" before - that was wrong).
* AdControl of Microsoft.Advertising is made and put in its place (09-nt31-uwp-microsoft-framework-package.png); it stays empty, as it must without the service.
* Found on the way, for all programs: NT 3.1 (English) has the code pages 437, 850, 1252, 10000 only; a Turkish or Russian text came out wrong. REXCORE now has 46 tables (src/common/rexsbcs.h, tools/mksbcs.py), checked with src/test/cptest.c on NT 3.1: 45 right, and the system's own two older than the euro.
* Uninstalling a packaged program from Program Manager: SEEN (question, group gone, files gone).

## 7. A framework package of Microsoft's own runs on NT 3.1 (23 Dec) - SEEN
* `ADSAPP.APPX` (own, src/test/uwp/adsapp.cpp) with **Microsoft.Advertising.Xaml x86 10.1811.1.0** (Microsoft's signed framework package, from NuGet), the library Hill Climb Racing lists among its needs: REXLDR finds it beside the program and unpacks it, its classes are made from the manifest, its C++/CX code (vccorlib140_app, msvcp140_app, concrt140_app) runs. InterstitialAd is made, asks for an advertisement and tells the program "error 5, Network Error" (the service has ended in 2020; there is no network in the machine, and Windows.Web.Http is not there yet: 80004001). Its AdControl failed with 80004003 at first (composition without an inner pointer): repaired and seen.
* What had kept it from loading: ResolveDelayLoadedAPI (Windows 8). Now batch 421, with the other five functions the coordinator asked for (RoGetParameterizedTypeInstanceIID ...); their results checked with src/test/piidtest.c: 5 known numbers right, 2 wrong questions refused.

## 6. XAML page with an OpenGL ES game in it, on NT 3.1 (23 Dec) - SEEN
* `XGLAPP.APPX` (own, src/test/uwp/xglapp.cpp): built the way cocos2d-x's Windows 10 template is (read in its sources, tag 3.14; Hill Climb Racing is a cocos2d-x game): SwapChainPanel on a Page in a Frame, ANGLE's swap chain when the page is loaded, a ThreadPool work item that draws without end, a second one with CoreIndependentInputSource for the pointer. A Button and a TextBlock lie on the picture. 40 sprites 5.5 pictures/s, 80 sprites 3.3 pictures/s at 640 x 461 in the emulated machine (several other machines ran at the same time). Button and pointer work. Picture 08.
* Shaders that only multiply (texture x colour, what cocos2d-x's sprites use) now go through the whole-number path of the rasteriser.

## 5. XAML on NT 3.1 (23 Dec) - SEEN
* `XAMLAPP.APPX` (own, src/test/uwp/xamlapp.cpp with xamlapp/App.xaml and MainPage.xaml): a page compiled to .xbf (tools/mkxbf.py, because Visual Studio's compiler is not to be had here) opens in its window: Grid, StackPanel, Canvas, Border, TextBlock (with line breaks), Button, CheckBox, RadioButton, TextBox, ProgressBar, Rectangle, Ellipse; resources, styles (named and for all of a type), Frame.Navigate. 21 checks right, 0 wrong. Picture 06. Then used with the mouse and the keyboard: buttons count, the check box shows the shapes, typing changes the title. Picture 07.
* How: src/winrt/wrtxaml.c (Application, Window, Frame, properties, events, input), wrtxbf.c (.xbf 2.x; also reads six pages of Microsoft's own in tools/xbfdump.py), wrtxlay.c (layout, drawing with GDI), wrtpri.c + src/common/rexpri.h (resources.pri; checked with the one of Microsoft.Advertising.Xaml: texts by language, a page inside).
* NOT there: templates of controls (they are drawn the built-in way), visual states, animations, bindings ({Binding}; x:Bind is the program's own code), ListView and the like only as a plain list, WebView, MediaElement, gradients as one colour, text in other than the system's code page in the title.
* Found on the way: Microsoft.Advertising.Xaml's x86 framework package, which Hill Climb Racing needs, is inside NuGet's package Microsoft.Advertising.XAML 10.1811.22001: the user does not have to attach that one.

## 4. OpenGL ES 2 through ANGLE for UWP on NT 3.1 (23 Dec) - SEEN
* `GLAPP.APPX` (own, src/test/uwp/glapp.cpp) with Microsoft's own libEGL.dll / libGLESv2.dll from NuGet ANGLE.WindowsStore 2.1.13 (the way cocos2d-x games such as Hill Climb Racing draw in a UWP program): 40 turning see-through sprites, 3.1 pictures/s at 640 x 461 in the emulated machine; picture 05 (16-colour VGA).
* ANGLE compiles its shaders with Microsoft's D3DCompiler_47.dll at run time. That DLL runs on NT 3.1 (placed as D3DCMP47.DLL). It is NOT in REX's packages: source for them still to be settled.
* Repaired on the way: a runtime copy placed beside a program under a short name was ignored when its DLL is on the list "only later systems have it" (rexldr.c).

## 3. Direct3D 11 in a packaged program on NT 3.1 (23 Dec 10:55) - SEEN
* `DXAPP.APPX` (own, src/test/uwp/dxapp.cpp): swap chain for the CoreWindow, cube with texture, mip levels, depth buffer, light, three see-through pictures, turning; picture 04 (16-colour VGA). 2.2 pictures/s at 640 x 461 in the emulated machine, 30 ms of each for showing: the pixel shader path of dxsm.c takes the time.
* How: src/dx/d3d11.c + dxgi.c, feature level 9_3 on the Direct3D 9 rasteriser. Shaders made for level 9 have a shader 2.x program inside ("Aon9"), that one runs. Feature level 10 and 11 are refused (DXGI_ERROR_UNSUPPORTED); geometry / compute shaders, arrays, multisampling too.
* Only packaged programs get it (others with REX_D3D11=1), so that browsers keep their way.
* Open Watcom gives enumerations as few bytes as they need: `#pragma enum int` around Microsoft's / Wine's headers (dx11.h) - worth knowing for others.

## 2. First packaged program on NT 3.1 (23 Dec 10:40) - SEEN
* `COREAPP.APPX` (own test program, C++/WinRT with g++, src/test/uwp/coreapp.cpp; tools/mkuwpt.sh) opened with REXLDR on NT 3.1: question, unpacking to C:\REXAPPS\UWPCOREA, Program Manager group with the package's own logo as icon and an "Uninstall" item, window with its event handlers, keys, texts. 26 checks right, 0 wrong (package identity, settings, files with long names, Uri, PropertyValue, PropertySet, streams, buffers, display, a task from another thread). Pictures 01, 02, 03.
* What it is made of: REXWRT.DLL (src/winrt; any class of the metadata as an object, methods from tables, everything not done answers E_NOTIMPL and is in the trace), REXSHIM batch 420 (package identity, classes a package brings along), REXLDR rexpkg.c (packages, bundles, frameworks beside them, icon from PNG).
* NOT tested: mouse clicks in it, uninstalling, bundles, frameworks, other systems than NT 3.1.
* On NT 3.1's FAT a package file has the extension .APP (.APPX has four letters).
* My copy of vm.py (out/uwp/vm.py) deploys REXWRT.DLL; the shared /home/claude/sr/vm.py does not yet (coordinator: add 'REXWRT.dll' to the list in deploy()). tools/mkpkg.py / mksetup.sh / verify_build.py: to do.

## 1. The two programs: what they are, and what the user has to attach (23 Dec, Store catalogue displaycatalog.mp.microsoft.com, read today)

**Hill Climb Racing** - Store id 9WZDNCRDCWK8, Fingersoft, version 1.41.1.0
* `FINGERSOFT.HILLCLIMBRACING_1.41.1.0_neutral_~_r6rtpscs7gwyg`, an ordinary (NOT encrypted) .appxbundle, 84,812,684 bytes, architecture **x86 only**, Windows 10.0.10240 and later. Good for REX.
* Frameworks: Microsoft.VCLibs.140.00 (14.0.27323.0+), Microsoft.NET.Native.Framework.1.3 (1.3.24211.0), Microsoft.NET.Native.Runtime.1.4 (1.4.24201.0), Microsoft.Advertising.Xaml (10.1811.1.0).
  So it is not plain C++ only: a part is C# compiled with .NET Native, and the advertising control is a XAML control. Windows.UI.Xaml is needed.
* (Hill Climb Racing 2, 9MWRBV5KWGCK, 1.28.3.0: .appxbundle x86 + x64, 248 MB, same frameworks; the one for Xbox is encrypted.)

**WhatsApp** - Store id 9NKSQGP7F2NH, version 2.2648.1.0 / 2.2648.101.0 (18 Dec 2026)
* .msixbundle, 280 MB, architectures **x64 and arm64 only: there is no 32-bit WhatsApp for Windows any more.**
* Frameworks Microsoft.WindowsAppRuntime.2, Microsoft.VCLibs.140.00, Microsoft.VCLibs.140.00.UWPDesktop; capability runFullTrust: a WinUI 3 / WebView2 frame, no UWP program and no .NET Native. Windows 10.0.19041 or 10.0.19045 upwards.
* The old addresses of the 32-bit Electron version (web.whatsapp.com/desktop/windows/release/ia32/...) lead to the web page today.
* So the packaged WhatsApp can never run on a 32-bit system. What can: web.whatsapp.com in a browser that REX runs.

**Can the packages be had from here?** No. The Store's list of files (fe3.delivery.mp.microsoft.com, fe3cr...) and its file servers (tlu.dl.delivery..., dl.delivery...) are refused by the proxy.

**What the user should attach** (a Windows 10 / 11 PC, 64-bit is fine):
1. Install "Hill Climb Racing" from the Microsoft Store, start it once.
2. In PowerShell (no administrator needed) copy the installed folders:
```
$d="$HOME\Desktop\HCR"; md $d
foreach($n in 'Fingersoft.HillClimbRacing','Microsoft.VCLibs.140.00','Microsoft.NET.Native.Framework.1.3','Microsoft.NET.Native.Runtime.1.4','Microsoft.Advertising.Xaml'){
 Get-AppxPackage $n | ? {$_.Architecture -eq 'X86'} | % { Copy-Item $_.InstallLocation "$d\$($_.PackageFullName)" -Recurse } }
Compress-Archive "$d\*" "$HOME\Desktop\HCR.zip"
```
   or, with winget 1.8+ : `winget download --id 9WZDNCRDCWK8 --source msstore --architecture x86 --skip-license` (gives the .appxbundle and the frameworks as .appx; may ask for a work account).
3. Files wanted: FINGERSOFT.HILLCLIMBRACING_1.41.1.0_*_r6rtpscs7gwyg (.appxbundle or folder), Microsoft.VCLibs.140.00_14.0.*_x86__8wekyb3d8bbwe, Microsoft.NET.Native.Framework.1.3_1.3.24211.0_x86__8wekyb3d8bbwe,
   Microsoft.NET.Native.Runtime.1.4_1.4.24201.0_x86__8wekyb3d8bbwe, Microsoft.Advertising.Xaml_10.1811.1.0_x86__8wekyb3d8bbwe.
WhatsApp: nothing to attach that would help on a 32-bit system.

## 12. Batch 425 (evening of 23 December)
Calculator 11.2607 (July 2026, C# compiled to .NET Native 2.2, WinUI 2.8, WebView2 loader, graph control) UNDER WINE: seen Standard (7 x 8 = 56, history), Programmer, Date calculation, Length, Graphing (the page and its keys; no graph: it wants Direct3D and a RichEdit with mathematics), menu with the selected line, Settings with its cards and the choice of the theme.
New in REXWRT: wrtvexp.c (shapes, expressions and led key frames of Windows.UI.Composition: the animated icons of WinUI), Direct2D geometries in REXSHIM (shimapi425.c), round corners with smooth edges, Viewbox, opacity of groups, IconElement with an inside of its own, ScrollContentPresenter, SplitView.TemplateSettings, EffectiveViewportChanged, LayoutInformation, FocusManager, IControlOverrides (OnPointerPressed ...), StyleSelector, generic.xaml of .NET libraries, x:Load inside a closed Popup, AddHandler with a boxed delegate.
Checks at 19:42: verify_build complete, checkconv 0.
