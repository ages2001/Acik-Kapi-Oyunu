/* included by ntdll.c: security descriptors.  In 64-bit code their pointers have 8 bytes; programs fill the structure themselves
 * (Chromium's sandbox), so everything that reads or writes one with pointers is here.  Windows' 32-bit functions get a copy (r64thk.c: sd32) */
typedef struct { u8 rev, rm; USHORT ctl; u32 pad; void *owner, *group; ACL *sacl, *dacl; } SDA;       /* absolute */
typedef struct { u8 rev, rm; USHORT ctl; u32 owner, group, sacl, dacl; } SDR;                          /* in one piece */
#define SD_REL 0x8000
#define SD_BAD ((LONG)0xC0000079)
#define SD_REV ((LONG)0xC0000058)
#define SD_SMALL ((LONG)0xC0000023)
static u32 sid_len(const void *s) { return s ? 8 + 4 * ((const u8*)s)[1] : 0; }
static void *sd_part(const void *sd, int i) { const SDA *a = sd; const SDR *r = sd; if (a->ctl & SD_REL) { u32 o = (&r->owner)[i]; return o ? (u8*)sd + o : 0; } return ((void**)&a->owner)[i]; }       /* 0 owner, 1 group, 2 SACL, 3 DACL */
#undef RtlCreateSecurityDescriptor
#undef RtlValidSecurityDescriptor
#undef RtlLengthSecurityDescriptor
EXP LONG WINAPI RtlCreateSecurityDescriptor(void *sd, u32 rev) { if (rev != 1) return SD_REV; memset(sd, 0, sizeof(SDA)); ((SDA*)sd)->rev = 1; return 0; }
EXP BOOLEAN WINAPI RtlValidSecurityDescriptor(void *sd)
{
    int i; if (!sd || ((SDA*)sd)->rev != 1) return 0;
    for (i = 0; i < 2; i++) { const u8 *s = sd_part(sd, i); if (s && (s[0] != 1 || s[1] > 15)) return 0; }
    for (; i < 4; i++) { const u8 *s = ((SDA*)sd)->ctl & (i == 2 ? 0x10 : 4) ? sd_part(sd, i) : 0; if (s && (s[0] < 2 || s[0] > 4 || *(USHORT*)(s + 2) < 8)) return 0; }
    return 1;
}
static u32 part_len(const void *sd, int i) { const u8 *p = sd_part(sd, i); if (!p || (i == 2 && !(((SDA*)sd)->ctl & 0x10)) || (i == 3 && !(((SDA*)sd)->ctl & 4))) return 0; return i < 2 ? sid_len(p) : *(USHORT*)(p + 2); }
EXP ULONG WINAPI RtlLengthSecurityDescriptor(void *sd) { u32 n = ((SDA*)sd)->ctl & SD_REL ? sizeof(SDR) : sizeof(SDA), i; for (i = 0; i < 4; i++) n += (part_len(sd, i) + 3) & ~3u; return n; }
EXP LONG WINAPI RtlSetControlSecurityDescriptor(void *sd, USHORT mask, USHORT v) { if ((v & ~mask) || (mask & ~0x3F00)) return 0xC000000D; ((SDA*)sd)->ctl = (((SDA*)sd)->ctl & ~mask) | v; return 0; }
EXP LONG WINAPI RtlGetControlSecurityDescriptor(void *sd, USHORT *ctl, u32 *rev) { *rev = ((SDA*)sd)->rev; if (*rev != 1) return SD_REV; *ctl = ((SDA*)sd)->ctl; return 0; }
static LONG set_acl(SDA *a, BOOLEAN there, ACL *l, BOOLEAN def, int i)
{
    int pre = i == 2 ? 0x10 : 4, de = i == 2 ? 0x20 : 8; if (a->rev != 1) return SD_REV; if (a->ctl & SD_REL) return SD_BAD;
    if (!there) { a->ctl &= ~pre; return 0; } a->ctl = (a->ctl & ~de) | pre | (def ? de : 0); if (i == 2) a->sacl = l; else a->dacl = l; return 0;
}
EXP LONG WINAPI RtlSetDaclSecurityDescriptor(void *sd, BOOLEAN there, ACL *l, BOOLEAN def) { return set_acl(sd, there, l, def, 3); }
EXP LONG WINAPI RtlSetSaclSecurityDescriptor(void *sd, BOOLEAN there, ACL *l, BOOLEAN def) { return set_acl(sd, there, l, def, 2); }
static LONG set_sid(SDA *a, void *s, BOOLEAN def, int i) { if (a->rev != 1) return SD_REV; if (a->ctl & SD_REL) return SD_BAD; a->ctl = (a->ctl & ~(i + 1)) | (def ? i + 1 : 0); if (i) a->group = s; else a->owner = s; return 0; }
EXP LONG WINAPI RtlSetOwnerSecurityDescriptor(void *sd, void *s, BOOLEAN def) { return set_sid(sd, s, def, 0); }
EXP LONG WINAPI RtlSetGroupSecurityDescriptor(void *sd, void *s, BOOLEAN def) { return set_sid(sd, s, def, 1); }
static LONG get_acl(void *sd, BOOLEAN *there, ACL **l, BOOLEAN *def, int i) { USHORT c = ((SDA*)sd)->ctl; if (((SDA*)sd)->rev != 1) return SD_REV; *there = (c & (i == 2 ? 0x10 : 4)) != 0; if (*there) { *l = sd_part(sd, i); *def = (c & (i == 2 ? 0x20 : 8)) != 0; } return 0; }
EXP LONG WINAPI RtlGetDaclSecurityDescriptor(void *sd, BOOLEAN *there, ACL **l, BOOLEAN *def) { return get_acl(sd, there, l, def, 3); }
EXP LONG WINAPI RtlGetSaclSecurityDescriptor(void *sd, BOOLEAN *there, ACL **l, BOOLEAN *def) { return get_acl(sd, there, l, def, 2); }
EXP LONG WINAPI RtlGetOwnerSecurityDescriptor(void *sd, void **s, BOOLEAN *def) { if (((SDA*)sd)->rev != 1) return SD_REV; *s = sd_part(sd, 0); *def = ((SDA*)sd)->ctl & 1; return 0; }
EXP LONG WINAPI RtlGetGroupSecurityDescriptor(void *sd, void **s, BOOLEAN *def) { if (((SDA*)sd)->rev != 1) return SD_REV; *s = sd_part(sd, 1); *def = (((SDA*)sd)->ctl & 2) != 0; return 0; }
static LONG to_rel(void *sd, void *to, u32 *n)
{
    u32 need = sizeof(SDR), i, l; SDR *r = to; static const u8 order[4] = { 2, 3, 0, 1 }; if (((SDA*)sd)->rev != 1) return SD_REV; for (i = 0; i < 4; i++) need += (part_len(sd, i) + 3) & ~3u;
    if (*n < need) { *n = need; return SD_SMALL; } *n = need; memset(r, 0, need); r->rev = 1; r->rm = ((SDA*)sd)->rm; r->ctl = ((SDA*)sd)->ctl | SD_REL; need = sizeof(SDR);
    for (i = 0; i < 4; i++) if ((l = part_len(sd, order[i])) != 0) { memmove((u8*)to + need, sd_part(sd, order[i]), l); (&r->owner)[order[i]] = need; need += (l + 3) & ~3u; } return 0;
}
EXP LONG WINAPI RtlMakeSelfRelativeSD(void *sd, void *to, u32 *n) { return to_rel(sd, to, n); }
EXP LONG WINAPI RtlAbsoluteToSelfRelativeSD(void *sd, void *to, u32 *n) { return ((SDA*)sd)->ctl & SD_REL ? SD_BAD : to_rel(sd, to, n); }
EXP LONG WINAPI RtlSelfRelativeToAbsoluteSD(void *sd, void *to, u32 *n, ACL *dacl, u32 *nd, ACL *sacl, u32 *ns, void *owner, u32 *no, void *group, u32 *ng)
{
    SDA *a = to; u32 l[4], small, i; void *b[4]; if (((SDA*)sd)->rev != 1) return SD_REV; if (!(((SDA*)sd)->ctl & SD_REL)) return SD_BAD; for (i = 0; i < 4; i++) l[i] = part_len(sd, i);
    small = *n < sizeof(SDA) || *no < l[0] || *ng < l[1] || *ns < l[2] || *nd < l[3]; *n = sizeof(SDA); *no = l[0]; *ng = l[1]; *ns = l[2]; *nd = l[3]; if (small) return SD_SMALL;
    b[0] = owner; b[1] = group; b[2] = sacl; b[3] = dacl; memset(a, 0, sizeof *a); a->rev = 1; a->rm = ((SDA*)sd)->rm; a->ctl = ((SDA*)sd)->ctl & ~SD_REL; for (i = 0; i < 4; i++) if (l[i]) { memmove(b[i], sd_part(sd, i), l[i]); ((void**)&a->owner)[i] = b[i]; } return 0;
}
EXP LONG WINAPI RtlCopySecurityDescriptor(void *sd, void **to) { u32 n = RtlLengthSecurityDescriptor(sd); void *p; if (!(((SDA*)sd)->ctl & SD_REL)) return SD_BAD; p = HeapAlloc(HEAP, 0, n); if (!p) return 0xC0000017; memmove(p, sd, n); *to = p; return 0; }
