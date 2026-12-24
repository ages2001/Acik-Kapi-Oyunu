#ifndef DT_H
#define DT_H
#include <stdarg.h>
#include <stddef.h>
#define WIN32_NO_STATUS
#include <windows.h>
#undef WIN32_NO_STATUS
#include <mmsystem.h>
#include "wine/test.h"
#undef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#include "dinput.h"
#include "dinputd.h"
#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif
HRESULT WINAPI DirectInput8Create(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);
HRESULT WINAPI DirectInputCreateA(HINSTANCE, DWORD, LPDIRECTINPUTA *, LPUNKNOWN);
HRESULT WINAPI DirectInputCreateW(HINSTANCE, DWORD, LPDIRECTINPUTW *, LPUNKNOWN);
HRESULT WINAPI DirectInputCreateEx(HINSTANCE, DWORD, REFIID, LPVOID *, LPUNKNOWN);
extern HINSTANCE instance;
extern BOOL localized;
#include <objbase.h>
#define dinput_test_init() do { CoInitialize(NULL); instance = GetModuleHandleW(NULL); localized = FALSE; } while (0)
#define dinput_test_exit() do { } while (0)
#define check_member_( file, line, val, exp, fmt, member ) ok_(file, line)( (val).member == (exp).member, "got " #member " " fmt "\n", (val).member )
#define check_member( val, exp, fmt, member ) check_member_( __FILE__, __LINE__, val, exp, fmt, member )
#define check_member_guid_( file, line, val, exp, member ) ok_(file, line)( IsEqualGUID( &(val).member, &(exp).member ), "got " #member " %s\n", debugstr_guid( &(val).member ) )
#define check_member_guid( val, exp, member ) check_member_guid_( __FILE__, __LINE__, val, exp, member )
#define check_member_wstr_( file, line, val, exp, member ) ok_(file, line)( !wcscmp( (val).member, (exp).member ), "got " #member " %s\n", debugstr_w((val).member) )
#define check_member_wstr( val, exp, member ) check_member_wstr_( __FILE__, __LINE__, val, exp, member )
#define msg_wait_for_events( a, b, c ) msg_wait_for_events_( __FILE__, __LINE__, a, b, c )
DWORD msg_wait_for_events_( const char *file, int line, DWORD count, HANDLE *events, DWORD timeout );
#endif
