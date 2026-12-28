/*
 * rexshare.h - objects that all programs of the computer share
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * A mutex or a piece of shared memory made without a security descriptor gets
 * the rights of who makes it.  Is that a service (LocalSystem), the user's own
 * programs may not open it - and the tables of RetroExtender's that they need
 * (pipes, parents, starving threads, the lock of the preparation) were missing
 * for them.  (Windows NT 3.1 with Google's update service: Chrome started after
 * it had none of them.)  The system and administrators have all rights,
 * everybody else those the use needs, not the right to change these.
 */
#ifndef REXSHARE_H
#define REXSHARE_H
#include <windows.h>
static SECURITY_ATTRIBUTES *rexl_share_sa(DWORD everyone)
{
    static const BYTE all[] = { 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0 }, sys[] = { 1, 1, 0, 0, 0, 0, 0, 5, 18, 0, 0, 0 };
    static const BYTE adm[] = { 1, 2, 0, 0, 0, 0, 0, 5, 32, 0, 0, 0, 0x20, 2, 0, 0 };
    static SECURITY_DESCRIPTOR sd[2]; static SECURITY_ATTRIBUTES sa[2]; static DWORD acl[2][40]; int k = everyone == 0x120001UL;
    if (GetVersion() & 0x80000000UL) return NULL;
    /* (the same words are written whoever comes first) */
    if (!InitializeAcl((ACL *)acl[k], sizeof acl[k], ACL_REVISION) || !AddAccessAllowedAce((ACL *)acl[k], ACL_REVISION, GENERIC_ALL, (PSID)sys) ||
        !AddAccessAllowedAce((ACL *)acl[k], ACL_REVISION, GENERIC_ALL, (PSID)adm) || !AddAccessAllowedAce((ACL *)acl[k], ACL_REVISION, everyone, (PSID)all) ||
        !InitializeSecurityDescriptor(&sd[k], SECURITY_DESCRIPTOR_REVISION) || !SetSecurityDescriptorDacl(&sd[k], TRUE, (ACL *)acl[k], FALSE)) return NULL;
    sa[k].nLength = sizeof sa[k]; sa[k].bInheritHandle = FALSE; sa[k].lpSecurityDescriptor = &sd[k];
    return &sa[k];
}
/* (creating what is there already asks for every right) */
static HANDLE rexl_share_mutex(const char *name)
{
    HANDLE h = CreateMutexA(rexl_share_sa(0x120001UL), FALSE, name);
    return h || GetLastError() != ERROR_ACCESS_DENIED ? h : OpenMutexA(0x100001UL /* SYNCHRONIZE | MUTEX_MODIFY_STATE */, FALSE, name);
}
static HANDLE rexl_share_map(const char *name, DWORD size)
{
    HANDLE h = CreateFileMappingA((HANDLE)(LONG_PTR)-1, rexl_share_sa(0x20007UL), PAGE_READWRITE, 0, size, name);
    return h || GetLastError() != ERROR_ACCESS_DENIED ? h : OpenFileMappingA(FILE_MAP_READ | FILE_MAP_WRITE, FALSE, name);
}
#endif
