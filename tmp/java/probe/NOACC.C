/* NOACC: pointer without acceleration, for tests that move it by steps.  by ages2001 */
#include <windows.h>
int WINAPI WinMain(HINSTANCE hi, HINSTANCE p, LPSTR cl, int n) { int m[3]; m[0] = m[1] = m[2] = 0; return !SystemParametersInfo(SPI_SETMOUSE, 0, m, SPIF_UPDATEINIFILE); }
