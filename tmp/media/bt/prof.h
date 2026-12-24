/* a sampling profiler: another thread looks where this one is */
static DWORD g_ip[200000]; static volatile int g_nip, g_stop; static HANDLE g_main;
static DWORD WINAPI sampler(void *p) { CONTEXT c; while (!g_stop && g_nip < 200000) { Sleep(1); c.ContextFlags = CONTEXT_CONTROL; SuspendThread(g_main); if (GetThreadContext(g_main, &c)) g_ip[g_nip++] = c.Eip; ResumeThread(g_main); } return 0; }
static void prof_start(void) { DWORD id; HANDLE t; DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_main, 0, FALSE, DUPLICATE_SAME_ACCESS); t = CreateThread(0, 0, sampler, 0, 0, &id); SetThreadPriority(t, THREAD_PRIORITY_TIME_CRITICAL); }
static void prof_end(const char *file, const char *dll) { FILE *f = fopen(file, "w"); int i; DWORD b = (DWORD)GetModuleHandleA(dll); g_stop = 1; Sleep(20); for (i = 0; i < g_nip; i++) fprintf(f, "%08lx\n", g_ip[i] - b); fclose(f); }
