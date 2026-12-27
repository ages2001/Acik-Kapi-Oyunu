/*
 * rexpatch.c - REXPATCH command-line front end to the import patcher
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXPATCH IN OUT SHIMDLL NAME [NAME...]
 *   Rewrites IN -> OUT so that each imported NAME resolves from SHIMDLL.
 *   Used by REXSETUP during installation and available for manual use.
 *
 * Freestanding (builds on the Linux host for testing and as REXPATCH.EXE).
 */
#include <stdio.h>
#include "rexpe.h"

int main(int argc, char **argv)
{
    const char *in, *out, *shim;
    const char *const *names;
    int n, nr = 0, rc;
    char err[160];

    if (argc < 5) {
        fprintf(stderr,
            "RetroExtender REXPATCH (by the Retro Driver Consortium (initial development: ages2001))\n"
            "usage: %s <in.exe> <out.exe> <SHIM.DLL> <ImportName> [ImportName...]\n",
            argv[0]);
        return 2;
    }
    in = argv[1]; out = argv[2]; shim = argv[3];
    names = (const char *const *)&argv[4];
    n = argc - 4;

    rc = rexpe_patch(in, out, shim, names, n, &nr, err, (int)sizeof err);
    if (rc != REXPE_OK) {
        fprintf(stderr, "REXPATCH: %s (%s)\n", rexpe_strerror(rc), err);
        return 1;
    }
    printf("REXPATCH: redirected %d import(s) to %s -> %s\n", nr, shim, out);
    return 0;
}
