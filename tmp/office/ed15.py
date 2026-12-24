import subprocess,re
p='/home/claude/out/office/STATUS.md'; s=open(p,encoding='utf-8').read()
now=subprocess.run(['date','+%Y-%m-%d %H:%M'],capture_output=True,text=True).stdout.strip()
s=re.sub(r'Updated: .*','Updated: '+now,s,count=1)
a=s.index("* 09:50: Setup started again"); b=s.index("* NOT done yet: the remaining packages",a)
s=s[:a]+"""* 09:50 and 10:12: two more starts, each stopped by something that was not Setup's fault: the 2 GB C: had no 1573 MB free any more (C: is a 4 GB volume now, NT 3.1 starts from it and works with it), then its helper OSE was not ready in time because every runtime DLL was renewed after a REX update.
* **10:31: running since then, without an error so far.** It goes through all 18 packages again, over the half-installed state (6 to 7 minutes each on the crowded machine). At 11:04 it was at the third (ExcelMUI). Picture 09.
"""+s[b:]
i=s.index("## Also done, not run on NT 3.1 yet")
s=s[:i]+"""## Also done while Setup runs, not run on NT 3.1 yet
* 1258a68 DLLs of resources only load on NT 3.1 (this one is proven there), cf90b6f what every file of Office 2007 imports is answered now (batch 171, nine more DLLs), 5ce7b3d DIB sections compared 16 bytes at a time, 4abe552 RichEdit from Wine 11 with margins and plain text (Office's error reporter lost its bold and its second line).
"""+s[i+len("## Also done, not run on NT 3.1 yet\n"):]
open(p,'w',encoding='utf-8').write(s)
