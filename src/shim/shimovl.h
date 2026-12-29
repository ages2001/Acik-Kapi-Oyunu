/*
 * shimovl.h - the event of an OVERLAPPED, and the flag in its lowest bit
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * On Windows NT and 98 a handle is a multiple of 4, and OVERLAPPED.hEvent with bit 0 set means "this event, and no packet
 * to the completion port".  Windows 95 counts its handles 1, 2, 3 ...: an odd one is mostly just an event.  With the bit
 * taken away another object was signalled, and the program waited for ever (COMSRV on 95: the event 2Fh of a listening
 * pipe; every overlapped operation that REXSHIM ends itself: pipes, files, sockets).  There the bit is the flag only when
 * the file belongs to a completion port and the handle without it is one that exists.
 */
#ifndef SHIMOVL_H
#define SHIMOVL_H
int rexsh_port_find(HANDLE h, void **port, ULONG_PTR *key);          /* shimapi11.c */
static HANDLE rexovl_event(HANDLE file, HANDLE e)
{
    void *port; ULONG_PTR key; HANDLE d; DWORD v = GetVersion(), le;
    if (!((ULONG_PTR)e & 1)) return e;
    if (!(v & 0x80000000UL) || LOBYTE(LOWORD(v)) != 4 || HIBYTE(LOWORD(v)) >= 10) return (HANDLE)((ULONG_PTR)e & ~(ULONG_PTR)1);
    if (!file || !rexsh_port_find(file, &port, &key)) return e;
    le = GetLastError();
    if (e != (HANDLE)1 && DuplicateHandle(GetCurrentProcess(), (HANDLE)((ULONG_PTR)e & ~(ULONG_PTR)1), GetCurrentProcess(), &d, 0, FALSE, DUPLICATE_SAME_ACCESS)) { CloseHandle(d); e = (HANDLE)((ULONG_PTR)e & ~(ULONG_PTR)1); }
    SetLastError(le);
    return e;
}
/* no packet wanted? */
#define rexovl_noport(file, e) (rexovl_event(file, e) != (e))
#endif
