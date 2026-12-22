/*
 * RetroExtender - REXSHIM: FormatMessage for HRESULTs of Win32 errors
 * before Windows 2000.
 *
 * Copyright (C) 2026 ages2001
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * for more details.
 *
 * A Win32 error carried as an HRESULT (0x8007xxxx, HRESULT_FROM_WIN32) has
 * its text in the system's message table from Windows 2000 on; NT 3.x / 4.0
 * find no message for it (measured on NT 3.1: 7-Zip showed "Error
 * #80070003" where Windows shows "The system cannot find the path
 * specified.").  The system's text of the Win32 error is given then.
 *
 * The errors of COM, CryptoAPI and WinTrust have their texts in the system's
 * table too (the texts as
 * Microsoft's WINERROR.H documents them): "Class not registered".  Before, a program
 * showed the bare number.  The ones programs meet are in TEXT103.
 */
#include <windows.h>
#include "rex.h"
#include "shimhost.h"

#define REXAPI

static DWORD win32of103(DWORD fl, DWORD id)
{
    if (!(fl & FORMAT_MESSAGE_FROM_SYSTEM) || (fl & FORMAT_MESSAGE_FROM_STRING)) return 0;
    if ((id & 0xFFFF0000UL) != 0x80070000UL) return 0;
    return id & 0xFFFF;
}
static const struct { DWORD id; const char *t; } TEXT103[] = {
    { 0x80004001UL, "Not implemented" }, { 0x80004002UL, "No such interface supported" }, { 0x80004003UL, "Invalid pointer" },
    { 0x80004004UL, "Operation aborted" }, { 0x80004005UL, "Unspecified error" }, { 0x8000FFFFUL, "Catastrophic failure" },
    { 0x8000000AUL, "The data necessary to complete this operation is not yet available." }, { 0x80010106UL, "Cannot change thread mode after it is set." },
    { 0x8001010EUL, "The application called an interface that was marshalled for a different thread." }, { 0x80010108UL, "The object invoked has disconnected from its clients." },
    { 0x80020003UL, "Member not found." }, { 0x80020004UL, "Parameter not found." }, { 0x80020005UL, "Type mismatch." }, { 0x80020006UL, "Unknown name." },
    { 0x80020008UL, "Bad variable type." }, { 0x80020009UL, "Exception occurred." }, { 0x8002000AUL, "Out of present range." }, { 0x8002000BUL, "Invalid index." },
    { 0x8002000EUL, "Invalid number of parameters." }, { 0x8002000FUL, "Parameter not optional." }, { 0x8002801DUL, "Library not registered." }, { 0x80029C4AUL, "Error loading type library/DLL." },
    { 0x80030001UL, "Unable to perform requested operation." }, { 0x80030002UL, "The file could not be found." }, { 0x80030003UL, "The path could not be found." },
    { 0x80030005UL, "Access Denied." }, { 0x80030057UL, "Invalid parameter error." }, { 0x80030070UL, "There is insufficient disk space to complete operation." }, { 0x800300FDUL, "An unexpected error occurred." },
    { 0x80040064UL, "Invalid FORMATETC structure" }, { 0x80040110UL, "Class does not support aggregation (or class object is remote)" }, { 0x80040111UL, "ClassFactory cannot supply requested class" },
    { 0x80040154UL, "Class not registered" }, { 0x80040155UL, "Interface not registered" }, { 0x800401E3UL, "Operation unavailable" }, { 0x800401F0UL, "CoInitialize has not been called." },
    { 0x800401F3UL, "Invalid class string" }, { 0x800401F9UL, "Error in the DLL" }, { 0x800401FBUL, "Object is not registered" },
    { 0x80090001UL, "Bad UID." }, { 0x80090002UL, "Bad Hash." }, { 0x80090003UL, "Bad Key." }, { 0x80090004UL, "Bad Length." }, { 0x80090005UL, "Bad Data." }, { 0x80090006UL, "Invalid Signature." },
    { 0x80090007UL, "Bad Version of provider." }, { 0x80090008UL, "Invalid algorithm specified." }, { 0x80090009UL, "Invalid flags specified." }, { 0x8009000AUL, "Invalid type specified." },
    { 0x8009000BUL, "Key not valid for use in specified state." }, { 0x8009000CUL, "Hash not valid for use in specified state." }, { 0x8009000DUL, "Key does not exist." },
    { 0x8009000EUL, "Insufficient memory available for the operation." }, { 0x8009000FUL, "Object already exists." }, { 0x80090010UL, "Access denied." }, { 0x80090011UL, "Object was not found." },
    { 0x80090016UL, "Keyset does not exist" }, { 0x80090017UL, "Provider type not defined." }, { 0x80090019UL, "Keyset not defined." }, { 0x80090020UL, "An internal error occurred." },
    { 0x80091004UL, "Invalid cryptographic message type." }, { 0x80091007UL, "The hash value is not correct." }, { 0x8009200DUL, "The cryptographic message is not a signed message." }, { 0x80092004UL, "Cannot find object or property." },
    { 0x80092009UL, "Cannot find the requested object." }, { 0x8009200EUL, "The signed cryptographic message does not have a signer for the specified signer index." }, { 0x80092010UL, "The certificate is revoked." },
    { 0x80092012UL, "The revocation function was unable to check revocation for the certificate." }, { 0x80092013UL, "The revocation function was unable to check revocation because the revocation server was offline." },
    { 0x80096001UL, "A system-level error occurred while verifying trust." }, { 0x80096004UL, "The signature of the certificate cannot be verified." }, { 0x80096010UL, "The digital signature of the object did not verify." },
    { 0x800B0001UL, "Unknown trust provider." }, { 0x800B0002UL, "The trust verification action specified is not supported by the specified trust provider." }, { 0x800B0003UL, "The form specified for the subject is not one supported or known by the specified trust provider." },
    { 0x800B0004UL, "The subject is not trusted for the specified action." }, { 0x800B0100UL, "No signature was present in the subject." }, { 0x800B0101UL, "A required certificate is not within its validity period when verifying against the current system clock or the timestamp in the signed file." },
    { 0x800B0109UL, "A certificate chain processed, but terminated in a root certificate which is not trusted by the trust provider." }, { 0x800B010AUL, "A certificate chain could not be built to a trusted root authority." },
    { 0x800B010CUL, "A certificate was explicitly revoked by its issuer." }, { 0x800B010FUL, "The certificate's CN name does not match the passed value." }, { 0x800B0111UL, "The certificate was explicitly marked as untrusted by the user." }
};
static const char *text103(DWORD fl, DWORD id)
{
    int i;
    if (!(id & 0x80000000UL) || !(fl & FORMAT_MESSAGE_FROM_SYSTEM) || (fl & FORMAT_MESSAGE_FROM_STRING)) return NULL;
    for (i = 0; i < (int)(sizeof TEXT103 / sizeof TEXT103[0]); i++) if (TEXT103[i].id == id) return TEXT103[i].t;
    return NULL;
}
#define FL103(f) (((f) & ~(DWORD)(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_FROM_HMODULE)) | FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_IGNORE_INSERTS)

REXAPI DWORD WINAPI rex_FormatMessageW(DWORD fl, LPCVOID src, DWORD id, DWORD lang, LPWSTR buf, DWORD n, va_list *args)
{
    DWORD r = FormatMessageW(fl, src, id, lang, buf, n, args), w;
    if (!r && (w = win32of103(fl, id)) != 0) {
        DWORD e = GetLastError();
        r = FormatMessageW(fl & ~FORMAT_MESSAGE_FROM_HMODULE, NULL, w, lang, buf, n, args);
        if (!r) SetLastError(e);
    } else if (!r) {
        DWORD e = GetLastError(); const char *t = text103(fl, id); WCHAR s[300];
        if (t && MultiByteToWideChar(CP_ACP, 0, t, -1, s, 290)) { lstrcatW(s, L"\r\n"); r = FormatMessageW(FL103(fl), s, 0, 0, buf, n, NULL); }
        if (!r) SetLastError(e);
    }
    return r;
}
REXAPI DWORD WINAPI rex_FormatMessageA(DWORD fl, LPCVOID src, DWORD id, DWORD lang, LPSTR buf, DWORD n, va_list *args)
{
    DWORD r = FormatMessageA(fl, src, id, lang, buf, n, args), w;
    if (!r && (w = win32of103(fl, id)) != 0) {
        DWORD e = GetLastError();
        r = FormatMessageA(fl & ~FORMAT_MESSAGE_FROM_HMODULE, NULL, w, lang, buf, n, args);
        if (!r) SetLastError(e);
    } else if (!r) {
        DWORD e = GetLastError(); const char *t = text103(fl, id); char s[300];
        if (t) { lstrcpyA(s, t); lstrcatA(s, "\r\n"); r = FormatMessageA(FL103(fl), s, 0, 0, buf, n, NULL); }
        if (!r) SetLastError(e);
    }
    return r;
}
