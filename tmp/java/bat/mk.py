import os
d='/tmp/java/bat/'
def w(n,t): open(d+n,'w',newline='').write(t.replace('\n','\r\n'))
R='C:\\REXAPPS\\REX\\REXLDR.COM D:\\%1\\BIN\\JAVA.EXE'
w('JC.BAT','''@echo off
rem JC.BAT FOLDER : the console tests with the Java in D:\\FOLDER
d:
cd \\JT
R -version > D:\\JT\\%1V.TXT 2>&1
type D:\\JT\\%1V.TXT
R -cp D:\\JT\\JT.JAR JCON1 D:\\JT\\%1C1.TXT
R -cp D:\\JT\\JT.JAR JCON2 D:\\JT\\%1C2.TXT
R -cp D:\\JT\\JT.JAR JCON3 D:\\JT\\%1C3.TXT
echo end > D:\\JT\\%1E.TXT
'''.replace('\nR ','\n'+R+' '))
w('JW1.BAT','''@echo off
d:
cd \\JT
R -cp D:\\JT\\JT.JAR JWIN1 > D:\\JT\\%1W1.TXT 2>&1
'''.replace('\nR ','\n'+R+' '))
w('JW2.BAT','''@echo off
rem JW2.BAT FOLDER LOOK [TAB]
d:
cd \\JT
R -cp D:\\JT\\JT.JAR JWIN2 %2 %3 > D:\\JT\\%1W2.TXT 2>&1
'''.replace('\nR ','\n'+R+' '))
w('MC3.BAT','''d:
cd \\MC1165
set JAVA=C:\\REXAPPS\\REX\\REXLDR.COM D:\\J8\\BIN\\JAVA.EXE
set OPT=-Xmx384m -Xms128m
MCDEMO.BAT --width 640 --height 400 > D:\\JT\\MC3.TXT 2>&1
''')
