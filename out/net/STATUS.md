# net : status (REXSHIM batches 180-199)

Updated 2026-12-22 21:00. Branch wk-net (master 56fce8d2 merged; last full build at 5fce3c9: verify_build and checkconv clean). **For the user: 42-palemoon-own-page-https-nt31.png, 44-palemoon-preferences-default-browser-nt31.png, 46-palemoon-wikipedia-nt31.png (Pale Moon 35.1.0, November 2026, on Windows NT 3.1), 36 and 38 (Firefox 115)** - wikipedia.org and google.com in Firefox 115 ESR on Windows NT 3.1.

## Items
| # | item | seen | open / next |
|---|------|------|-------------|
| 1 | NT 3.1 VM on the network | NETTEST: Winsock 1.1, own address, the proxy answered (01-nettest.png). `restrict=on` + guestfwd only | done |
| 2a | HTTP / TLS stack (REXNET.DLL) | **NT 3.1**: WinINet, WinHTTP, SChannel (SSPI), URLMON over TLS 1.2 and 1.3; expired / wrong name / self-signed refused with Windows' numbers (02-https-nt31.png, 05-urlmon-nt31.png); NCTEST -l 39 checks right | proxy passwords + POST seen under Wine only; x64 REXNET never built |
| 2b | Winsock 2 layer on Winsock 1.1 (batch 183) | WS2TEST 62 of 62 on **NT 3.1** (03-winsock2-nt31.png) | done |
| 2c | Notepad++ 8.9.9.1, original installer (**NT 3.1**) | all pages up to the last one (07..10-npp-*.png), Program Manager item, starts from its icon; its updater asks notepad-plus-plus.org over HTTPS and offers 8.9.9.1 (11, 12-npp-*.png); Plugins Admin lists the plug-ins (13) | the update file itself is on github.com, which this machine's proxy does not hand out (the updater refuses its certificate, as it should). HxD's update check, PuTTY: not tried yet |
| 3 | Firefox 115.45 ESR, original installer (**NT 3.1**) | custom install to D:\Firefox, all pages (20..25-ff-setup-*.png), icons in Program Manager. **Real pages over HTTPS**: **www.google.com** (38-ff-google-com-colours-nt31.png; 37 is before the colour fix), **www.wikipedia.org** with logo, globe, ten scripts, hover, dialogs and colour emoji (34, 35, 36-ff-wikipedia-*.png), www.mozilla.org with its web font (33), example.org with Latin, Arabic and Chinese text (31, 32). Window no longer 4 rows too high while loading (batch 189 seen), content processes start in 1.5 s | youtube.com (going on); settings / dialogs / download; start from its icon; MyPal / Pale Moon, SeaMonkey |
| 3b | Pale Moon 35.1.0, original installer (**NT 3.1**) | all pages of the setup (40), icon in Program Manager (41), starts from it (47); its own page over HTTPS with picture and web font (42), www.wikipedia.org with ten scripts (46), application menu (43), Preferences: General, Content, Advanced (44, 45), Save As dialog (47), sets itself as default browser and knows it (44) | In QEMU its start script runs longer than its own limit (20 s) and is ended ("Script terminated by timeout": menus half made); the test profile has the limit off (dom.max_chrome_script_run_time, the box "Automatically stop non-responsive scripts"). Not seen: a download, a link from another program |
| 3c | **Chromium family** (asked for by the user 14:19): Chrome 159.0.8154.112 win32, Chromium snapshot 1780040, Supermium 150, "Chromium for Windows 2000" (repository without a browser in it) | **Chrome 159 on NT 3.1 - no page yet.** See "Where Chrome stands" below | the children (GPU, network, storage) end themselves at one check; fixed in 5311ffa, not run yet |
| 3d | Visual Studio, VS Code (asked for again, 18:01) | - | after Chrome's window: VS Code 1.83.1 (Electron 25, the same engine), then what the Visual Studio installers need |
| 4 | Electron: self-test, VS Code 1.83.1, Discord, Etcher, Signal, WhatsApp | - | not started |
| 5 | Supermium 32-bit, last 32-bit Chrome / Edge | - | not started |
| 6 | Python 3, Rust, Node.js, Git, VS Build Tools | - | not started |

## Where Chrome stands (NT 3.1, `chrome.exe --headless --dump-dom about:blank`, 22 Dec, 21:00)
Reached, each step seen in REX's trace and in Chrome's own messages:
1. CHROME.EXE and chrome_elf.dll run; the crash handler runs as a second process
2. chrome.dll (270 MB) is prepared and loaded at an address of its own, without its relocation table (NT 3.1's kernel takes no image over 256 MB)
3. the browser process gets through its start, with its GPU, network and storage processes and renderers: ten processes, 180 threads, no crash any more
4. first browser window object, first frame drawn ("AddKeepAlive ... kBrowserWindow", "Frame latency ...")
5. **stood still there twice**: a deadlock of REX's own making (see below), fixed in 047f1ee and 5fce3c9; the run with that is going on
Not reached: the text of the page, a window on the screen, a real page, HTTPS in Chrome (its requests failed with -105, it did not know the proxy yet), Google's MSI. Nothing of Chromium's snapshot or Supermium has been started.

What stopped it, in this order (all measured on NT 3.1, each with a probe in src/test):
* children ended themselves: shared memory for reading could be made writable (5311ffa, W8TEST 8 -> 0 wrong)
* renderers crashed now and then: NT 3.1 calls the TLS callbacks of a DLL loaded at run time, or does not, by what a heap block held before (e212e53, TLSTEST 0 wrong). **Every browser and Electron program on NT 3.1 was open to this**
* renderer ended itself: the performance counter goes back, up to 15 ms, some 20 times a second under load (047f1ee, QPCTEST 453 -> 0)
* children gave up after 120 s in the slow machine (600 now)
* the browser stood still: REXSHIM looked up a function of the system at every call and waited for the loader's lock, inside the lock of Chrome's allocator (047f1ee, 5fce3c9). **Can happen to every program of many threads**; it also makes every REXSHIM call that looks something up cheaper
* "The application failed to initialize properly (0xc0000044)": NT 3.1 gives all processes of a user 7 MB of nonpaged pool together, Chrome needs 6.3 beside the 2.7 of the system. Raised in the test guest by the registry values Windows has for it (docs/NT31-NOTES.md). **Open: whether REX should offer that to the user** (it is a setting of the whole system and needs a restart; I would ask in a box, once, and not do it silently)
Notes:
* Chrome takes less than 200 MB of free RAM or commit for "critical" and then ends spare renderers again and again: with 512 MB that is always so. By design, no fault
* The snapshot's chrome.dll is 306 MB: over the 256 MB limit even without its relocations. It can run on NT 3.1 only if the image is split; XP and later take it. (The limit was read in NT 3.1's kernel; for 3.5x, 4.0 and 2000 it is assumed, not measured.)
* What the author of "Chromium for Windows 2000" had to change shows what else 2000 needs: PROCESS_MEMORY_COUNTERS without the _EX part on 2000 and XP RTM, GetThreadTimes where QueryThreadCycleTime is missing, TLS of DLLs loaded at run time. REX had the last two, the first is done now (5fce3c9 and the commit after it); not run on 2000 or XP yet
* A big program is prepared once more after an update of REX in seconds instead of minutes: chrome.dll 13 min -> about 30 s, load included (006e9ba; byte for byte what a fresh preparation gives, 42 files checked)

## Faults found and fixed since 04:32 (all found on NT 3.1)
* c8870e6 REXRUND keeps its stack; pages of a dialog have no title bar
* 4c93554 INI files with long names (first and last page of NSIS installers were missing)
* 8c263e3 "explorer.exe <file>" with a long name ("Run Notepad++" on the last page did nothing)
* 630327c the font a dialog answers is the normal one, not NT 3.1's bold (pages of NSIS plug-ins)
* e495239 GetPrivateProfileSectionNames, Get / WritePrivateProfileStruct (batch 184)
* c961ae0 a program started from its icon after an update of REX is brought up to date first (old REXSHIM beside it + newly prepared plug-ins: "Entry Point Not Found")
* c2afab8 GetWindowSubclass(..., NULL) of ReactOS's COMCTL32 (Notepad++'s Plugins Admin crashed)
* 6dd649c wsprintf with %p and %I64 (batch 185)
* 45b99e5 a program's own runtime DLL with a long name on FAT; API sets do not go to their short names (Firefox: 0xc000007b)
* ac1e7b2 "Browse..." / "Installing..." with the one-character ellipsis drew a bar (batch 187); desktop folder missing ("Error creating shortcut"); GetVolumeInformationByHandleW (batch 186) - **not yet seen on NT 3.1**
* 1fc6752 window properties named by a global atom (batch 188) - **run on NT 3.1 going on**
* 45fa97d + bec41a7 the "nothing to prepare" marks were never looked at on NT 3.1 (GetFileAttributesEx is not there): 12 REXLDR starts for each browser process. Seen on NT 3.1: the first content process connects 2 s after its creation, before it was given up after 10 s ("Gah. Your tab just crashed")
* 4a6ce6b WinINet option for the proxy settings that Firefox asks for
* 81ee463 a child of the same program starts in the high priority class (second content process: no processor time for 8.4 s, Firefox allows 10 s); GetClipBox of a window that reaches over the edge of the screen (batch 189) - both seen on NT 3.1
* 1030ef7 API sets beside a program: "Couldn't load XPCOM" since failed loads are cleaned up
* 04dfc55 **every DLL of a program its own load address, also after its own installer** (REXSETUP had it for packages only). Firefox's XUL.DLL (115 MB) was rewritten in every process at load: 27 s and about 100 MB of private memory each. Seen on NT 3.1 now: loaded in 1.1 s, process connected after 1.5 s (Firefox gives up after 10). Checked on the host against a second calculation: 1,834,910 fixups, no byte different. It helps every program with several processes or many DLLs (Electron, Chromium, Pale Moon) on every system before Vista
* c34f659, 638f2d3, bfc023b batch 190: ping (IcmpSendEcho ...) on NT 3.1's TCP/IP stream, TransmitFile. PINGTEST on NT 3.1: 0 wrong (100 of 100 parallel pings, time-outs, TransmitFile overlapped and not). WINSTRM.DLL's poll / getmsg / putmsg wait on the handle and may not be used by two threads at once
* b18f4aa displays of 16 and 256 colours: the colour that looks most alike (Oklab) instead of the nearest by red, green, blue - Google's blue was light cyan, its green and Wikipedia's links teal, smoothed text had red and yellow dots. Seen on NT 3.1 (38). It is REXSHIM's way for every program that draws its own pictures (cairo, Qt, SDL, Chromium) on such displays

* 470aa6e glyph numbers of bitmap fonts are the codes of their code page (GIDTEST 0 wrong on NT 3.1): Pale Moon ended when Preferences was opened
* 9709cd1 HKEY_CLASSES_ROOT with the user's classes over the computer's; default programs (IApplicationAssociationRegistration); addresses opened by ShellExecute on systems whose shell knows none (batch 192); 256 DLL renames instead of 128
* d9f6fc2 a program is told at least the Windows its own file asks for (10.0 for Chromium 110 and later); description for every Chromium browser
* 2f246e6 Chrome's first steps: PEB fields NT 3.1 leaves empty (LoaderLock), pipes with integrity labels / local clients only / first instance (batch 194), trustee CURRENT_USER
* 732cf66 images over 256 MB on NT before XP; e8e03c7 name of an inherited pipe, DirectWrite bound at load time
* bc24d3b (now in batch 222 of `corpus`) a copy of a process handle with only PROCESS_QUERY_LIMITED_INFORMATION: NT 3.1 does not refuse it, it gives a handle without any rights - Chrome ended itself at GetProcessTimes. ACCTEST on NT 3.1: 0 wrong, 9 wrong without REX. RtlGetUnloadEventTraceEx: the crash handler called it through NULL
* 5311ffa shared memory keeps to its access list, registry watches of Windows 8 (batch 196)
* 1cbbf53 verify_build finds functions of REXSHIM the patcher's list (rexapis.h) does not know: **use tools/addbatch.py**

## Network functions still missing (imports and P/Invokes of the original files against NT 3.1, REXSHIM, REXNET; measured 22 Dec)
Read "none" as: no export at all; "honest" as: exported, answers "not available".
* **Firefox 115 ESR, SeaMonkey 2.53.18, Pale Moon 35.1, MyPal 78.1.2**: no gap in Winsock, WinINet, WinHTTP, CRYPT32, SChannel, BCRYPT. Honest: `GetIpNetTable` (ARP table), `NetWkstaGetInfo`.
* **Supermium 150 (chrome.dll)**: none: `DsRoleGetPrimaryDomainInformation`, `DsRoleFreeMemory`, `NetGetAadJoinInformation`, `NetFreeAadJoinInformation`. Honest: `NetGetJoinInformation`, `GetIfTable2`, `IpReleaseAddress`, `IpRenewAddress`, `NCryptIsAlgSupported`.
* **Node.js 22.24.0** (last line with a 32-bit build): no gap in the network DLLs. Honest, KERNEL32: `SetFileCompletionNotificationModes`, `ReOpenFile`, `GetProcessIoCounters`.
* **.NET Framework 2.0**: none: `IcmpCreateFile`, `IcmpSendEcho2`, `IcmpParseReplies`, `IcmpCloseHandle` and the Icmp6 ones (Ping); HTTPAPI (HttpListener); WLDAP32 (System.DirectoryServices.Protocols); `DsGetDcName` family; ACTIVEDS. Honest: `TransmitFile` (Socket.SendFile), TCP / UDP / IP statistics and tables, `CryptMsgCountersign`, RAS connection list, `SystemFunction040/041` (ProtectedMemory).
* **.NET 8.0.34 (x86)**: none: the same ICMP ones, HTTPAPI and WEBSOCKET (HttpListener), `SspiFreeAuthIdentity`. Honest: `TransmitFile`, `GetExtendedTcpTable` / `UdpTable`, `NCryptSecretAgreement` / `NCryptDeriveKey`, `IsNormalizedString` / `NormalizeString`, `GetAddrInfoExW` (it uses `GetAddrInfoW` then). HttpClient, SslStream, sockets, DNS: no gap.
* **Chrome 159 / Chromium 1780040 / Supermium 150 against NT 3.1 (22 Dec, 15:00)**: at load only `FreeAddrInfoExW` and `GetAddrInfoExCancel` were missing (batch 193; the rest is in batch 205 of worker rust). DLLs they load when needed and that say "not there" now: wevtapi, ndfapi, tbs, d3d12, dcomp, winusb, bthprops, esent, power plans. Looked up by name at run time and optional: Direct3D 12, DirectComposition, WLAN, print tickets, XInput. **On 2000 / XP the same functions are missing** except: 2000 has ICMP, IPHLPAPI, DsRole*, ESENT; XP also GDI+, UXTHEME, WLAN (SP2+), bthprops (SP2+). Chrome 159 needs SSE3 everywhere.
* Done since: ICMP and TransmitFile (batch 190), DsRole* / Net*AadJoinInformation (batch 191, not yet run), NetGetJoinInformation (another worker, shimapi171.c).

## For the coordinator
* **Firefox on YouTube asks for Media Foundation** (H.264): "To improve video quality, you may need to install Microsoft's Media Feature Pack." The start page itself comes up (39-ff-youtube-com-nt31.png: main part; the top bar was not there yet after 7 minutes, to be looked at again). For worker `media`: MFPlat / MF / MFReadWrite with an H.264 and AAC decoder would let Firefox and Chromium play such videos.
* tools/mkords.py needs no system folders any more (it reads tools/osexp). **Run it whenever REXSHIM gets functions of OLEAUT32, SHLWAPI, OLEDLG, ACLUI, MSI or UXTHEME**: 363 numbers were missing, 26 were wrong (SHLWAPI 174 is IUnknown_SetSite since Windows XP, the table said PathAppendW).
* **`TBSIZE=256` for big programs** (vm.py knows the variable): with 128 MB QEMU threw its whole translation cache away 49 times in 17 minutes of Firefox (`$V q hmp "info jit"`: TB flush count), about 340,000 blocks translated anew each time. Costs 128 MB more - not while the machine is as short of memory as now (12:33: a process was ended for lack of memory), so I do not use it.
* The proxy of this environment takes HTTPS only: an address typed without https:// shows its message ("this proxy only accepts HTTPS CONNECT tunnels"), and Firefox's captive-portal question is repeated for ever. Not a fault of REX.
* (taken over in the shared vm.py, thank you) **All VMs: `cache=unsafe` on the two IDE drives in vm.py.** NT 3.1 switches the drive's write cache off, QEMU then syncs the host's disk after every single sector: measured on my running VM 411,937 write operations of 512 bytes, 1.14 ms each (`info blockstats`). Writing XUL.DLL (117 MB) took 11 minutes that way, the guest idle all the time and no other program able to use the drive - it looks like a hang and is none. `unsafe` only leaves the syncs out; the data is in the host's page cache at once, so `vm.py get` sees it as before. Lost only if the machine itself loses power. 
* `-icount shift=auto` in vm.py makes the disk twice as slow (copying XUL.DLL, 117 MB: 353 s with it, 177 s without, five VMs running). NT 3.1 boots and works without it; I use my own copy (/home/claude/out/net/vm.py).
