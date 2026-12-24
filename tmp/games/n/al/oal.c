/* oal.c OUT-less probe: plays 4 s of a tone through OpenAL32.DLL; what the mixer costs is read from its thread times */
#include <windows.h>
#include <stdio.h>
#include <math.h>
typedef void *(*P1)(const char *); typedef void *(*P2)(void *, const int *); typedef char (*P3)(void *); typedef void (*G)(int, unsigned *); typedef void (*BD)(unsigned, int, const void *, int, int); typedef void (*SI)(unsigned, int, int); typedef void (*SP)(unsigned); typedef const char *(*GS)(void *, int);
int main(int c, char **v) {
  HMODULE m; void *d, *x; unsigned b, s; static short w[44100]; int i; DWORD t0; FILETIME a, e, k, u; FILE *f; ULONGLONG q0, q1;
  SetEnvironmentVariableA("ALSOFT_LOGLEVEL", "3"); SetEnvironmentVariableA("ALSOFT_LOGFILE", c > 1 ? v[1] : "OAL.LOG");
  m = LoadLibraryA("OPENAL32.DLL"); f = fopen(c > 2 ? v[2] : "OAL.TXT", "w"); fprintf(f, "dll %p err %lu\n", m, GetLastError()); if (!m) { fclose(f); return 1; }
#define A(n) GetProcAddress(m, n)
  d = ((P1)A("alcOpenDevice"))(NULL); x = d ? ((P2)A("alcCreateContext"))(d, NULL) : NULL; fprintf(f, "device %p context %p\n", d, x); if (!x) { fclose(f); return 2; }
  ((P3)A("alcMakeContextCurrent"))(x);
  for (i = 0; i < 44100; i++) w[i] = (short)(9000 * sin(i * 440 * 6.2831853 / 44100));
  ((G)A("alGenBuffers"))(1, &b); ((G)A("alGenSources"))(1, &s); ((BD)A("alBufferData"))(b, 0x1101, w, sizeof w, 44100); ((SI)A("alSourcei"))(s, 0x1009, b); ((SI)A("alSourcei"))(s, 0x1007, 1); ((SP)A("alSourcePlay"))(s);
  GetProcessTimes(GetCurrentProcess(), &a, &e, &k, &u); q0 = *(ULONGLONG *)&k + *(ULONGLONG *)&u; t0 = GetTickCount(); Sleep(8000);
  GetProcessTimes(GetCurrentProcess(), &a, &e, &k, &u); q1 = *(ULONGLONG *)&k + *(ULONGLONG *)&u;
  fprintf(f, "8 s of sound: %lu ms of processor in %lu ms\n", (DWORD)((q1 - q0) / 10000), GetTickCount() - t0); fclose(f); return 0; }
