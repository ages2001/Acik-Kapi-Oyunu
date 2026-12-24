p='/home/claude/wt/uwp/src/dx/dxfmt.c'; s=open(p,newline='').read(); nl='\r\n' if '\r\n' in s else '\n'; s=s.replace('\r\n','\n')
s=s.replace("""    /* more than 8 bits a channel: read and written by sm/smcore.c (rx_wide) */""","""    { RXF_4CC('R', 'X', 'R', '8'), 8, 0, 8, 8, 8, 0, 0, 0, 0 }, { RXF_4CC('R', 'X', 'G', '8'), 16, 0, 8, 8, 8, 0, 0, 8, 0 },             /* Direct3D 10's R8 and R8G8 (dx11.h): what is not there reads 0 */
    /* more than 8 bits a channel: read and written by sm/smcore.c (rx_wide) */""")
s=s.replace("""    case RXF_A8: for (i = 0; i < n; i++) d[i] = (DWORD)s[i] << 24; break;
""","""    case RXF_A8: for (i = 0; i < n; i++) d[i] = (DWORD)s[i] << 24; break;
    case RXF_4CC('R', 'X', 'R', '8'): for (i = 0; i < n; i++) d[i] = 0xFF000000UL | (DWORD)s[i] << 16; break;
    case RXF_4CC('R', 'X', 'G', '8'): for (i = 0; i < n; i++) d[i] = 0xFF000000UL | (DWORD)s[2 * i] << 16 | (DWORD)s[2 * i + 1] << 8; break;
""")
s=s.replace("""    case RXF_A8: for (i = 0; i < n; i++) d[i] = (BYTE)(s[i] >> 24); break;
""","""    case RXF_A8: for (i = 0; i < n; i++) d[i] = (BYTE)(s[i] >> 24); break;
    case RXF_4CC('R', 'X', 'R', '8'): for (i = 0; i < n; i++) d[i] = (BYTE)(s[i] >> 16); break;
    case RXF_4CC('R', 'X', 'G', '8'): for (i = 0; i < n; i++) { d[2 * i] = (BYTE)(s[i] >> 16); d[2 * i + 1] = (BYTE)(s[i] >> 8); } break;
""")
open(p,'w',newline='').write(s.replace('\n',nl))
