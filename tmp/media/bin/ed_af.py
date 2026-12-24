def load(n):
    global s, f
    f = "/tmp/media/af/b/" + n; s = open(f).read()
def save(): open(f, "w").write(s)
def sub(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:140]); s = s.replace(a, b)
load("api.c")
sub('''static BOOL AVIFILE_GetFileHandlerByExtension(LPCWSTR szFile, LPCLSID lpclsid)
{
''', '''/* RetroExtender: the classes of this DLL are made without the registry; others (a program's own file
 * handler) are found there */
static HRESULT AVIFILE_CreateInstance(REFCLSID clsid, REFIID iid, void **out)
{
  IClassFactory *factory;
  HRESULT hr;

  if (SUCCEEDED(DllGetClassObject(clsid, &IID_IClassFactory, (void **)&factory))) {
    hr = IClassFactory_CreateInstance(factory, NULL, iid, out);
    IClassFactory_Release(factory);
    return hr;
  }
  return CoCreateInstance(clsid, NULL, CLSCTX_INPROC, iid, out);
}

static BOOL AVIFILE_GetFileHandlerByExtension(LPCWSTR szFile, LPCLSID lpclsid)
{
''')
sub('''  wsprintfA(szRegKey, "AVIFile\\\\Extensions\\\\%.3ls", szExt);
  if (RegQueryValueA(HKEY_CLASSES_ROOT, szRegKey, szValue, &len) != ERROR_SUCCESS)
    return FALSE;
''', '''  if (WideCharToMultiByte(CP_ACP, 0, szExt, -1, szName, sizeof(szName), NULL, NULL) <= 0)
    return FALSE;
  wsprintfA(szRegKey, "AVIFile\\\\Extensions\\\\%.3s", szName);
  if (RegQueryValueA(HKEY_CLASSES_ROOT, szRegKey, szValue, &len) != ERROR_SUCCESS) {
    /* (not registered: what the registration would say) */
    if (lstrcmpiA(szName, "wav") && lstrcmpiA(szName, "au"))
      return FALSE;
    *lpclsid = CLSID_WAVFile;
    return TRUE;
  }
''')
sub('''  CHAR   szRegKey[25];
  CHAR   szValue[100];
  LPWSTR szExt = wcsrchr(szFile, '.');
''', '''  CHAR   szRegKey[25];
  CHAR   szValue[100];
  CHAR   szName[MAX_PATH];
  LPWSTR szExt = wcsrchr(szFile, '.');
''')
sub("  hr = CoCreateInstance(&clsidHandler, NULL, CLSCTX_INPROC, &IID_IAVIFile, (LPVOID*)ppfile);\n", "  hr = AVIFILE_CreateInstance(&clsidHandler, &IID_IAVIFile, (LPVOID*)ppfile);\n")
sub("  hr = CoCreateInstance(pclsidHandler, NULL, CLSCTX_INPROC, &IID_IAVIStream, (LPVOID*)ppavi);\n", "  hr = AVIFILE_CreateInstance(pclsidHandler, &IID_IAVIStream, (LPVOID*)ppavi);\n")
sub("  hr = CoCreateInstance(&clsidHandler, NULL, CLSCTX_INPROC, &IID_IAVIStream, (LPVOID*)ppsCompressed);\n", "  hr = AVIFILE_CreateInstance(&clsidHandler, &IID_IAVIStream, (LPVOID*)ppsCompressed);\n")
sub('''    if (RegQueryValueA(HKEY_CLASSES_ROOT, szRegKey, szValue, &size) != ERROR_SUCCESS)
      return AVIERR_UNSUPPORTED;
    if (AVIFILE_CLSIDFromString(szValue, &clsidHandler) != S_OK)
      return AVIERR_UNSUPPORTED;
''', '''    if (RegQueryValueA(HKEY_CLASSES_ROOT, szRegKey, szValue, &size) != ERROR_SUCCESS) {
      if (asiw.fccType == streamtypeVIDEO)
        clsidHandler = CLSID_ICMStream;
      else if (asiw.fccType == streamtypeAUDIO)
        clsidHandler = CLSID_ACMStream;
      else
        return AVIERR_UNSUPPORTED;
    } else if (AVIFILE_CLSIDFromString(szValue, &clsidHandler) != S_OK)
      return AVIERR_UNSUPPORTED;
''')
sub('''  /* need to free ole32.dll if we are the last exit call */
  /* OleUninitialize() */
  FIXME("(): stub!\\n");
''', '''  /* (the program may still hold objects: OLE stays) */
  TRACE("()\\n");
''')
save()
