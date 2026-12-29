/*
 * RetroExtender - REX64.VXD: what r64sys.c needs of Windows NT's kernel,
 * made from the services of VMM (Windows 95, 98, ME).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 *
 * A service is "INT 20h, number": VMM replaces it by a call when it is
 * reached for the first time.  With bit 15 of the number it is a jump, so a
 * service with C arguments (_Name) finds them where our caller put them.
 */
#ifndef R64VXD_H
#define R64VXD_H
#define NTAPI __attribute__((stdcall))
#define VOID void
typedef void *PVOID; typedef long LONG, NTSTATUS, KPRIORITY; typedef unsigned long ULONG; typedef short CSHORT; typedef unsigned short USHORT;
typedef struct { ULONG sem; } KEVENT, *PKEVENT;
typedef struct { CSHORT Size, wr; PVOID StartVa; ULONG ByteCount; } MDL, *PMDL;            /* behind it: the page numbers */
typedef struct { PVOID FsContext; } FILE_OBJECT, *PFILE_OBJECT;

/* _PageAllocate: flags */
#define PgZero 1
#define PgAlign 2
#define PgContig 4
#define PgFixed 8
#define PG_SYS 1
#define PGDIRTY 0x20000000u                                     /* _LinPageLock, _LinPageUnLock: written to - by x64 code, which VMM cannot see */
unsigned int __cdecl v_PageAllocate(unsigned int n, unsigned int type, unsigned int vm, unsigned int mask, unsigned int lo, unsigned int hi, unsigned int *phys, unsigned int fl);
unsigned int __cdecl v_PageFree(void *at, unsigned int fl);
void *__cdecl v_HeapAllocate(unsigned int n, unsigned int fl);
unsigned int __cdecl v_HeapFree(void *p, unsigned int fl);
unsigned int __cdecl v_LinPageLock(unsigned int page, unsigned int n, unsigned int fl);
unsigned int __cdecl v_LinPageUnLock(unsigned int page, unsigned int n, unsigned int fl);
unsigned int __cdecl v_CopyPageTable(unsigned int page, unsigned int n, unsigned int *pte, unsigned int fl);
#define VSVC(name, no) __asm__(".text\n.globl _" #name "\n_" #name ":\n .byte 0xCD,0x20\n .long 0x18000+" #no "\n");
#ifdef R64VXD_SERVICES
VSVC(v_HeapAllocate, 0x4F)
VSVC(v_HeapFree, 0x51)
VSVC(v_PageAllocate, 0x53)
VSVC(v_PageFree, 0x55)
VSVC(v_CopyPageTable, 0x61)
VSVC(v_LinPageLock, 0x63)
VSVC(v_LinPageUnLock, 0x64)
#endif
#define VMM(no) ".byte 0xCD,0x20\n .long 0x10000+" #no "\n"

/* memory: a page by itself (tables of the processor have to begin at one), smaller things from the heap, which is locked.
 * A block of the heap never begins at a page here: that tells them apart */
static inline void *x_ExAllocatePool(int pool, unsigned int n)
{
    unsigned int p, *h; (void)pool;
    if (!(n & 4095)) return (void*)v_PageAllocate(n >> 12, PG_SYS, 0, 0, 0, 0, 0, PgFixed);
    h = v_HeapAllocate(n + 32, 0); if (!h) return 0;
    p = ((unsigned int)h + 16 + 7) & ~7u; if (!(p & 4095)) p += 8; ((unsigned int*)p)[-1] = (unsigned int)h; return (void*)p;
}
static inline void x_ExFreePool(void *p) { if (!((unsigned int)p & 4095)) v_PageFree(p, 0); else v_HeapFree((void*)((unsigned int*)p)[-1], 0); }
#define NonPagedPool 0
static inline unsigned int v_phys(void *p) { unsigned int e = 0; v_CopyPageTable((unsigned int)p >> 12, 1, &e, 0); return (e & ~4095u) | ((unsigned int)p & 4095); }
/* a lock: a semaphore with one token.  The virtual machine's interrupts go on while a thread waits (flags 1 | 2: Block_Svc_Ints, Block_Enable_Ints) */
static inline void x_KeInitializeEvent(PKEVENT e, int kind, int set) { (void)kind; (void)set; unsigned int h; __asm__ __volatile__(VMM(0x25) " jnc 1f\n xorl %%eax,%%eax\n1:" : "=a"(h) : "c"(1) : "edx", "memory", "cc"); e->sem = h; }
static inline void lock(PKEVENT e) { if (e->sem) __asm__ __volatile__(VMM(0x27) : : "a"(e->sem), "c"(3) : "memory", "cc"); }
static inline void unlock(PKEVENT e) { if (e->sem) __asm__ __volatile__(VMM(0x28) : : "a"(e->sem) : "memory", "cc"); }
static inline void v_KeGone(PKEVENT e) { if (e->sem) __asm__ __volatile__(VMM(0x26) : : "a"(e->sem) : "memory", "cc"); e->sem = 0; }
#endif
