import re
P='/home/claude/wt/office/'
d=open('/tmp/office/rich.diff').read()
d=re.sub(r'^diff -u -r .*\n','',d,flags=re.M); d=re.sub(r'^(---|\+\+\+) (\S+)\t.*$',r'\1 \2',d,flags=re.M)
head='''riched20.patch - changes of RetroExtender (ages2001) to Wine 11.0's dlls/riched20, LGPL 2.1 or later

* editor.c: WM_SETFONT is no step to undo: EM_SETTEXTMODE failed after it.
* txthost.c: EM_SETMARGINS.  A program that measures its text itself makes the control exactly as wide.
* richole.c: the type library of the Text Object Model comes from the DLL when nobody registered it.

'''
open(P+'src/wine/riched20.patch','w').write(head+d)
p=P+'tools/mkwine.sh'; s=open(p).read()
s=s.replace("#   tools/mkwine.sh MODULE...            (gdiplus, msvcrt)","#   tools/mkwine.sh MODULE...            (gdiplus, msvcrt, riched20)")
a='''    for s in $(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_/]*\\.\\(c\\|rc\\)\\b'); do
'''
assert a in s
s=s.replace(a,'''    # a type library of its own: header for the sources, the library as a resource
    for s in $(sed -n '/^SOURCES/,$p' "$P/Makefile.in" | grep -o '[A-Za-z0-9_/]*\\.idl\\b'); do
        n="$(basename "$s" .idl)"
        "$T-widl" -h -I "$W/include" -I "$GEN" -o "$P/$n.h" "$P/$s"
        grep -q "makedep .*typelib" "$P/$s" || continue
        "$T-widl" -t -I "$W/include" -I "$GEN" -L "$HERE/runtime/rosrt" -o "$P/$n.tlb" "$P/$s"
        echo "1 TYPELIB $n.tlb" > "$P/$n.tlb.rc"
        (cd "$P" && "$T-windres" -O coff -o "$O/$n.res.o" "$n.tlb.rc"); OBJS="$OBJS $O/$n.res.o"
    done
'''+a)
open(p,'w').write(s)
