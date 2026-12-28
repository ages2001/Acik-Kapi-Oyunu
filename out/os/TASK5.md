# os, 28 Dec 20:15 (read sr/BRIEF.md first, its last part above all; then out/os/STATUS.md)
1. GitHub issue 1 of RDC-RetroExtender: "NT 4.0 SP6 + IE6: Java 8u51 (unpacked JRE, C:\RB\jre) ends after 3 s in AWT, call to address 0", with prerelease1 (24 Dec). The tester's log: /mnt/user-data/uploads/80d13d13-hs_err_pid149.log (read only): eip = 0,
   a zeroed structure with cb = 0x348 = DISPLAY_DEVICEW on the stack. Cause as far as read: prerelease1's rex_EnumDisplayDevicesW calls NT 4.0's own function (3 arguments) with 4; repaired today in 6ee9c76e. Seen since: a small AWT window stays open with today's build in
   the modes WIN7 and XP (121, 122; Java 1.8.0_153; its test jar is in /tmp/os or on the NT 4.0 disk). STILL NEEDED: the BEFORE proof - the same window with prerelease1's binaries (`gh api repos/Retro-Driver-Consortium/rdc-retroextender/contents/bin/x86/REXSHIM.dll?ref=v1.0 -H "Accept: application/vnd.github.raw"`
   and the others, or the release's zip) must end the same way, on a COPY/overlay of the disk; then SP6a if it can be had (archive.org items sp6i386, WinNT40SP6aISOEXE; Microsoft's signature checked) and the same with today's build.
2. Pale Moon 35.1.1 on 95 and 98 (works since today: 117-120): the coloured dots round the close button of a tab (memory not cleared?), no second window in the first run of a new profile on 98.
3. Java 8 (8u513) set-up on 98: junctions (shimjunc.c has NT 3.x/4.0 only), last page, a Swing window, the Java Control Panel. Then the same on 95.
4. XP/2000: Steam's login page (stop there), Telegram Desktop, Discord (official; stop at the sign-in page) and Rust-made or other free clients (Dorion, oxicord, Vesktop, Legcord, Abaddon, Ripcord, discordo) as far as they are legitimate programs that can be had from their makers.
5. VLC, MPC-HC, MPC-BE, mpv, SMPlayer, PotPlayer, K-Lite, OBS: playing a file with picture and sound (free test files), on 98/NT 4.0/2000/XP and later NT 3.x.
6. Electron programs (Signal, Slack, Element, Mattermost, Teams, balenaEtcher, WhatsApp): window up to the sign-in page.
7. Several VPN clients (OpenVPN, WireGuard ... - tunnel drivers need NDIS: say what is missing) and antivirus programs (ClamWin, others whose makers offer them freely).
8. GL3TEST (OpenGL 4.5 through REX) on 98, NT 4.0, 2000, XP; REX's Setup wizard on NT 4.0, 2000, XP, 95, 98.
Each on the systems where it can run; every fault repaired generically in the common layer.
