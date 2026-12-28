/*
 * RetroExtender - REX64: what a program (REX64.EXE) and the driver host (REX64DRV.EXE) say to each other: over named pipes, one for each open device.
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#ifndef R64DEV_H
#define R64DEV_H
#define DV_PIPE  L"\\\\.\\pipe\\REX64-"                         /* + the device's name, upper case */
#define DV_CTRL  L"\\\\.\\pipe\\REX64DRV-"                      /* + the service's name, upper case */
#define DV_MAGIC 0x34365852u                                    /* RX64 */
#define DV_CREATE 1                                             /* code: access, a: share mode, b: flags; in: the rest of the name */
#define DV_IOCTL  2                                             /* code; same: input and output are one buffer */
#define DV_READ   3
#define DV_WRITE  4
#define DV_STOP   5                                             /* control pipe */
#define DV_QUERY  6                                             /* control pipe: info = SERVICE_ACCEPT_STOP or 0 */
#define DV_FLUSH  7
#define DV_MAX    (16u << 20)
typedef struct { unsigned int magic, op, code, in, out, same, pid, tid, a, b, outin, pad; unsigned long long off; } DVREQ;       /* then: in bytes; outin bytes of what the output buffer holds */
typedef struct { unsigned int magic, status, out, pad; unsigned long long info; } DVREP;                                     /* then: out bytes */
#endif
