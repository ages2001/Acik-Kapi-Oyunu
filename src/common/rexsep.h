/*
 * rexsep.h - two separators in a row in a file name, on Windows 95 and 98
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * "C:\" + "\name": Windows NT takes "C:\\name" for "C:\name" everywhere.  Windows 9x looks for a server
 * instead (errors 53, 67, 5, 3; DBLSEP, measured on 98), and GetFullPathName gives the pair back.  Mozilla's
 * set-ups build the folder of the Firefox that is there in this way and lost it.  "\\server\share",
 * "\\.\device" and "\\?\..." keep what they start with; the second byte of a double-byte letter may be
 * a "\".  Used by REXUNI (the *W functions) and REXSHIM (batch 451, the *A ones).
 */
#ifndef REXSEP_H
#define REXSEP_H
#define REXSEP(c) ((c) == '\\' || (c) == '/')
static const char *rexsep_at(const char *a)       /* the first one too many, or NULL */
{
    const char *p = a; int was = 0;
    if (!a) return NULL;
    if (REXSEP(a[0]) && REXSEP(a[1])) { if ((a[2] == '.' || a[2] == '?') && REXSEP(a[3])) return NULL; p = a + 1; }
    for (; *p; p++) {
        if (REXSEP(*p)) { if (was) return p; was = 1; continue; }
        was = 0; if ((*p & 0x80) && p[1] && IsDBCSLeadByte((BYTE)*p)) p++;
    }
    return NULL;
}
static char *rexsep_one(char *a)                  /* in place */
{
    char *d = (char *)rexsep_at(a), *s = d; int was = 1;
    if (!d) return a;
    for (; *s; s++) {
        if (REXSEP(*s)) { if (!was) *d++ = *s; was = 1; continue; }
        was = 0; if ((*s & 0x80) && s[1] && IsDBCSLeadByte((BYTE)*s)) *d++ = *s++;
        *d++ = *s;
    }
    *d = 0;
    return a;
}
#endif
