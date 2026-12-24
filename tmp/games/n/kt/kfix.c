/* kfix.c: my test machine: the name of the keyboard layout in the profile was overwritten by a crash; back to the English one */
#include <windows.h>
int main(void) { HKEY k; char n[20]; DWORD w; if (!RegOpenKeyExA(HKEY_CURRENT_USER, "Keyboard Layout", 0, KEY_ALL_ACCESS, &k)) { RegSetValueExA(k, "Active", 0, REG_SZ, "00000409", 9); RegCloseKey(k); } return 0; }
