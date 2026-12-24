import subprocess,re
p='/home/claude/out/office/STATUS.md'; s=open(p,encoding='utf-8').read()
now=subprocess.run(['date','+%Y-%m-%d %H:%M'],capture_output=True,text=True).stdout.strip()
s=re.sub(r'Updated: .*','Updated: '+now,s,count=1)
a=s.index("* **10:31 to 11:25: 8 of 18 packages went in**"); b=s.index("* NOT done yet: the remaining packages",a)
s=s[:a]+"""* **10:31 to 11:25: 8 of 18 packages went in** (OfficeMUI, OfficeMUISet, ExcelMUI, OutlookMUI, PowerPointMUI, GrooveMUI, GrooveMUISet, InfoPathMUI), the ninth, Proof.es, failed: Windows Installer could not register a type library, because RetroExtender opened that DLL by its long name, which NT 3.1's FAT does not know. Setup rolled everything back properly, without a crash. Fixed (6e9dcca), checked on NT 3.1 (DATATEST 15 of 15).
* 11:52: the next start gave up at once: the rolled-back setup had left its service "ose", and NT 3.1 cannot start a service registered with a long path. Fixed for all programs that install services (aa54682: prepared, 8.3 path; also ChangeServiceConfig, which took NT 3.1's service controller down). SVCTEST 17 of 17 on NT 3.1.
* **12:22: RUNNING NOW** with both fixes; it got past the leftover service by itself. Pictures 09 (progress page) and 10 (Office's error reporter, complete with its bold first line since RichEdit comes from Wine 11).
"""+s[b:]
i=s.index("## Also done while Setup runs, not run on NT 3.1 yet"); j=s.index("\n## ",i+5) if "\n## " in s[i+5:] else len(s)
seg=s[i:j]
seg=seg.replace("## Also done while Setup runs, not run on NT 3.1 yet","## Also done while Setup runs")
seg=re.sub(r"\* 1258a68 DLLs of resources only.*\n","* Proven on NT 3.1: 1258a68 DLLs of resources only (RESDLL 10 of 10), cf90b6f batch 171, what every file of Office 2007 imports (SHIM171 54 of 54), 5942fe0 RichEdit from Wine 11, 5ce7b3d DIB sections compared 16 bytes at a time (no wrong pixel; the gain not measured).\n* Built, not run on NT 3.1 yet: GetFontData remembers which OpenType tables a font lacks. Uniscribe asked CSRSS for them at every piece of text; typing into a RichEdit field took minutes on the busy machine.\n",seg)
s=s[:i]+seg+s[j:]
open(p,'w',encoding='utf-8').write(s)
