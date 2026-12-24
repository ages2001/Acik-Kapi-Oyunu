from ttfautohint import ttfautohint
from fontTools.ttLib import TTFont
import io
src=open('/home/claude/dl/selawik/rel/selawk.ttf','rb').read()
out=ttfautohint(in_buffer=src, hinting_range_min=8, hinting_range_max=50, hinting_limit=100, gray_stem_width_mode=1, gdi_cleartype_stem_width_mode=1, dw_cleartype_stem_width_mode=1, increase_x_height=0, windows_compatibility=True, symbol=False, no_info=True)
t=TTFont(io.BytesIO(out))
for r in t['name'].names:
    s=r.toUnicode()
    if 'Selawik' in s and r.nameID in (1,3,4,6,16): r.string=s.replace('Selawik','RexUI')
t['gasp'].gaspRange={0xFFFF:3} if 'gasp' in t else None
t.save('/tmp/net4/w/REXUI.TTF'); print(len(out))
