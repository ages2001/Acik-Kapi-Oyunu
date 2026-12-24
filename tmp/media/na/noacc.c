#include <windows.h>
/* test setup only: no pointer acceleration, so that the emulated mouse goes where it is sent */
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR c, int s)
{ int m[3] = { 0, 0, 0 }; (void)i; (void)p; (void)c; (void)s; return !SystemParametersInfoA(SPI_SETMOUSE, 0, m, SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE); }
