/*
 * RetroExtender - REX64: UIAUTOMATIONCORE.DLL for x64 programs on 32-bit
 * Windows: nobody listens to a program this way there.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
EXP BOOL WINAPI UiaClientsAreListening(void) { return 0; }
EXP HRESULT WINAPI UiaHostProviderFromHwnd(HWND w, void **o) { if (o) *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI UiaGetReservedMixedAttributeValue(void **o) { if (o) *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI UiaGetReservedNotSupportedValue(void **o) { if (o) *o = 0; return E_NOTIMPL; }
EXP HRESULT WINAPI UiaRaiseAutomationEvent(void *p, int e) { return E_NOTIMPL; }
EXP HRESULT WINAPI UiaDisconnectProvider(void *p) { return E_NOTIMPL; }
EXP LRESULT WINAPI UiaReturnRawElementProvider(HWND w, WPARAM a, LPARAM b, void *p) { return 0; }
__asm__(".text\n.globl UiaRaiseAutomationPropertyChangedEvent\nUiaRaiseAutomationPropertyChangedEvent: movl $0x80004001,%eax\n ret\n .section .drectve\n .ascii \" -export:UiaRaiseAutomationPropertyChangedEvent\"\n .text\n");
int WINAPI DllMain(void *h, unsigned why, void *r) { return 1; }
