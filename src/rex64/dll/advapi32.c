/*
 * RetroExtender - REX64: ADVAPI32.DLL: security descriptors (NTDLL's, secdesc.c).
 *
 * by the Retro Driver Consortium (initial development: ages2001)
 * Licensed under the GNU General Public License version 2.
 */
#include "rex.h"
LONG WINAPI RtlCreateSecurityDescriptor(void*, ULONG); BOOLEAN WINAPI RtlValidSecurityDescriptor(void*); ULONG WINAPI RtlLengthSecurityDescriptor(void*); LONG WINAPI RtlSetControlSecurityDescriptor(void*, USHORT, USHORT); LONG WINAPI RtlGetControlSecurityDescriptor(void*, USHORT*, DWORD*);
LONG WINAPI RtlSetDaclSecurityDescriptor(void*, BOOLEAN, ACL*, BOOLEAN); LONG WINAPI RtlSetSaclSecurityDescriptor(void*, BOOLEAN, ACL*, BOOLEAN); LONG WINAPI RtlSetOwnerSecurityDescriptor(void*, void*, BOOLEAN); LONG WINAPI RtlSetGroupSecurityDescriptor(void*, void*, BOOLEAN);
LONG WINAPI RtlGetDaclSecurityDescriptor(void*, BOOLEAN*, ACL**, BOOLEAN*); LONG WINAPI RtlGetSaclSecurityDescriptor(void*, BOOLEAN*, ACL**, BOOLEAN*); LONG WINAPI RtlGetOwnerSecurityDescriptor(void*, void**, BOOLEAN*); LONG WINAPI RtlGetGroupSecurityDescriptor(void*, void**, BOOLEAN*);
LONG WINAPI RtlMakeSelfRelativeSD(void*, void*, DWORD*); LONG WINAPI RtlSelfRelativeToAbsoluteSD(void*, void*, DWORD*, ACL*, DWORD*, ACL*, DWORD*, void*, DWORD*, void*, DWORD*); ULONG WINAPI RtlNtStatusToDosError(LONG);
#define SD PSECURITY_DESCRIPTOR
static BOOL st(LONG r) { if (r >= 0) return 1; SetLastError(RtlNtStatusToDosError(r)); return 0; }
EXP BOOL WINAPI InitializeSecurityDescriptor(SD s, DWORD rev) { return st(RtlCreateSecurityDescriptor(s, rev)); }
EXP BOOL WINAPI IsValidSecurityDescriptor(SD s) { if (RtlValidSecurityDescriptor(s)) return 1; SetLastError(ERROR_INVALID_SECURITY_DESCR); return 0; }
EXP DWORD WINAPI GetSecurityDescriptorLength(SD s) { return RtlLengthSecurityDescriptor(s); }
EXP BOOL WINAPI SetSecurityDescriptorControl(SD s, SECURITY_DESCRIPTOR_CONTROL m, SECURITY_DESCRIPTOR_CONTROL v) { return st(RtlSetControlSecurityDescriptor(s, m, v)); }
EXP BOOL WINAPI GetSecurityDescriptorControl(SD s, PSECURITY_DESCRIPTOR_CONTROL c, LPDWORD rev) { return st(RtlGetControlSecurityDescriptor(s, c, rev)); }
EXP BOOL WINAPI SetSecurityDescriptorDacl(SD s, BOOL p, PACL l, BOOL d) { return st(RtlSetDaclSecurityDescriptor(s, p != 0, l, d != 0)); }
EXP BOOL WINAPI SetSecurityDescriptorSacl(SD s, BOOL p, PACL l, BOOL d) { return st(RtlSetSaclSecurityDescriptor(s, p != 0, l, d != 0)); }
EXP BOOL WINAPI SetSecurityDescriptorOwner(SD s, PSID o, BOOL d) { return st(RtlSetOwnerSecurityDescriptor(s, o, d != 0)); }
EXP BOOL WINAPI SetSecurityDescriptorGroup(SD s, PSID o, BOOL d) { return st(RtlSetGroupSecurityDescriptor(s, o, d != 0)); }
EXP BOOL WINAPI GetSecurityDescriptorDacl(SD s, LPBOOL p, PACL *l, LPBOOL d) { BOOLEAN a = 0, b = 0; if (!st(RtlGetDaclSecurityDescriptor(s, &a, l, &b))) return 0; *p = a; if (a) *d = b; return 1; }
EXP BOOL WINAPI GetSecurityDescriptorSacl(SD s, LPBOOL p, PACL *l, LPBOOL d) { BOOLEAN a = 0, b = 0; if (!st(RtlGetSaclSecurityDescriptor(s, &a, l, &b))) return 0; *p = a; if (a) *d = b; return 1; }
EXP BOOL WINAPI GetSecurityDescriptorOwner(SD s, PSID *o, LPBOOL d) { BOOLEAN b = 0; if (!st(RtlGetOwnerSecurityDescriptor(s, o, &b))) return 0; *d = b; return 1; }
EXP BOOL WINAPI GetSecurityDescriptorGroup(SD s, PSID *o, LPBOOL d) { BOOLEAN b = 0; if (!st(RtlGetGroupSecurityDescriptor(s, o, &b))) return 0; *d = b; return 1; }
EXP BOOL WINAPI MakeSelfRelativeSD(SD s, SD to, LPDWORD n) { return st(RtlMakeSelfRelativeSD(s, to, n)); }
EXP BOOL WINAPI MakeAbsoluteSD(SD s, SD to, LPDWORD n, PACL d, LPDWORD nd, PACL sa, LPDWORD ns, PSID o, LPDWORD no, PSID g, LPDWORD ng) { return st(RtlSelfRelativeToAbsoluteSD(s, to, n, d, nd, sa, ns, o, no, g, ng)); }
EXP BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p) { return 1; }
