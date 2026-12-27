/*
 * rnsip.c - REXNET.DLL: the signed file types besides programs, and what their hashes cover
 * by the Retro Driver Consortium (initial development: ages2001)
 *
 * Wine's WINTRUST checks the hash of a program only; of a cabinet, a Windows
 * Installer package or a file named in a catalog it checks that somebody
 * trusted signed something.  Here the hash in the signature is compared with
 * the file for these as well:
 *
 *   cabinet             the header without its checksum fields and without the
 *                       place of the signature, then everything up to the signature
 *   Windows Installer   the streams in the order of their names, each folder's
 *   (.msi .msp .mst)    class number behind it; with \5MsiDigitalSignatureEx also
 *                       names, sizes and times, whose hash that stream is
 *   catalog member      the hash of a program without its signature, else of the
 *                       whole file, listed in the catalog
 *
 * An installer package keeps its signature in the stream \5DigitalSignature.
 * The compound file is read here and not through OLE32: a signature must also
 * be readable where nobody called CoInitialize, and OLE32 does not say in
 * which order or with which times things stand in the file.
 */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <windef.h>
#include <winbase.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>
#include <mscat.h>
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(wintrust);

static DWORD g16(const BYTE *p) { return p[0] | p[1] << 8; }
static DWORD g32(const BYTE *p) { return p[0] | p[1] << 8 | p[2] << 16 | (DWORD)p[3] << 24; }

static BOOL rd_at(HANDLE f, ULONGLONG at, void *buf, DWORD n)
{
    LONG hi = (LONG)(at >> 32); DWORD got;
    if (SetFilePointer(f, (LONG)(DWORD)at, &hi, FILE_BEGIN) == INVALID_SET_FILE_POINTER && GetLastError() != NO_ERROR) return FALSE;
    return ReadFile(f, buf, n, &got, NULL) && got == n;
}
static ULONGLONG file_size(HANDLE f)
{
    DWORD hi = 0, lo = GetFileSize(f, &hi);
    return lo == INVALID_FILE_SIZE && GetLastError() != NO_ERROR ? 0 : (ULONGLONG)hi << 32 | lo;
}
static BOOL hash_range(HANDLE f, ULONGLONG from, ULONGLONG to, HCRYPTHASH h)
{
    BYTE *b; BOOL ok = TRUE;
    if (from > to || !(b = malloc(65536))) return FALSE;
    while (ok && from < to) {
        DWORD n = to - from > 65536 ? 65536 : (DWORD)(to - from);
        ok = rd_at(f, from, b, n) && CryptHashData(h, b, n, 0);
        from += n;
    }
    free(b);
    return ok;
}

/* ---- compound files --------------------------------------------------------- */
#define ENDC 0xFFFFFFFEu                               /* end of a chain; above it: free, FAT, DIFAT */
#define NOSTREAM 0xFFFFFFFFu
struct cfb {
    HANDLE f; DWORD ss, ms, cut, nfat, nmini, ndir, minib;  /* sector sizes, FAT entries, small FAT entries, folder entries, bytes in the small streams */
    DWORD *fat, *mini; BYTE *dir, *small;
};
static ULONGLONG sec_at(const struct cfb *c, DWORD s) { return ((ULONGLONG)s + 1) * c->ss; }

/* a chain of whole sectors into memory */
static BYTE *load_chain(struct cfb *c, DWORD s, DWORD limit, DWORD *bytes)
{
    DWORD n = 0, i, t; BYTE *b;
    for (t = s; t < c->nfat && n <= c->nfat; t = c->fat[t]) n++;
    if (t != ENDC || n > c->nfat || (limit && n > limit / c->ss + 1)) return NULL;
    if (!(b = malloc(n * c->ss + 1))) return NULL;
    for (i = 0, t = s; i < n; i++, t = c->fat[t])
        if (!rd_at(c->f, sec_at(c, t), b + i * c->ss, c->ss)) { free(b); return NULL; }
    *bytes = n * c->ss;
    return b;
}
static void cfb_close(struct cfb *c)
{
    free(c->fat); free(c->mini); free(c->dir); free(c->small);
    memset(c, 0, sizeof(*c));
}
static BOOL cfb_open(struct cfb *c, HANDLE f)
{
    static const BYTE MAGIC[8] = { 0xD0,0xCF,0x11,0xE0,0xA1,0xB1,0x1A,0xE1 };
    BYTE h[512], *sec = NULL; DWORD nf, i, d, nd, per, left, k; ULONGLONG size = file_size(f);
    memset(c, 0, sizeof(*c)); c->f = f;
    if (size < 1024 || !rd_at(f, 0, h, 512) || memcmp(h, MAGIC, 8)) return FALSE;
    if (g16(h + 30) != 9 && g16(h + 30) != 12) return FALSE;
    if (g16(h + 32) != 6) return FALSE;
    c->ss = 1u << g16(h + 30); c->ms = 64; c->cut = g32(h + 56); per = c->ss / 4;
    nf = g32(h + 44); nd = g32(h + 72);
    if (!nf || nf > size / c->ss) return FALSE;
    c->nfat = nf * per;
    if (!(c->fat = malloc(nf * c->ss)) || !(sec = malloc(c->ss))) goto bad;
    for (i = 0; i < nf && i < 109; i++)
        if (!rd_at(f, sec_at(c, g32(h + 76 + 4 * i)), c->fat + i * per, c->ss)) goto bad;
    for (d = g32(h + 68), left = nd; i < nf; d = g32(sec + c->ss - 4)) {
        if (!left-- || d >= ENDC || !rd_at(f, sec_at(c, d), sec, c->ss)) goto bad;
        for (k = 0; k + 1 < per && i < nf; k++, i++)
            if (!rd_at(f, sec_at(c, g32(sec + 4 * k)), c->fat + i * per, c->ss)) goto bad;
    }
    free(sec); sec = NULL;
    if (!(c->dir = load_chain(c, g32(h + 48), 0, &k)) || k < 128) goto bad;
    c->ndir = k / 128;
    if (g32(h + 64)) {
        if (!(c->mini = (DWORD *)load_chain(c, g32(h + 60), 0, &k))) goto bad;
        c->nmini = k / 4;
        if (!(c->small = load_chain(c, g32(c->dir + 116), 0, &c->minib))) goto bad;
    }
    return TRUE;
bad:
    free(sec); cfb_close(c);
    return FALSE;
}
#define ENT(c, i) ((c)->dir + (i) * 128)
static DWORD namelen(const BYTE *e) { DWORD n = g16(e + 64); return n >= 2 && n <= 64 ? n - 2 : 0; }   /* bytes, without the 0 */

/* a stream: into a hash or into memory (one of the two) */
static BOOL stream_out(struct cfb *c, DWORD i, HCRYPTHASH h, BYTE *out)
{
    const BYTE *e = ENT(c, i); DWORD left = g32(e + 120), s = g32(e + 116), steps = 0, n; BYTE *b = NULL; BOOL ok = TRUE;
    if (!left) return TRUE;
    if (left < c->cut) {
        while (ok && left) {
            n = left < c->ms ? left : c->ms;
            if (s >= c->nmini || steps++ > c->nmini || (ULONGLONG)s * c->ms + n > c->minib) return FALSE;
            if (out) { memcpy(out, c->small + s * c->ms, n); out += n; }
            else ok = CryptHashData(h, c->small + s * c->ms, n, 0);
            left -= n; s = c->mini[s];
        }
        return ok;
    }
    if (!(b = malloc(65536))) return FALSE;
    while (ok && left) {                               /* sectors that follow each other in one go */
        DWORD first = s, run = 0;
        while (run < 65536 / c->ss && run * c->ss < left && s == first + run) {
            if (s >= c->nfat || steps++ > c->nfat) { free(b); return FALSE; }
            run++; s = c->fat[s];
        }
        n = run * c->ss < left ? run * c->ss : left;
        ok = rd_at(c->f, sec_at(c, first), b, n);
        if (ok && out) { memcpy(out, b, n); out += n; }
        else if (ok) ok = CryptHashData(h, b, n, 0);
        left -= n;
    }
    free(b);
    return ok;
}

/* the entries of a folder, in the order the hash wants: names compared as bytes, a longer one of two alike behind */
static int name_order(struct cfb *c, DWORD x, DWORD y)
{
    const BYTE *a = ENT(c, x), *b = ENT(c, y); DWORD la = namelen(a) + 2, lb = namelen(b) + 2; int r = memcmp(a, b, la < lb ? la : lb);
    return r ? r : la > lb ? 1 : la < lb ? -1 : 0;
}
static DWORD *children(struct cfb *c, DWORD folder, DWORD *count)
{
    DWORD *l = malloc(c->ndir * sizeof(DWORD)), *st = malloc((2 * c->ndir + 1) * sizeof(DWORD)), n = 0, sp = 0, gap, i, j, t;
    BYTE *seen = calloc(c->ndir, 1);
    *count = 0;
    if (!l || !st || !seen) goto bad;
    st[sp++] = g32(ENT(c, folder) + 76);
    while (sp) {
        DWORD k = st[--sp];
        if (k == NOSTREAM) continue;
        if (k >= c->ndir || seen[k]) goto bad;
        seen[k] = 1; l[n++] = k;
        st[sp++] = g32(ENT(c, k) + 68); st[sp++] = g32(ENT(c, k) + 72);
    }
    for (gap = n / 2; gap; gap /= 2)
        for (i = gap; i < n; i++)
            for (t = l[i], j = i; ; j -= gap) { if (j < gap || name_order(c, l[j - gap], t) <= 0) { l[j] = t; break; } l[j] = l[j - gap]; }
    free(st); free(seen); *count = n;
    return l;
bad:
    free(l); free(st); free(seen);
    return NULL;
}
static const WCHAR SIGNAME[] = { 5,'D','i','g','i','t','a','l','S','i','g','n','a','t','u','r','e' };
static const WCHAR EXNAME[] = { 5,'M','s','i','D','i','g','i','t','a','l','S','i','g','n','a','t','u','r','e','E','x' };
static int is_sig(const BYTE *e)
{
    DWORD n = namelen(e);
    return n == sizeof(SIGNAME) && !memcmp(e, SIGNAME, n) ? 1 : n == sizeof(EXNAME) && !memcmp(e, EXNAME, n) ? 2 : 0;
}
static DWORD root_stream(struct cfb *c, int which)
{
    DWORD n, i, r = 0, *l = children(c, 0, &n);
    for (i = 0; l && i < n; i++) if (ENT(c, l[i])[66] == 2 && is_sig(ENT(c, l[i])) == which) r = l[i];
    free(l);
    return r;
}
static BOOL hash_folder(struct cfb *c, DWORD folder, HCRYPTHASH h, int depth)
{
    DWORD n, i, *l = depth < 64 ? children(c, folder, &n) : NULL; BOOL ok = l != NULL;
    for (i = 0; ok && i < n; i++) {
        const BYTE *e = ENT(c, l[i]);
        if (!folder && is_sig(e)) continue;
        if (e[66] == 2) ok = stream_out(c, l[i], h, NULL);
        else if (e[66] == 1) ok = hash_folder(c, l[i], h, depth + 1);
    }
    free(l);
    return ok && CryptHashData(h, ENT(c, folder) + 80, 16, 0);
}
static BOOL hash_names_of(const BYTE *e, HCRYPTHASH h)
{
    BYTE t = e[66];
    return (t == 5 || !namelen(e) || CryptHashData(h, e, namelen(e), 0)) &&
        (t == 2 ? CryptHashData(h, e + 120, 4, 0) : CryptHashData(h, e + 80, 16, 0)) &&
        CryptHashData(h, e + 96, 4, 0) && (t == 5 || CryptHashData(h, e + 100, 16, 0));
}
static BOOL hash_names(struct cfb *c, DWORD folder, HCRYPTHASH h, int depth)
{
    DWORD n, i, *l = depth < 64 ? children(c, folder, &n) : NULL; BOOL ok = l && hash_names_of(ENT(c, folder), h);
    for (i = 0; ok && i < n; i++) {
        const BYTE *e = ENT(c, l[i]);
        if (!folder && is_sig(e)) continue;
        if (e[66] == 2) ok = hash_names_of(e, h);
        else if (e[66] == 1) ok = hash_names(c, l[i], h, depth + 1);
    }
    free(l);
    return ok;
}

/* ---- Windows Installer packages: the CryptSIP functions' part (crypt32/sip.c, wintrust/crypt.c) ---- */
const GUID rn_msi_subject = { 0x000C10F1, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } };

BOOL rn_is_msi(HANDLE f)
{
    static const GUID TAIL = { 0x000C1082, 0, 0, { 0xC0,0,0,0,0,0,0,0x46 } };
    struct cfb c; DWORD k; BOOL r;
    if (!cfb_open(&c, f)) return FALSE;
    k = g32(ENT(&c, 0) + 80);
    r = (k == 0x000C1082 || k == 0x000C1084 || k == 0x000C1086) && !memcmp(ENT(&c, 0) + 84, (const BYTE *)&TAIL + 4, 12);
    cfb_close(&c);
    return r;
}
/* the signature: *size bytes of room, then its length */
BOOL rn_msi_message(HANDLE f, DWORD *size, BYTE *out)
{
    struct cfb c; DWORD i, n; BOOL r = FALSE;
    if (!cfb_open(&c, f)) { SetLastError(ERROR_BAD_FORMAT); return FALSE; }
    if (!(i = root_stream(&c, 1)) || !(n = g32(ENT(&c, i) + 120))) SetLastError(TRUST_E_NOSIGNATURE);
    else if (!out) { *size = n; r = TRUE; }
    else if (*size < n) { *size = n; SetLastError(ERROR_INSUFFICIENT_BUFFER); }
    else if (!stream_out(&c, i, 0, out)) SetLastError(ERROR_FILE_CORRUPT);
    else { *size = n; r = TRUE; }
    cfb_close(&c);
    return r;
}

static DWORD msi_hash(HANDLE f, HCRYPTPROV prov, ALG_ID alg, HCRYPTHASH h)
{
    struct cfb c; DWORD i, n, m; DWORD err = TRUST_E_BAD_DIGEST; HCRYPTHASH h2 = 0; BYTE ex[64], own[64];
    if (!cfb_open(&c, f)) return TRUST_E_NOSIGNATURE;
    if ((i = root_stream(&c, 2))) {                    /* names, sizes and times */
        n = g32(ENT(&c, i) + 120); m = sizeof(own);
        if (n > sizeof(ex) || !stream_out(&c, i, 0, ex) || !CryptCreateHash(prov, alg, 0, 0, &h2) || !hash_names(&c, 0, h2, 0) ||
            !CryptGetHashParam(h2, HP_HASHVAL, own, &m, 0) || m != n || memcmp(own, ex, n) || !CryptHashData(h, ex, n, 0)) goto done;
    }
    if (hash_folder(&c, 0, h, 0)) err = ERROR_SUCCESS;
done:
    if (h2) CryptDestroyHash(h2);
    cfb_close(&c);
    return err;
}

/* ---- cabinets --------------------------------------------------------------- */
static DWORD cab_hash(HANDLE f, HCRYPTHASH h)
{
    BYTE b[60], z; DWORD fl, at, i, sig; ULONGLONG size = file_size(f);
    if (!rd_at(f, 0, b, 60) || memcmp(b, "MSCF", 4)) return TRUST_E_NOSIGNATURE;
    fl = g16(b + 30); sig = g32(b + 44);
    if (!(fl & 4) || g16(b + 36) < 20 || !sig || (ULONGLONG)sig + g32(b + 48) > size) return TRUST_E_NOSIGNATURE;
    if (g16(b + 36) != 20) return TRUST_E_BAD_DIGEST;  /* more in the header than a signature's place: nobody signs that */
    if (!CryptHashData(h, b, 4, 0) || !CryptHashData(h, b + 8, 26, 0) || !CryptHashData(h, b + 56, 4, 0)) return GetLastError();
    for (at = 60, i = (fl & 1 ? 2 : 0) + (fl & 2 ? 2 : 0); i; i--)      /* names of the neighbours */
        do { if (at >= sig || !rd_at(f, at++, &z, 1) || !CryptHashData(h, &z, 1, 0)) return TRUST_E_BAD_DIGEST; } while (z);
    /* what stands behind the signature is not covered: there must be nothing (a few bytes of zeros round the length up) */
    for (size -= (ULONGLONG)sig + g32(b + 48), i = 0; i < size; i++)
        if (size > 8 || !rd_at(f, (ULONGLONG)sig + g32(b + 48) + i, &z, 1) || z) return TRUST_E_BAD_DIGEST;
    return hash_range(f, at, sig, h) ? ERROR_SUCCESS : TRUST_E_BAD_DIGEST;
}

/* ---- a file named in a catalog: a program without checksum and signature, else all of it ---- */
static DWORD member_hash(HANDLE f, HCRYPTHASH h)
{
    BYTE d[64], n[256]; DWORD pe, opt, dir, sig = 0; ULONGLONG size = file_size(f), end = size; static const BYTE ZERO[8];
    if (size < 64 + 256 || !rd_at(f, 0, d, 64) || g16(d) != IMAGE_DOS_SIGNATURE || (pe = g32(d + 60)) > size - 256 || !rd_at(f, pe, n, 256) ||
        g32(n) != IMAGE_NT_SIGNATURE || ((opt = g16(n + 24)) != 0x10B && opt != 0x20B))
        return hash_range(f, 0, size, h) ? ERROR_SUCCESS : GetLastError();
    dir = opt == 0x10B ? 24 + 96 + 32 : 24 + 112 + 32;
    if (g32(n + dir - 36) > 4) sig = g32(n + dir);
    if (sig) { if (sig < pe + dir + 8 || (ULONGLONG)sig + g32(n + dir + 4) != size) return TRUST_E_BAD_DIGEST; end = sig; }
    if (!hash_range(f, 0, pe + 88, h) || !hash_range(f, pe + 92, pe + dir, h) || !hash_range(f, pe + dir + 8, end, h)) return GetLastError();
    if (!sig && (size & 7) && !CryptHashData(h, ZERO, 8 - (DWORD)(size & 7), 0)) return GetLastError();
    return ERROR_SUCCESS;
}

/* ---- what WINTRUST asks (softpub.c) ------------------------------------------ */
#define KIND_CAB 1
#define KIND_MSI 2
#define KIND_MEMBER 3
static DWORD own_hash(HANDLE f, int kind, ALG_ID alg, BYTE own[64], DWORD *n)
{
    HCRYPTPROV prov = 0; HCRYPTHASH h = 0; DWORD err; LONG lo, hi = 0;
    lo = SetFilePointer(f, 0, &hi, FILE_CURRENT);
    if (!CryptAcquireContextW(&prov, NULL, MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return GetLastError();
    if (!CryptCreateHash(prov, alg, 0, 0, &h)) err = GetLastError();
    else {
        err = kind == KIND_CAB ? cab_hash(f, h) : kind == KIND_MSI ? msi_hash(f, prov, alg, h) : member_hash(f, h);
        *n = 64;
        if (!err && !CryptGetHashParam(h, HP_HASHVAL, own, n, 0)) err = GetLastError();
        CryptDestroyHash(h);
    }
    CryptReleaseContext(prov, 0);
    SetFilePointer(f, lo, &hi, FILE_BEGIN);
    return err;
}
static DWORD compare(HANDLE f, int kind, const SPC_INDIRECT_DATA_CONTENT *d)
{
    ALG_ID alg = CertOIDToAlgId(d->DigestAlgorithm.pszObjId); BYTE own[64]; DWORD n = 0, err;
    if (!alg) return TRUST_E_SYSTEM_ERROR;
    if ((err = own_hash(f, kind, alg, own, &n))) return err;
    return n == d->Digest.cbData && !memcmp(own, d->Digest.pbData, n) ? ERROR_SUCCESS : TRUST_E_BAD_DIGEST;
}

/* the hash of a file against the one that was signed: 0 or why it is not to be trusted */
DWORD rn_verify_subject(const GUID *subject, const SPC_INDIRECT_DATA_CONTENT *d, HANDLE f)
{
    static const GUID PE = { 0xC689AAB8, 0x8E78, 0x11D0, { 0x8C,0x47,0x00,0xC0,0x4F,0xC2,0x95,0xEE } };
    static const GUID CAB = { 0xC689AABA, 0x8E78, 0x11D0, { 0x8C,0x47,0x00,0xC0,0x4F,0xC2,0x95,0xEE } };
    static const GUID CAT = { 0xDE351A43, 0x8E59, 0x11D0, { 0x8C,0x47,0x00,0xC0,0x4F,0xC2,0x95,0xEE } };
    if (IsEqualGUID(subject, &CAT)) return ERROR_SUCCESS;       /* a catalog's list is itself what is signed */
    if (IsEqualGUID(subject, &CAB)) return compare(f, KIND_CAB, d);
    if (IsEqualGUID(subject, &rn_msi_subject)) return compare(f, KIND_MSI, d);
    if (IsEqualGUID(subject, &PE)) return compare(f, KIND_MEMBER, d);
    FIXME("no hash for %s\n", debugstr_guid(subject));
    return TRUST_E_SUBJECT_FORM_UNKNOWN;                        /* unknown is not the same as unchanged */
}

/* a file is what the (signed) catalog lists: its hash, given by the caller or taken from the file, stands in it */
DWORD rn_verify_member(HCRYPTMSG msg, DWORD enc, WINTRUST_CATALOG_INFO *ci)
{
    DWORD size = 0, n = 0, i, j, k, err = TRUST_E_BAD_DIGEST; BYTE *b; CTL_INFO *ctl = NULL; HANDLE f = NULL; BOOL own = FALSE;
    const BYTE *given = NULL; DWORD ngiven = 0; BYTE hash[64];
    if (ci->cbStruct >= FIELD_OFFSET(WINTRUST_CATALOG_INFO, cbCalculatedFileHash) + sizeof(DWORD) && ci->pbCalculatedFileHash) { given = ci->pbCalculatedFileHash; ngiven = ci->cbCalculatedFileHash; }
    if (!given) {
        if (ci->hMemberFile && ci->hMemberFile != INVALID_HANDLE_VALUE) f = ci->hMemberFile;
        else if (ci->pcwszMemberFilePath) {
            f = CreateFileW(ci->pcwszMemberFilePath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); own = TRUE;
            if (f == INVALID_HANDLE_VALUE) return CRYPT_E_FILE_ERROR;
        }
        else return ERROR_INVALID_PARAMETER;
    }
    if (!CryptMsgGetParam(msg, CMSG_CONTENT_PARAM, 0, NULL, &size) || !(b = malloc(size))) { err = GetLastError(); goto shut; }
    if (!CryptMsgGetParam(msg, CMSG_CONTENT_PARAM, 0, b, &size) || !CryptDecodeObject(enc, PKCS_CTL, b, size, 0, NULL, &n) ||
        !(ctl = malloc(n)) || !CryptDecodeObject(enc, PKCS_CTL, b, size, 0, ctl, &n)) { err = GetLastError(); if (!err) err = TRUST_E_BAD_DIGEST; goto done; }
    for (i = 0; err && i < ctl->cCTLEntry; i++)
        for (j = 0; err && j < ctl->rgCTLEntry[i].cAttribute; j++) {
            const CRYPT_ATTRIBUTE *a = &ctl->rgCTLEntry[i].rgAttribute[j]; SPC_INDIRECT_DATA_CONTENT *d; DWORD m = 0;
            if (strcmp(a->pszObjId, SPC_INDIRECT_DATA_OBJID)) continue;
            for (k = 0; err && k < a->cValue; k++) {
                if (!CryptDecodeObject(enc, SPC_INDIRECT_DATA_CONTENT_STRUCT, a->rgValue[k].pbData, a->rgValue[k].cbData, 0, NULL, &m) || !(d = malloc(m))) continue;
                if (CryptDecodeObject(enc, SPC_INDIRECT_DATA_CONTENT_STRUCT, a->rgValue[k].pbData, a->rgValue[k].cbData, 0, d, &m)) {
                    if (!given && d->Digest.cbData != ngiven) {     /* the file's hash, once for each kind of hash */
                        ALG_ID alg = CertOIDToAlgId(d->DigestAlgorithm.pszObjId);
                        ngiven = 0;
                        if (alg && own_hash(f, KIND_MEMBER, alg, hash, &ngiven)) ngiven = 0;
                    }
                    if (ngiven && d->Digest.cbData == ngiven && !memcmp(d->Digest.pbData, given ? given : hash, ngiven)) err = ERROR_SUCCESS;
                }
                free(d);
            }
        }
done:
    free(ctl); free(b);
shut:
    if (own) CloseHandle(f);
    return err;
}
