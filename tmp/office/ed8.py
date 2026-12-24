import subprocess
p='/home/claude/out/office/STATUS.md'
s=open(p,encoding='utf-8').read()
now=subprocess.run(['date','+%Y-%m-%d %H:%M'],capture_output=True,text=True).stdout.strip()
a=s.index("Updated:"); b=s.index("## Where Office 2007 stands"); s=s[:a]+"Updated: "+now+"\n\n"+s[b:]
s=s.replace("* 09:50: Setup started again with that fix, over the half-installed state, as a user would: key page and key fine, it is RUNNING NOW.","* 09:50: Setup started again with that fix, over the half-installed state, as a user would: key page, key and licence fine, Install Now clicked at 10:02. It is INSTALLING NOW (about 4 minutes a package, 18 packages, the last one is the big one).")
i=s.index("* After Office: Java 8"); j=s.index("\n",i)
s=s[:i]+"* My list now: Office 2007 (setup, all programs, SP3), Acrobat Reader DC, Virtual PC 2007, IE 11, then the newest official non-UWP Office. Java and Minecraft / MultiMC went to the worker `java` (10:10)."+s[j:]
# Java / Minecraft sections: handed over
i=s.index("## 2. Java - prepared"); j=s.index("## 3. OpenGL")
s=s[:i]+"## 2. Java - handed over to the worker `java`\n* What I had is in /tmp/office/java (Zulu 8 MSI, JRE/JDK zips 8, 11, 17 for x86, test programs Con.java, Win.java, JTEST.JAR); on my VM's D: also ZULU8.MSI, J8, J11, J17, JT.\n"+s[j:]
i=s.index("## 4. Minecraft / MultiMC"); j=s.index("## Also done, not run on NT 3.1 yet")
s=s[:i]+"## 4. Minecraft / MultiMC - handed over to the worker `java`\n* My findings: MultiMC's imports are all covered; LWJGL 2 cube demo is in /tmp/office/lwjgl/run (`java -Djava.library.path=. -cp LWJGL.JAR;CUBE.JAR Cube 400 300`); the PC Gamer Demo's setup is Inno Setup 5.3.10, its Launch4j starter looks for the JavaSoft registry keys, ic.py finds nothing missing. The user's own \"Minecraft 1.8.exe\" (TeamExtreme) was only looked at, is not started and stays unused. While I looked, its setup opened its web page in this machine's browser for half a minute.\n"+s[j:]
open(p,'w',encoding='utf-8').write(s)
