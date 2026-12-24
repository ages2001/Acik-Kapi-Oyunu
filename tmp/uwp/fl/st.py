from fontTools.ttLib import TTFont
for f in ('/home/claude/wt/uwp/runtime/fonts/REXUI.TTF','/home/claude/wt/uwp/runtime/fonts/REXUISB.TTF','/home/claude/wt/uwp/runtime/fonts/REXUIB.TTF','/tmp/uwp/seg/SEGOEUI.TTF','/tmp/uwp/seg/SEGUISB.TTF','/tmp/uwp/seg/SEGOEUIB.TTF'):
    t=TTFont(f); g=t['glyf']; c=t.getBestCmap(); u=t['head'].unitsPerEm; print(f[-12:],u,[(ch,round((g[c[ord(ch)]].xMax-g[c[ord(ch)]].xMin)/u*46,2)) for ch in 'lI'])
