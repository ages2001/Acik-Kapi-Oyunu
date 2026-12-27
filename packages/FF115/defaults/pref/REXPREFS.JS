// RetroExtender defaults for Firefox 115 ESR on Windows NT 3.1 ... XP - by the Retro Driver Consortium (initial development: ages2001)
// Loaded as default prefs (users can still change every one of them).
pref("browser.shell.checkDefaultBrowser", false);
pref("browser.launcherProcess.enabled", false);   // no launcher re-exec
pref("browser.startup.homepage_override.mstone", "ignore");
pref("browser.aboutwelcome.enabled", false);
pref("datareporting.policy.dataSubmissionEnabled", false);
pref("datareporting.healthreport.uploadEnabled", false);
pref("toolkit.telemetry.reportingpolicy.firstRun", false);
pref("fission.autostart", false);                 // one process for web content, not one per site
pref("dom.ipc.processCount", 1);
pref("dom.ipc.processPrelaunch.enabled", false);  // no spare content process kept ready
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
// With DirectWrite (REXDW.DLL): read font tables through DirectWrite, from the
// font file DirectWrite itself opened.  The default asks GDI for a font of the
// same name and uses that font's tables - wrong metrics whenever GDI and
// DirectWrite do not hold the same set of fonts (REXDW also lists fonts that
// an old GDI may not have loaded).
pref("gfx.font_rendering.directwrite.use_gdi_table_loading", false);
