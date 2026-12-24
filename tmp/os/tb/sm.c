#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
int main(int ac, char **av)
{
    DEVMODE d; int i; LONG r; FILE *o = fopen("C:\\SM.TXT", "w");
    for (i = 0; memset(&d, 0, sizeof d), d.dmSize = sizeof d, EnumDisplaySettings(NULL, i, &d); i++) fprintf(o, "%ldx%ld %ld bit %ld Hz\n", d.dmPelsWidth, d.dmPelsHeight, d.dmBitsPerPel, d.dmDisplayFrequency);
    memset(&d, 0, sizeof d); d.dmSize = sizeof d; d.dmBitsPerPel = atoi(av[1]); d.dmPelsWidth = 640; d.dmPelsHeight = 480; d.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;
    r = ChangeDisplaySettings(&d, CDS_UPDATEREGISTRY * 0); fprintf(o, "set %s: %ld\n", av[1], r); fclose(o);
    Sleep(ac > 2 ? atoi(av[2]) * 1000 : 600000);
    return 0;
}
