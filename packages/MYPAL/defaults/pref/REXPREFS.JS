// RetroExtender defaults for Mypal 78 on systems before Windows XP - by the Retro Driver Consortium (initial development: ages2001)
// Loaded as default prefs (users can still change every one of them).
pref("browser.shell.checkDefaultBrowser", false);
pref("browser.launcherProcess.enabled", false);   // no launcher re-exec
pref("browser.startup.homepage_override.mstone", "ignore");
pref("browser.aboutwelcome.enabled", false);
pref("datareporting.policy.dataSubmissionEnabled", false);
pref("datareporting.healthreport.uploadEnabled", false);
pref("toolkit.telemetry.reportingpolicy.firstRun", false);
pref("browser.tabs.remote.autostart", false);     // with MOZ_FORCE_DISABLE_E10S
pref("fission.autostart", false);
pref("dom.ipc.processCount", 1);
pref("security.sandbox.content.level", 0);
pref("security.sandbox.gpu.level", 0);
pref("layers.gpu-process.enabled", false);        // compositor in-process
pref("media.rdd-process.enabled", false);
pref("network.process.enabled", false);
pref("media.utility-process.enabled", false);
pref("layers.acceleration.disabled", true);       // no D3D11 below Vista
pref("gfx.direct2d.disabled", true);
pref("gfx.webrender.software", true);             // SWGL, CPU rendering
pref("webgl.disabled", true);                     // ANGLE needs D3D9Ex/11
pref("media.hardware-video-decoding.enabled", false);
pref("widget.windows.mica", false);
pref("browser.taskbar.lists.enabled", false);
pref("browser.taskbar.previews.enable", false);
// network.notify.changed stays on: REXSHIM answers NotifyIpInterfaceChange /
// NotifyAddrChange on every system (shimapi43.c)
pref("security.osclientcerts.autoload", false);
pref("app.update.auto", false);
pref("app.update.checkInstallTime", false);
pref("gfx.webrender.blob-images", false);         // paint fallback items in-process
// The start-up graphics self-test paints a window it has moved far off-screen.
// Without a desktop compositor (everything before Vista) an off-screen window
// has no visible region to draw into, and the test never finishes.
pref("media.sanity-test.disabled", true);
// One process: a page that asks for cross-origin isolation (COOP: same-origin
// with COEP: require-corp - WhatsApp Web does) needs a switch to another
// content process.  Without e10s there is none, and Firefox stops with
// MOZ_CRASH "CanSet failed for field(s): OpenerPolicy".  With the two headers
// not acted on such pages load as ordinary, non-isolated pages (no
// SharedArrayBuffer for them).
pref("browser.tabs.remote.useCrossOriginOpenerPolicy", false);
pref("browser.tabs.remote.useCrossOriginEmbedderPolicy", false);
