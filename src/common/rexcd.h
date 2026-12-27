/*
 * rexcd.h - RetroExtender: programs in a folder that cannot be written (a CD,
 *           a DVD, a read-only share)
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * REXLDR prepares a program where it is: the original goes to _REX\, the
 * prepared file takes its place, the runtime is put beside it.  On a CD none of
 * that is possible ("Could not prepare the application: write failed").  Such
 * a file is prepared as a copy in <RetroExtender>\CD\<number>\ instead - the
 * number is made of the folder's path and the volume's serial number - with the
 * DLLs of its folder that it is bound to.  HOME.TXT in there names the
 * original's folder, and REXCORE tells the program that path when it asks where
 * it is (GetModuleFileName): its data files, and the data behind a setup
 * program's own image, are read from the CD.
 * REXLDR /PREP answers 5 for such a file; both sides find the copy by
 * rexcd_dir().
 */
#ifndef REXCD_H
#define REXCD_H

/* the folder for the copies of files from FILE's folder; 0: the path is too long */
static int rexcd_dir(const char *file, const char *inst, char *out)
{
    char root[MAX_PATH], c; DWORD h = 2166136261UL, sn = 0, a = 0, b = 0; int i, n, k;
    for (n = lstrlenA(file); n > 0 && file[n - 1] != '\\'; n--) ;
    if (n < 3 || n >= MAX_PATH || lstrlenA(inst) + 14 + lstrlenA(file + n) >= MAX_PATH) return 0;
    if (file[1] == ':') { root[0] = file[0]; root[1] = ':'; root[2] = '\\'; root[3] = 0; }
    else {                                                   /* \\server\share\ */
        for (i = 2, k = 0; i < n && k < 2; i++) { root[i] = file[i]; if (file[i] == '\\') k++; }
        root[0] = root[1] = '\\'; root[i] = 0;
    }
    if (!GetVolumeInformationA(root, NULL, 0, &sn, &a, &b, NULL, 0)) sn = 0;
    for (i = 0; i < 4; i++) h = (h ^ (sn >> 8 * i & 0xFF)) * 16777619UL;
    for (i = 0; i < n; i++) { c = file[i]; if (c >= 'a' && c <= 'z') c -= 32; h = (h ^ (BYTE)c) * 16777619UL; }
    lstrcpyA(out, inst); k = lstrlenA(out); if (k && out[k - 1] != '\\') { out[k++] = '\\'; out[k] = 0; }
    wsprintfA(out + k, "CD\\%08lX", h & 0xFFFFFFFFUL);
    return 1;
}
#endif
