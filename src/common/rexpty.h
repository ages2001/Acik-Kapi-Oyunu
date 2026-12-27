/*
 * rexpty.h - RetroExtender: what REXSHIM (shimapi369.c, CreatePseudoConsole)
 *            and the console host (rexpty.c, in REXNONE.EXE) share
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A section with this structure and five events, named "REXPTY<pid>-<n>" and
 * that name with a letter behind it.
 */
#ifndef REXPTY_H
#define REXPTY_H

#define PTY_MAGIC 0x59545052UL
#define PTY_DATA  0x48000UL                    /* bytes for one start: a command line, an environment, a folder */
typedef struct {
    DWORD magic;
    DWORD cols, rows;                          /* the size asked for */
    LONG  volatile state;                      /* 0 it starts, 1 ready, 2 it cannot (err) */
    DWORD err;
    DWORD in, out, parent;                     /* handles, as the host has them (32 bits: the caller may be a 64-bit program) */
    /* one start: request 'q', answer 'a' */
    DWORD flags, wide, uenv;                   /* creation flags; names in Unicode; the environment in Unicode */
    DWORD app, cmd, dir, env, nenv;            /* where in data (0xFFFFFFFF: none), bytes of the environment */
    DWORD siflags, show; DWORD std[3];        /* standard handles, as the host has them (0: the console's) */
    DWORD ok, werr, pid, tid; DWORD proc, thread;     /* the host's handles; the caller takes them away */
    BYTE data[4];
} REXPTY;
#define PTY_SIZE (sizeof(REXPTY) + PTY_DATA)

#endif
