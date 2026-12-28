/*
 * RetroExtender - REX64: common part of the 64-bit system DLLs.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#define _KERNEL32_
#define _NTSYSTEM_
#define _ADVAPI32_
#define WIN32_LEAN_AND_MEAN
#undef __MINGW_INTRIN_INLINE
#include <windows.h>
#include <winternl.h>
typedef unsigned long long u64; typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
#define EXP __declspec(dllexport)
static inline u64 gs64(u32 o) { u64 v; __asm__ __volatile__("movq %%gs:(%1),%0" : "=r"(v) : "r"((u64)o)); return v; }
static inline u32 gs32(u32 o) { u32 v; __asm__ __volatile__("movl %%gs:(%1),%0" : "=r"(v) : "r"((u64)o)); return v; }
static inline void sgs32(u32 o, u32 v) { __asm__ __volatile__("movl %1,%%gs:(%0)" : : "r"((u64)o), "r"(v)); }
#define TEBP ((u8*)gs64(0x30))
#define PEBP ((u8*)gs64(0x60))
#define TID gs32(0x48)
/* calls into REX64.EXE (r64main.c, r64k32.c) */
u64 WINAPI RexContinue(void *ctx); u64 WINAPI RexUnhandled(void *rec, void *ctx); u64 WINAPI RexWait(void *a, void *cmp, u64 n, u32 ms); u64 WINAPI RexWake(void *a, int all); u64 WINAPI RexTrace(const char *s, u64 v);
#define LOCKD(op, p) ((u32)__sync_##op((volatile u32*)(p), 1))
#define ROR17(v) ((v) >> 17 | (v) << 47)
#define ROL17(v) ((v) << 17 | (v) >> 47)
