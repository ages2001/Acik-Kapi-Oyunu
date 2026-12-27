// RetroExtender defaults for Firefox 52 ESR on legacy Windows - by the Retro Driver Consortium (initial development: ages2001)
// Loaded as default prefs (users can still change every one of them).
pref("browser.shell.checkDefaultBrowser", false);
pref("browser.startup.homepage_override.mstone", "ignore");
pref("app.update.enabled", false);             // 52.9.0 is the last XP build
pref("datareporting.policy.dataSubmissionEnabled", false);
pref("toolkit.telemetry.reportingpolicy.firstRun", false);
pref("browser.tabs.remote.autostart", false);  // single process: less memory
pref("layers.acceleration.disabled", true);    // no D3D9Ex/D3D11 below Vista
pref("gfx.direct2d.disabled", true);
