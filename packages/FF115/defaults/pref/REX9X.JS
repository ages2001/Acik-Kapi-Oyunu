// RetroExtender defaults for Firefox 115 ESR on Windows 95 / 98 / ME only - by the Retro Driver Consortium (initial development: ages2001)
// (REXPKG.INI: OnlyOn.WIN9X - removed again when installed on any other system).
// There Firefox runs as one process (Env.WIN9X: MOZ_FORCE_DISABLE_E10S).
// One process: a page that asks for cross-origin isolation (COOP: same-origin
// with COEP: require-corp - WhatsApp Web does) needs a switch to another
// content process.  Without e10s there is none, and Firefox stops with
// MOZ_CRASH "CanSet failed for field(s): OpenerPolicy".  With the two headers
// not acted on such pages load as ordinary, non-isolated pages (no
// SharedArrayBuffer for them).
pref("browser.tabs.remote.useCrossOriginOpenerPolicy", false);
pref("browser.tabs.remote.useCrossOriginEmbedderPolicy", false);
