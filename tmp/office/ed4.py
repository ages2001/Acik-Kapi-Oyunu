p='/home/claude/wt/office/docs/NT31-NOTES.md'
s=open(p,encoding='utf-8').read()
old="and the loader refuses images marked for a newer Windows and 64-bit ones (error 193)."
assert old in s
s=s.replace(old,"and the loader refuses 64-bit ones and every program (no relocation table, and its address is taken: error 193).")
i=s.index("| No `CP_THREAD_ACP` (3, Windows 2000)")
new="""| No code page 20127 (US-ASCII). The C runtime of Visual C++ 6 and later sets up the "C" locale with it. | The Wine-built `MSVCRT.DLL` does those conversions itself (`src/wine/msvcrt.patch`). |
| `RtlUnwind` returns with EBX, ESI and EDI set to zero. Compilers from Visual C++ 7 on keep values in them across the call. | The same patch: the runtime saves and restores them around it. |
| No `EnumSystemLocales` (NT 3.5); `GetTimeFormatW` and `GetDateFormatW` stop at the first quoted text of a picture (`HH'h'mm` gives `12`). | `shimapi2`, `9`, `11`, `19` list every locale the system has data for; `shimapi166.c` handles quoted text. |
| `GetFileType` on a pipe waits while another thread reads from it. | Not repaired; one of Wine's own `msvcrt` tests waits for itself there. |
"""
s=s[:i]+new+s[i:]
open(p,'w',encoding='utf-8').write(s)
