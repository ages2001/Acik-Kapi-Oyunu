/* does the image loader of this Windows give a section without raw data zeros, and the tail of one with raw data? */
#include <windows.h>
volatile char big[20000]; static char ini[700] = { 1, 2, 3 }; __attribute__((section(".mix"))) char mix[600] = { 7 };
static char o[256];
void start(void) {
  HANDLE f = CreateFileA("D:\\BSS.TXT", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL); int i; DWORD w, nz = 0, k, c, e; IMAGE_NT_HEADERS *h; IMAGE_SECTION_HEADER *s; BYTE *b = (BYTE *)GetModuleHandleA(NULL);
  for (i = 0; i < 20000; i++) if (big[i]) nz++;
  h = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew); s = (IMAGE_SECTION_HEADER *)((BYTE *)&h->OptionalHeader + h->FileHeader.SizeOfOptionalHeader);
  WriteFile(f, o, wsprintfA(o, "version %08lx, bss: %lu of 20000 bytes are not 0\r\n", GetVersion(), nz), &w, NULL);
  for (i = 0; i < h->FileHeader.NumberOfSections; i++, s++) { e = (s->Misc.VirtualSize + 4095) & ~4095u; for (c = 0, k = s->SizeOfRawData; k < e; k++) if (b[s->VirtualAddress + k]) c++;
    WriteFile(f, o, wsprintfA(o, "%.8s va %lx vs %lx raw %lx at %lx: %lu bytes behind the raw data are not 0\r\n", s->Name, s->VirtualAddress, s->Misc.VirtualSize, s->SizeOfRawData, s->PointerToRawData, c), &w, NULL); }
  CloseHandle(f); ExitProcess(ini[0] - mix[0]); }
