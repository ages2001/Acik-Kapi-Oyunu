typedef unsigned long DWORD;
int mulh(int a, int b);
#pragma aux mulh = "imul edx" parm [eax] [edx] value [edx] modify exact [eax edx];
int muls(int a, int b, int s);
#pragma aux muls = "imul edx" "shrd eax,edx,cl" parm [eax] [edx] [ecx] value [eax] modify exact [eax edx];
int mdiv(int a, int b, int c);
#pragma aux mdiv = "imul edx" "idiv ecx" parm [eax] [edx] [ecx] value [eax] modify exact [eax edx];
__int64 cross(int a, int b, int c, int d);
#pragma aux cross = "imul edx" "xchg eax,ecx" "xchg edx,ebx" "imul edx" "sub ecx,eax" "sbb ebx,edx" "mov eax,ecx" "mov edx,ebx" parm [eax] [edx] [ecx] [ebx] value [edx eax] modify exact [eax ebx ecx edx];
__int64 mulq(__int64 v, DWORD x);
#pragma aux mulq = "imul edx,ecx" "mov ebx,edx" "mul ecx" "add edx,ebx" parm [edx eax] [ecx] value [edx eax] modify exact [eax ebx edx];
__int64 f2q(double v);
#pragma aux f2q = "sub esp,8" "fistp qword ptr [esp]" "pop eax" "pop edx" parm [8087] value [edx eax] modify exact [eax edx];
double q2d(__int64 v);
#pragma aux q2d = "push edx" "push eax" "fild qword ptr [esp]" "add esp,8" parm [edx eax] value [8087] modify exact [];
DWORD rcp62(DWORD q);
#pragma aux rcp62 = "mov edx,3FFFFFFFh" "mov eax,0FFFFFFFFh" "div ecx" parm [ecx] value [eax] modify exact [eax edx];
int bsr(DWORD v);
#pragma aux bsr = "bsr eax,eax" parm [eax] value [eax] modify exact [eax];
DWORD norm(__int64 v, int s);
#pragma aux norm = "shld edx,eax,cl" parm [edx eax] [ecx] value [edx] modify exact [edx];
extern __int64 g; extern double gd; extern int gi; extern DWORD zb[], out[];
void t1(int a, int b, int c, int d) { __int64 v = cross(a, b, c, d); if (v < 0) gi = 1; gd = q2d(v); g = mulq(v, c); }
void t2(__int64 z, __int64 dz, int n) { int i; DWORD c = 0; for (i = 0; i < n; i++, z += dz) { DWORD zz = (DWORD)(z >> 32) << 1 & 0xFFFFFF00UL; if (zz <= (zb[i] & 0xFFFFFF00UL)) { zb[i] = zz | (zb[i] & 0xFF); c++; } } gi = c; }
void t3(double v) { g = f2q(v * 4294967296.0); gi = norm(g, bsr((DWORD)(g >> 32))); }
void t4(__int64 z, __int64 dz, int n) { DWORD *zp = (DWORD *)&z; int i, c = 0; for (i = 0; i < n; i++, z += dz) if ((zp[1] << 1 & 0xFFFFFF00UL) > zb[i]) c++; gi = c; }
