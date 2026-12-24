/* SE NAME [VALUE]: a variable of the system's environment (services see it after a restart) */
#include <windows.h>
#include <string.h>
int main(int c, char **v) { HKEY k; LONG r = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment", 0, KEY_SET_VALUE, &k); if (r || c < 2) return 1; r = c > 2 ? RegSetValueExA(k, v[1], 0, REG_EXPAND_SZ, (BYTE *)v[2], strlen(v[2]) + 1) : RegDeleteValueA(k, v[1]); RegCloseKey(k); return r != 0; }
