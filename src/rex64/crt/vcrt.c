/*
 * RetroExtender - REX64: VCRUNTIME140.DLL for x64 programs: what is not a
 * forward to UCRTBASE.DLL.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
__declspec(dllimport) int *__processing_throw(void);
int __uncaught_exceptions(void) { return *__processing_throw(); }       /* their number; __uncaught_exception only says whether there is one */
int __stdcall DllMain(void *h, unsigned why, void *r) { (void)h; (void)why; (void)r; return 1; }
