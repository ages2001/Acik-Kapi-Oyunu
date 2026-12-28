/*
 * RetroExtender - REXSHIM: FormatMessage for HRESULTs of Win32 errors
 * before Windows 2000.
 *
 * Copyright (C) 2026 Retro Driver Consortium; initial development by ages2001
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
 *
 * WININET.DLL has the texts of its errors (12001 ...) in itself; a program
 * asks for them with that DLL's handle.  REXSHIM / REXNET are that DLL here:
 * the texts of NET103, in our own words.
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
static const struct { WORD id; const char *t; } NET103[] = {
    { 12001, "No more Internet handles can be made." }, { 12002, "The request has timed out." }, { 12003, "The server sent an error message of its own." },
    { 12004, "An internal error occurred." }, { 12005, "The address (URL) is not valid." }, { 12006, "The kind of address (URL) is not known or not supported." },
    { 12007, "The name of the server could not be found." }, { 12008, "The protocol could not be found." }, { 12009, "The option is not valid." },
    { 12010, "The length of the option is not right." }, { 12011, "This option can be read, not set." }, { 12012, "The Internet functions are shutting down." },
    { 12013, "The user name is wrong." }, { 12014, "The password is wrong." }, { 12015, "The login was refused." }, { 12016, "This operation is not valid." },
    { 12017, "The operation was cancelled." }, { 12018, "This handle is of the wrong kind for the operation." }, { 12019, "The handle is in the wrong state for the operation." },
    { 12020, "The request cannot be made through a proxy." }, { 12021, "A value in the registry was not found." }, { 12022, "A value in the registry is not right." },
    { 12023, "There is no direct access to the network now." }, { 12024, "An asynchronous request had no context." }, { 12025, "No callback function was set for an asynchronous request." },
    { 12026, "Other requests are pending." }, { 12027, "The format of the request is not valid." }, { 12028, "The item was not found." }, { 12029, "The server could not be reached." },
    { 12030, "The connection to the server was broken off." }, { 12031, "The connection to the server was reset." }, { 12032, "The request has to be made again." },
    { 12033, "The request to the proxy was not valid." }, { 12034, "The user has to be asked first." }, { 12036, "The handle exists already." },
    { 12037, "The date of the server's certificate is not valid." }, { 12038, "The name in the server's certificate is not that of the server." },
    { 12039, "The connection changes from unprotected to protected." }, { 12040, "The connection changes from protected to unprotected." },
    { 12041, "Some of the contents are not protected." }, { 12042, "Data is being changed or sent over an unprotected connection." },
    { 12043, "Data is being sent over an unprotected connection." }, { 12044, "The server wants a certificate of the client." },
    { 12045, "The certificate comes from an authority that is not known." }, { 12046, "Client authorization is not set up on this computer." },
    { 12047, "An asynchronous thread could not be started." }, { 12048, "The redirection leads to another protocol." }, { 12049, "Another dialog is still open." },
    { 12050, "The dialog has to be shown again." }, { 12055, "There are errors in the server's certificate." }, { 12056, "The certificate does not say where to ask whether it is revoked." },
    { 12057, "It could not be found out whether the certificate is revoked." }, { 12150, "The header was not found." }, { 12151, "The server sent no headers." },
    { 12152, "The server's answer could not be understood." }, { 12153, "The header is not valid." }, { 12154, "The question for headers is not valid." },
    { 12155, "The header is there already." }, { 12156, "The redirection failed." }, { 12157, "There was an error in the protected channel (SSL/TLS)." },
    { 12158, "The file could not be kept in the cache." }, { 12159, "TCP/IP is not installed." }, { 12160, "The request was not redirected." },
    { 12161, "The cookie has to be confirmed by the user." }, { 12162, "The cookie was refused." }, { 12163, "There is no connection to the Internet." },
    { 12164, "The server cannot be reached." }, { 12165, "The proxy cannot be reached." }, { 12166, "There is an error in the script for the automatic proxy." },
    { 12167, "The script for the automatic proxy could not be downloaded." }, { 12168, "The redirection has to be confirmed by the user." }, { 12169, "The certificate is not valid." },
    { 12170, "The certificate is revoked." }, { 12171, "The operation failed because of a security check." }, { 12172, "The Internet functions are not initialized." },
    { 12174, "The login failed; the server's page says why." }
};
/* Windows Sockets: in the system's messages since Windows 2000 (Chrome takes them for granted: its log of the network ended
 * the process at a name that was not found) */
static const struct { WORD id; const char *t; } WSA103[] = {
    { 10004, "The operation was interrupted." }, { 10009, "The file handle is not valid." }, { 10013, "Access to the socket is not allowed in this way." },
    { 10014, "The address of the data is not valid." }, { 10022, "An argument is not valid." }, { 10024, "Too many sockets are open." },
    { 10035, "The operation cannot be completed at once." }, { 10036, "Another socket operation is still under way." }, { 10037, "The operation is under way on this socket already." },
    { 10038, "The operation was tried on something that is not a socket." }, { 10039, "An address is missing." },
    { 10040, "The message is larger than the buffer or a limit of the network." }, { 10041, "The protocol does not fit the type of the socket." },
    { 10042, "The option or level is not known to the protocol." }, { 10043, "The protocol is not set up here, or does not exist." },
    { 10044, "This type of socket is not supported in this address family." }, { 10045, "The operation is not supported by this kind of object." },
    { 10046, "The protocol family is not set up here, or does not exist." }, { 10047, "The address does not fit the protocol." },
    { 10048, "The address (protocol, network address, port) is in use already." }, { 10049, "The address is not valid here." }, { 10050, "The network is down." },
    { 10051, "The network cannot be reached." }, { 10052, "The network dropped the connection." }, { 10053, "The connection was broken off by the software of this computer." },
    { 10054, "The connection was closed by the other computer." }, { 10055, "There is not enough buffer space for the operation." }, { 10056, "The socket is connected already." },
    { 10057, "The socket is not connected." }, { 10058, "The socket was shut down already." }, { 10059, "Too many references to a kernel object." },
    { 10060, "The other computer did not answer in time." }, { 10061, "The other computer refused the connection." }, { 10062, "The name cannot be translated." },
    { 10063, "The name is too long." }, { 10064, "The other computer is down." }, { 10065, "There is no route to the other computer." }, { 10066, "The folder is not empty." },
    { 10067, "Too many processes use Windows Sockets." }, { 10068, "The quota is used up." }, { 10069, "The disk quota is used up." }, { 10070, "The file is no longer there." },
    { 10071, "The item is not on this computer." }, { 10091, "The network subsystem is not ready." }, { 10092, "This version of Windows Sockets is not supported." },
    { 10093, "WSAStartup was not called, or it failed." }, { 10101, "The other side is shutting down." }, { 10102, "There are no more results." }, { 10103, "The call was cancelled." },
    { 10104, "The table of procedures is not valid." }, { 10105, "The service provider is not valid." }, { 10106, "The service provider could not be started." },
    { 10107, "A system call failed." }, { 10108, "The service is not known." }, { 10109, "The class was not found." }, { 10110, "There are no more results." },
    { 10111, "The call was cancelled." }, { 10112, "The query was refused." }, { 11001, "The host is not known." },
    { 11002, "The name could not be found out now; the server for names did not answer." }, { 11003, "An error that cannot be put right came up while the name was looked up." },
    { 11004, "The name is valid, but there is no data of the wanted kind for it." }
};
/* Win32 errors that came after Windows NT 4.0 (Windows Installer's; measured on NT 3.51: Python's set-up said "Unspecified error" for 1603) */
static const struct { WORD id; const char *t; } NEW103[] = {
    { 1601, "The Windows Installer service could not be reached." },
    { 1602, "The user cancelled the installation." },
    { 1603, "A fatal error occurred during installation." },
    { 1604, "The installation is suspended, not complete." },
    { 1605, "This action is only valid for products that are installed." },
    { 1606, "The feature is not known." },
    { 1607, "The component is not known." },
    { 1608, "The property is not known." },
    { 1609, "The handle is in a state that is not valid." },
    { 1610, "The configuration data of this product is corrupt." },
    { 1611, "The component is not present." },
    { 1612, "The source of the installation is not available. Look whether it is there and can be reached." },
    { 1613, "This package needs a newer version of the Windows Installer service." },
    { 1614, "The product is uninstalled." },
    { 1615, "The syntax of the SQL query is not valid or not supported." },
    { 1616, "The field of the record does not exist." },
    { 1617, "The device has been removed." },
    { 1618, "Another installation is under way. Finish that one first." },
    { 1619, "The installation package could not be opened. Look whether it is there and can be read, or ask its maker whether it is valid." },
    { 1620, "The installation package could not be opened. Ask its maker whether it is a valid Windows Installer package." },
    { 1621, "The user interface of Windows Installer could not be started." },
    { 1622, "The log file of the installation could not be opened. Look whether its place exists and can be written to." },
    { 1623, "The language of this package is not supported by this system." },
    { 1624, "The transforms could not be applied. Look whether their paths are right." },
    { 1625, "The installation is forbidden by a policy of this system." },
    { 1626, "The function could not be carried out." },
    { 1627, "The function failed while it was carried out." },
    { 1628, "The table given is not valid or not known." },
    { 1629, "The data given is of the wrong type." },
    { 1630, "Data of this type is not supported." },
    { 1631, "The Windows Installer service could not be started." },
    { 1632, "The folder for temporary files is full or cannot be reached." },
    { 1633, "This package is not supported on this kind of processor." },
    { 1634, "The component is not used on this computer." },
    { 1635, "The update package could not be opened. Look whether it is there and can be read." },
    { 1636, "The update package could not be opened. Ask its maker whether it is valid." },
    { 1637, "This update package needs a newer version of the Windows Installer service." },
    { 1638, "Another version of this product is installed already." },
    { 1639, "The command line is not valid." },
    { 1640, "Installations from a Terminal Services session need administrator rights." },
    { 1641, "The installation succeeded and has started a restart of the computer." },
    { 1642, "The update cannot be installed: the program it is for is missing, or the update is for another version." },
    { 1643, "The update is forbidden by a policy of this system." },
    { 1644, "The changes are forbidden by a policy of this system." },
    { 1645, "Windows Installer does not allow installations from a Remote Desktop connection." },
    { 1646, "The update cannot be removed by itself." },
    { 1647, "The update is not applied to this product." },
    { 1648, "No valid order was found for the updates." },
    { 1649, "A policy forbids the removal of the update." },
    { 1650, "The XML data of the update is not valid." },
    { 1651, "Windows Installer does not allow the update of a managed advertised product." },
    { 1652, "Windows Installer cannot be used in safe mode." },
    { 1653, "Multi-package transactions need rollback, which is switched off." },
    { 1654, "The program is not supported on this kind of processor." },
    { 3010, "The operation succeeded. The changes take effect after a restart." },
    { 14001, "The configuration of the program for side by side assemblies is wrong. The event log may say more." }
};
static const char *text103(DWORD fl, DWORD id);
/* the same for 0x8007xxxx; the ones of WININET are in the system's table in this form (0x80072EE7) */
static const char *hr103(DWORD fl, DWORD w)
{
    const char *t = text103(fl, w);
    return t || w < 12000 || w > 12175 ? t : text103(FORMAT_MESSAGE_FROM_HMODULE, w);
}
static const char *text103(DWORD fl, DWORD id)
{
    int i;
    if (id >= 1601 && id <= 14001 && (fl & FORMAT_MESSAGE_FROM_SYSTEM) && !(fl & FORMAT_MESSAGE_FROM_STRING)) for (i = 0; i < (int)(sizeof NEW103 / sizeof NEW103[0]); i++) if (NEW103[i].id == id) return NEW103[i].t;
    if (id >= 10000 && id < 11100 && (fl & FORMAT_MESSAGE_FROM_SYSTEM) && !(fl & FORMAT_MESSAGE_FROM_STRING)) for (i = 0; i < (int)(sizeof WSA103 / sizeof WSA103[0]); i++) if (WSA103[i].id == id) return WSA103[i].t;
    if ((fl & FORMAT_MESSAGE_FROM_HMODULE) && !(fl & FORMAT_MESSAGE_FROM_STRING)) for (i = 0; i < (int)(sizeof NET103 / sizeof NET103[0]); i++) if (NET103[i].id == id) return NET103[i].t;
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
        if (!r) { const char *t = hr103(fl, w); WCHAR s[300]; if (t && MultiByteToWideChar(CP_ACP, 0, t, -1, s, 290)) { lstrcatW(s, L"\r\n"); r = FormatMessageW(FL103(fl), s, 0, 0, buf, n, NULL); } }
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
        if (!r) { const char *t = hr103(fl, w); char s[300]; if (t) { lstrcpyA(s, t); lstrcatA(s, "\r\n"); r = FormatMessageA(FL103(fl), s, 0, 0, buf, n, NULL); } }
        if (!r) SetLastError(e);
    } else if (!r) {
        DWORD e = GetLastError(); const char *t = text103(fl, id); char s[300];
        if (t) { lstrcpyA(s, t); lstrcatA(s, "\r\n"); r = FormatMessageA(FL103(fl), s, 0, 0, buf, n, NULL); }
        if (!r) SetLastError(e);
    }
    return r;
}
