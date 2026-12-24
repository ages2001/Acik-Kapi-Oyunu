def load(n):
    global s, f
    f = "/tmp/media/ac/b/" + n; s = open(f).read()
def save(): open(f, "w").write(s)
def sub(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:140]); s = s.replace(a, b)
load("internal.c")
sub('''    padid->pACMDriverList = NULL;
    
    if (pLocalDriver) {
''', '''    padid->pACMDriverList = NULL;
    
    /* RetroExtender: a codec of this DLL has a name; it comes after the installed ones */
    if (pLocalDriver && !pszFileName) {
''')
sub('''    if ((!padid->pszDriverAlias || !MSACM_ReadCache(padid)) && !MSACM_FillCache(padid)) {
''', '''    if ((pLocalDriver || !padid->pszDriverAlias || !MSACM_ReadCache(padid)) && !MSACM_FillCache(padid)) {
''')
sub('''    if (pLocalDriver) padid->fdwSupport |= ACMDRIVERDETAILS_SUPPORTF_LOCAL;
    return padid;
}
''', '''    if (pLocalDriver && !pszFileName) padid->fdwSupport |= ACMDRIVERDETAILS_SUPPORTF_LOCAL;
    return padid;
}

/* RetroExtender: msacm32_media.c */
DRIVERPROC rxa_codec(int n, const WCHAR **alias);

static void MSACM_RegisterOwnDrivers(void)
{
    PWINE_ACMDRIVERID padid;
    const WCHAR *alias;
    DRIVERPROC proc;
    int i;

    for (i = 0; (proc = rxa_codec(i, &alias)); ++i)
    {
        /* (the system has this one: it is in the list) */
        for (padid = MSACM_pFirstACMDriverID; padid; padid = padid->pNextACMDriverID)
            if (padid->pszDriverAlias && !wcsicmp(padid->pszDriverAlias, alias))
                break;
        if (!padid)
            MSACM_RegisterDriver(alias, L"msacm32.dll", MSACM_RegisterLocalDriver(MSACM_hInstance32, proc));
    }
}
''')
sub('''    MSACM_ReorderDriversByPriority();
    MSACM_RegisterDriver(L"msacm32.dll", L"msacm32.dll", 0);
}
''', '''    MSACM_RegisterOwnDrivers();
    MSACM_ReorderDriversByPriority();
}
''')
# RegEnumValue: the lengths were those of the value before
sub('''		    &type, (BYTE*)buf, &bufLen) == ERROR_SUCCESS){
	    if (!wcsnicmp(valname, msacmW, ARRAY_SIZE(msacmW)))
		MSACM_RegisterDriver(valname, buf, 0);
	    ++i;
	}
''', '''		    &type, (BYTE*)buf, &bufLen) == ERROR_SUCCESS){
	    if (!wcsnicmp(valname, msacmW, ARRAY_SIZE(msacmW)))
		MSACM_RegisterDriver(valname, buf, 0);
	    ++i;
	    cnt = ARRAY_SIZE(valname);
	    bufLen = sizeof(buf);
	}
''')
save()
load("format.c")
sub('''            hdrvr = OpenDriver(padid->pszFileName,0,0);
            SendDriverMessage(hdrvr,ACMDM_FORMAT_SUGGEST,(LPARAM)&adfs,(fdwEnum & 0x000000FFL));
''', '''            /* (RetroExtender: the driver is open; Wine 11.0 opens it once more by its file and leaves it open) */
            MSACM_Message(had, ACMDM_FORMAT_SUGGEST, (LPARAM)&adfs, (fdwEnum & 0x000000FFL));
''')
sub("        HDRVR hdrvr;\n        ACMDRVFORMATSUGGEST adfs;\n", "        ACMDRVFORMATSUGGEST adfs;\n")
save()
