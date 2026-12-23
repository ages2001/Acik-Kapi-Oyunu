/* RetroExtender - REXWRT.DLL: signs of the symbol fonts ("Segoe MDL2 Assets", "Segoe UI Symbol")
 * SPDX-License-Identifier: GPL-2.0
 * Windows 10's programs show a magnifying glass, an arrow or a dustbin as a character of a font that no older Windows has (and that is not
 * free). The signs here are drawn anew, as lines, on a field of 24 x 24; the numbers are those programs use.
 *   abcd..   a line through points; letters from A = 0 to Y = 24, across and down      @abcd..  a filled shape
 *   oxyr     a circle, .xyr a disc, (xyrse  an arc from angle s to e in steps of 15 degrees, clockwise, A = to the right
 * Two characters in the list may share a sign ("=E72B").
 */
#include "wrtxaml.h"
#include <math.h>

typedef struct { WORD c; const char *s; } SY;
static const SY S[] = {
    { 0xE700, "CGWG CMWM CSWS" }, { 0xE701, "(MTTTV (MTNTV (MTITV .MTB" }, { 0xE702, "GHSRMXMBSHGR" }, { 0xE706, "oMMF MBMD MVMX BMDM VMXM EEFF TTUU ETFS TFUE" },
    { 0xE70D, "CIMSWI" }, { 0xE70E, "CRMHWR" }, { 0xE70F, "DVCWDQQDUHHUDV NGRK" }, { 0xE710, "MCMW CMWM" }, { 0xE711, "DDVV DVVD" }, { 0xE712, ".EMB .MMB .UMB" },
    { 0xE713, "oMMD oMMH MBME MUMX BMEM UMXM EEGG SSUU EUGS SGUE" }, { 0xE714, "CGPGPSCSCG PKWGWSPO" }, { 0xE715, "CFWFWTCTCF CFMNWF" }, { 0xE716, "oIIE (IWIMY oRJD (RWGNY" }, { 0xE717, "FDJDKJHLKQOTQQVSUWPWFRCHFD" },
    { 0xE718, "OCWKTLOQOUDJINJMOC GPCV" }, { 0xE719, "DIUITWEWDI (MIFMY" }, { 0xE71A, "EEUEUUEUEE" }, { 0xE71B, "(HMFGS (RMFSY (RMFAG IMQM" }, { 0xE71C, "CEWEONOUKSKNCE" }, { 0xE71D, "CFFF JFWF CMFM JMWM CTFT JTWT" },
    { 0xE71E, "oJJH PPWW GJMJ JGJM" }, { 0xE71F, "oJJH PPWW GJMJ" }, { 0xE720, "JGJMLPNPPMPGNDLDJG GLGNJSPSSNSL MSMW JWPW" }, { 0xE721, "oOJI ISBX" }, { 0xE722, "CHHHJEPERHWHWTCTCH oMNE" }, { 0xE723, "RHIRGPSDVGIUDRDPQC" },
    { 0xE724, "CCWMCWGMCC GMWM" }, { 0xE72A, "CMWM NDWMNV" }, { 0xE72B, "WMCM LDCMLV" }, { 0xE72C, "(MMJCX UBUIMI" }, { 0xE72D, "KGCGCWSWSP OCWJOQ WJPJKMJR" }, { 0xE72E, "EKUKUWEWEK HKHGJDMCPDRGRK" },
    { 0xE730, "FCFX FDUDQIUNFN" }, { 0xE734, "MBPJXJQOTWMRFWIOBJJJMB" }, { 0xE735, "@MBPJXJQOTWMRFWIOBJJJMB" }, { 0xE738, "CMWM" }, { 0xE739, "CCWCWWCWCC" }, { 0xE73A, "CCWCWWCWCC GMKQSH" }, { 0xE73B, "@CCWCWWCW" }, { 0xE73C, "CCWCWWCWCC @HHRHRRHR" }, { 0xE73E, "CMJTWG" },
    { 0xE73F, "CNLNLW LNCW NCNLWL NLWC" }, { 0xE740, "OCWCWK WCOK CMCWMW CWKO" }, { 0xE74A, "MWMC DLMCVL" }, { 0xE74B, "MCMW DNMWVN" }, { 0xE74D, "DGVG JGJDPDPG FGGWSWTG KKKS OKOS" }, { 0xE74E, "CCSCWGWWCWCC GCGJQJQC GWGOSOSW" }, { 0xE74F, "CJGJMEMTGPCPCJ QJVP VJQP" },
    { 0xE750, "IFWFWSISBMIF MJSP SJMP" }, { 0xE751, "WEWOCO ILCOIR" }, { 0xE752, "MCWNRNRUHUHNCNMC" }, { 0xE753, "GSFSCRBOCLFLGHKFPGRKVLXOWRTSGS" }, { 0xE756, "CEWEWUCUCE FJJMFP KPPP" }, { 0xE765, "CGWGWTCTCG FKGK JKKK NKOK RKSK HPQP" },
    { 0xE767, "CJGJMEMTGPCPCJ (MMFWZ (MMFAD (MMJWZ (MMJAD" }, { 0xE768, "GCWMGWGC" }, { 0xE769, "HCHW RCRW" }, { 0xE76B, "RCHMRW" }, { 0xE76C, "HCRMHW" }, { 0xE76D, "DVCWDQQDUHHUDV HWWW" }, { 0xE76E, "oMMK .IJB .QJB (MMGBL" }, { 0xE771, "DVCWDQQDUHHUDV CDID CDCI" },
    { 0xE772, "CEREROCOCE CSNS SJWJWWSWSJ" }, { 0xE774, "oMMK CMWM MCHHHRMWRRRHMC" }, { 0xE777, "(MMJCX UBUIMI MIMOQO" }, { 0xE77A, "OCWKTLOQOUDJINJMOC GPCV CCWW" }, { 0xE77B, "oMHF (MXJMY" }, { 0xE77C, "ECUCUWEWEC HHRH HMRM HRNR" }, { 0xE77F, "HEDEDWPW TKTETEPE HGHCPCPGHG JKVKVWJWJK" },
    { 0xE783, "oMMK MGMN MQMR" }, { 0xE787, "CEWEWVCVCE CJWJ HCHG RCRG" }, { 0xE789, "CJCPHPVVVDHJCJ JPKWOW" }, { 0xE790, "(MMKAV WMTPPOOQPTMW .HIB .MGB .RIB .GNB" }, { 0xE792, "CCSCWGWWCWCC GCGJQJQC JWVK" }, { 0xE793, "oMMK @MCRESHTMSRRUMW" }, { 0xE799, "CFWFWTCTCF FMFQJQ TMTIPI" },
    { 0xE7A6, "(MNJJV UDUJOJ" }, { 0xE7A7, "(MNJNZ (MNJAD EDEJKJ" }, { 0xE7A8, "GBGSXS BGSGSX" }, { 0xE7AC, "KGCGCWSWSP NCWCWL WCJP" }, { 0xE7AD, "(MMJCX UBUIMI" }, { 0xE7B3, "CMHHMGRHWMRRMSHRCM oMMD" }, { 0xE7BA, "MCXWBWMC MJMQ MSMT" }, { 0xE7C3, "ECPCUHUWEWEC PCPHUH" },
    { 0xE7E6, "GUJRSDVGOUJWGU CWWW" }, { 0xE7F4, "BFXFXSBSBF HWRW" }, { 0xE7F6, "(MNKMY EMEUIUIOEO UMUUQUQOUO" }, { 0xE7FC, "HGRGWKXRVUTTQPIPFTDUBRCKHG HIHM FKJK .PKB .SMB" }, { 0xE80F, "BMMCXM EKEWKWKPOPOWUWUK" }, { 0xE81C, "(MMJCX DFDLJL MGMNRQ" }, { 0xE81D, "oMMH .MMC MBME MUMX BMEM UMXM" }, { 0xE823, "oMMK MGMNSN" },
    { 0xE838, "CTCFJFLHSHSK CTGKXKTTCT" }, { 0xE840, "@OCWKTLOQOUDJINJMOC GPCV" }, { 0xE890, "CMHHMGRHWMRRMSHRCM oMMD" }, { 0xE892, "DDDV UCHMUWUC" }, { 0xE893, "VDVV ECRMEWEC" }, { 0xE894, "FFTT FTTF" }, { 0xE895, "(MMJNW (MMJBK UDUJOJ EVEPKP" }, { 0xE896, "MCMR FKMRTK DWVW" }, { 0xE897, "IHJFMEPFQHPKMMMP MSMT" }, { 0xE898, "MSMD FKMDTK DWVW" }, { 0xE899, "oMMK .IJB .QJB (MMGBL" },
    { 0xE89A, "CDLDLVCVCD NDWDWVNVND" }, { 0xE8A3, "oJJH PPWW GJMJ JGJM" }, { 0xE8A4, "FCTCTWMQFWFC" }, { 0xE8A5, "ECPCUHUWEWEC PCPHUH HLRL HPRP HTNT" }, { 0xE8A7, "KECEWEWVCVCO WE CECUWUWE MHMP" }, { 0xE8A9, "CCKCKKCKCC OCWCWKOKOC COKOKWCWCO OOWOWWOWOO" }, { 0xE8AB, "CHWH RCWHRM WRCR HMCRHW" }, { 0xE8AC, "CHWHWRCRCH FKFO JKJO PDTD RDRV PVTV" },
    { 0xE8B1, "CGIGQSWS SOWSSW CSISQGWG SCWGSK" }, { 0xE8B2, "CEWEWUCUCE CJWJ GEGJ LELJ QEQJ" }, { 0xE8B3, "CGEI CNFQJK NHWH NOWO CTFWJQ" }, { 0xE8B5, "WMGM LGGMLS CDCV" }, { 0xE8B7, "CTCFJFLHWHWTCT CLWL" }, { 0xE8B9, "CEWEWUCUCE CRIKNPRMWR .RIB" }, { 0xE8BB, "DDVV DVVD" }, { 0xE8BD, "CEWEWRLRGWGRCRCE" }, { 0xE8C6, "oFRD oSRD GOSC ROGC" }, { 0xE8C8, "IGUGUWIWIG IRERECQCQG" }, { 0xE8C9, "MCMP .MTC" }, { 0xE8CB, "HCHW CRHWMR RWRC MHRCWH" },
    { 0xE8D2, "CWLCNCWW GOSO" }, { 0xE8D6, "IRIGUDUO (FRDAY oFRD oRPD" }, { 0xE8DB, "KCTC FWOW PCJW" }, { 0xE8DC, "GCGMIRMSQRSMSC EWUW" }, { 0xE8DD, "HCOCRERIOLHLHC HLPLTNTTPWHWHL ICIW" }, { 0xE8DE, "CTCFJFLHWHWTCT IOQO NLQONR" }, { 0xE8E1, "CKGKGVCVCK GLLKNCPDQHPKWKUVLVGU" }, { 0xE8E3, "CFWF KKWK CPWP KUWU" }, { 0xE8E4, "CFWF CKOK CPWP CUOU" }, { 0xE8E5, "CTCFJFLHSHSK CTGKXKTTCT" }, { 0xE8E9, "CVJGQV FQNQ OVTKYV QSWS" },
    { 0xE8EC, "CCMCXNNXCMCC .GGB" }, { 0xE8ED, "CMCGWG SCWGSK WMWSCS GOCSGW MJMP" }, { 0xE8EE, "CMCGWG SCWGSK WMWSCS GOCSGW" }, { 0xE8EF, "ECUCUWEWEC HFRFRJHJHF HNIN MNNN QNRN HSIS MSNS QSRS" }, { 0xE8F1, "DCDW HCHW LCLW PDUV" }, { 0xE8F2, "CDSDSOKOGSGOCOCD VJWJWVRVRY" }, { 0xE8F4, "CTCFJFLHWHWN CTNT TPTX PTXT" }, { 0xE8FA, "oKHF (KWIMY TETK QHWH" }, { 0xE8FB, "CMJTWG" }, { 0xE8FD, ".DFB JFWF .DMB JMWM .DTB JTWT" }, { 0xE8FE, "CHCCHC RCWCWH WRWWRW HWCWCR CMWM" }, { 0xE8FF, "ECUCUWEWEC oLLE PPSS" },
    { 0xE909, "oMMK CMWM MCHHHRMWRRRHMC" }, { 0xE90A, "CEWEWRLRGWGRCRCE" }, { 0xE90F, "VFRJPHTDPCLGLKCTFWOOSNWJVF" }, { 0xE910, "oIIE (IWIMY oRJD (RWGNY" }, { 0xE916, "oMNI MNMI JCPC MCME" }, { 0xE91B, "CEWEWUCUCE CRIKNPRMWR .RIB" }, { 0xE91F, ".MMI" }, { 0xE921, "CMWM" }, { 0xE922, "CCWCWWCWCC" }, { 0xE923, "CHRHRWCWCH HHHCWCWRRR" }, { 0xE930, "oMMK GMLQSI" },
    { 0xE945, "NCFNLNKWSLMLNC" }, { 0xE946, "oMMK MKMS MGMH" }, { 0xE947, "FFTT FTTF" }, { 0xE948, "MDMV DMVM" }, { 0xE949, "DMVM" }, { 0xE94A, "DMVM .MGB .MSB" }, { 0xE94B, "COFMKVPDXD" }, { 0xE94C, "SDGV oHHD oRRD" }, { 0xE94D, "HDHL DHLH NRVR SEFW" }, { 0xE94E, "DIVI DQVQ" }, { 0xE94F, "IFWFWSISBMIF MJSP SJMP" }, { 0xE968, "CEWEWOCOCE MOMV FVTV" },
    { 0xE96D, "GPMJSP" }, { 0xE96E, "GJMPSJ" }, { 0xE96F, "PGJMPS" }, { 0xE970, "JGPMJS" }, { 0xE971, "DQMHVQ" }, { 0xE972, "DHMQVH" }, { 0xE973, "QDHMQV" }, { 0xE974, "HDQMHV" }, { 0xE992, "CJGJMEMTGPCPCJ" }, { 0xE993, "CJGJMEMTGPCPCJ (MMFWZ (MMFAD" }, { 0xE994, "CJGJMEMTGPCPCJ (MMFWZ (MMFAD" }, { 0xE995, "CJGJMEMTGPCPCJ (MMFWZ (MMFAD (MMJWZ (MMJAD" },
    { 0xE9A6, "CGWGWSCSCG FKFO TKTO FMTM" }, { 0xE9CE, "oMMK JJKHMGOHPJMMMO MQMR" }, { 0xE9D2, "CCCWWW FTFOKJOMVFVTFT" }, { 0xE9D9, "CNHNKFPTSNWN" }, { 0xE9E9, "GCGW CKKK MCMW IRQR SCSW OIWI" }, { 0xE9F5, "oJKF oSSD" }, { 0xEA39, "oMMK MGMN MQMR" }, { 0xEA3A, "oMMK" }, { 0xEA3B, ".MMK" }, { 0xEA80, "(MJHKZ (MJHAC JPJTPTPP KWOW" }, { 0xEA8F, "CSFOFKHFMDRFTKTOWSCS KVOV" }, { 0xEA99, "WCNL KJPOKXBROI" },
    { 0xEB51, "MVCMCHFDJDMGPDTDWHWMMV" }, { 0xEB52, "@MVCMCHFDJDMGPDTDWHWM" }, { 0xEB9D, "CEMMCUCE MEWMMUME" }, { 0xEB9E, "WEMMWUWE MECMMUME" }, { 0xEB9F, "CEWEWUCUCE CRIKNPRMWR .RIB" }, { 0xEBE8, "HIRIRRMVHRHI JIJFMDPFPI HLCJ HPCS RLWJ RPWS" }, { 0xEC4F, "KRKETCTO oHRD oQOD" }, { 0xEC50, "CTCFJFLHWHWTCT CLWL" }, { 0xEC92, "oMMK MGMNSN" }, { 0xECA5, "CCKCKKCKCC OCWCWKOKOC COKOKWCWCO OOWOWWOWOO" },
    { 0xED1E, "CEWEWTCTCE FMKM MMTM FPPP RPTP" }, { 0xED25, "CTCFJFLHSHSK CTGKXKTTCT" }, { 0xED3C, "(MNJNZ (MNJAD EDEJKJ" }, { 0xED3D, "(MNJJV UDUJOJ" }, { 0xED5E, "BPPBXJJXBP FLIO JHMK NDQG" }, { 0xEDE1, "MSMD FKMDTK DWVW" }, { 0xEE49, "CEWEWTCTCE KMUMURKRKM" }, { 0xEE47, "CEWEWTCTCE KMUMURKRKM" },
    { 0xF006, "DCLL LCDL" }, { 0xF011, "DDIK LDFQ" },          /* (a raised x and y) */
    /* the older numbers ("Segoe UI Symbol") */
    { 0xE100, "=E892" }, { 0xE101, "=E893" }, { 0xE102, "=E768" }, { 0xE103, "=E769" }, { 0xE104, "=E70F" }, { 0xE105, "=E74E" }, { 0xE106, "=E894" }, { 0xE107, "=E74D" }, { 0xE108, "=E738" }, { 0xE109, "=E710" }, { 0xE10A, "=E711" }, { 0xE10B, "=E8FB" }, { 0xE10C, "=E712" }, { 0xE10D, "=E7A6" }, { 0xE10E, "=E7A7" }, { 0xE10F, "=E80F" }, { 0xE110, "=E74A" }, { 0xE111, "=E72A" }, { 0xE112, "=E72B" }, { 0xE113, "=E734" }, { 0xE114, "=E722" }, { 0xE115, "=E713" }, { 0xE116, "=E714" }, { 0xE117, "=E895" }, { 0xE118, "=E896" }, { 0xE119, "=E715" }, { 0xE11A, "=E721" }, { 0xE11B, "=E897" }, { 0xE11C, "=E898" }, { 0xE11D, "=E899" }, { 0xE11E, "=E89A" },
    { 0xE121, "=E823" }, { 0xE122, "=E724" }, { 0xE128, "=E774" }, { 0xE12B, "=E909" }, { 0xE130, "=E8A5" }, { 0xE132, "=E8A5" }, { 0xE133, "=E8FD" }, { 0xE134, "=E90A" }, { 0xE136, "=E77B" }, { 0xE138, "=E8A7" }, { 0xE13D, "=E77B" }, { 0xE141, "=E718" }, { 0xE142, "=E90A" }, { 0xE144, "=E765" }, { 0xE148, "=E72D" }, { 0xE149, "=E72C" }, { 0xE14A, "=E7AD" }, { 0xE14B, "=E8B1" }, { 0xE14C, "=E71D" }, { 0xE14D, "=E719" }, { 0xE14E, "=E8B3" }, { 0xE150, "=E8B5" }, { 0xE156, "=E8F1" }, { 0xE158, "=E8B9" }, { 0xE15E, "=E71E" }, { 0xE160, "=E7C3" }, { 0xE167, "=E71B" }, { 0xE16B, "=E8C6" }, { 0xE16C, "=E8C8" }, { 0xE16D, "=E77F" }, { 0xE16E, "=E723" }, { 0xE171, "=E8C9" }, { 0xE174, "=E898" }, { 0xE179, "=E8A9" },
    { 0xE185, "=E8D2" }, { 0xE188, "=E8F4" }, { 0xE189, "=E8D6" }, { 0xE18B, "=E890" }, { 0xE193, "=E8E6" }, { 0xE196, "=E8CB" }, { 0xE19F, "=E8E1" }, { 0xE1A3, "=E8A3" }, { 0xE1A4, "=E71F" }, { 0xE1A5, "=E8E5" }, { 0xE1CC, "=E8EE" }, { 0xE1CD, "=E8ED" }, { 0xE1CE, "=E734" }, { 0xE1CF, "=E735" }, { 0xE1D0, "=E8EF" }, { 0xE1D2, "=E81D" }, { 0xE1D3, "=E8F1" }, { 0xE1D6, "=E720" }, { 0xE1D8, "=E740" }, { 0xE1D9, "=E73F" }, { 0xE1DA, "=E70F" }, { 0xE1F6, "=E72E" }, { 0xE206, "=E8AC" }, { 0xE224, "=E8E9" }, { 0xE228, "=E8F4" }, { 0xE294, "=E8FE" }, { 0xE295, "=E8FF" }, { 0xE2AF, "=E700" }, { 0xE246, "=E787" }, { 0xE0E2, "=E76B" }, { 0xE0E3, "=E76C" }, { 0xE0E4, "=E70E" }, { 0xE0E5, "=E70D" }, { 0xE0A6, "=E72B" }, { 0xE0AB, "=E72A" }, { 0xE094, "=E721" }, { 0xE001, "=E73E" }, { 0xE081, "=E73E" }, { 0xE0E7, "=E73E" }, { 0xE011, "=E70D" }, { 0xE014, "=E70E" }, { 0xE015, "=E70D" }, { 0xE016, "=E76B" }, { 0xE017, "=E76C" } };
static const char *sign(WORD c) { int i, n; for (n = 0; n < 2; n++) { for (i = 0; i < (int)(sizeof S / sizeof S[0]); i++) if (S[i].c == c) break; if (i == (int)(sizeof S / sizeof S[0])) return NULL; if (S[i].s[0] != '=') return S[i].s; { const char *p = S[i].s + 1; for (c = 0; *p; p++) c = (WORD)(c * 16 + (*p <= '9' ? *p - '0' : *p - 'A' + 10)); } } return NULL; }
int sy_known(WCHAR c) { return sign(c) != NULL; }
int sy_is(WCHAR c) { return c >= 0xE000 && c <= 0xF8FF; }
void sy_draw(HDC dc, WCHAR c, int x, int y, int em)          /* in the text's colour; the field's upper left corner */
{
    const char *s = sign(c); POINT p[40]; int n, w = (em + 8) / 18; COLORREF k = GetTextColor(dc); HPEN pen, op; HBRUSH br, ob; if (w < 1) w = 1;
#define PX(a) (x + (((a) - 'A') * (em - 1) * 2 + 24) / 48)
#define PY(a) (y + (((a) - 'A') * (em - 1) * 2 + 24) / 48)
    if (!s) { char b[8]; wsprintfA(b, "%04X", c); wrt_once("a sign of the symbol font that is not drawn yet:", b); return; }
    pen = CreatePen(PS_SOLID, w, k); br = CreateSolidBrush(k); op = (HPEN)SelectObject(dc, pen); ob = (HBRUSH)SelectObject(dc, GetStockObject(NULL_BRUSH));
    while (*s) {
        if (*s == '@') { for (n = 0, s++; s[0] > ' ' && s[1] > ' ' && n < 40; s += 2, n++) { p[n].x = PX(s[0]); p[n].y = PY(s[1]); } SelectObject(dc, br); Polygon(dc, p, n); SelectObject(dc, GetStockObject(NULL_BRUSH)); }
        else if (*s == 'o' || *s == '.') { int r = (s[3] - 'A') * (em - 1), cx = x * 48 + (s[1] - 'A') * (em - 1) * 2 + 24, cy = y * 48 + (s[2] - 'A') * (em - 1) * 2 + 24, d = *s == '.' ? 1 : 1; r *= 2; if (*s == '.') SelectObject(dc, br); Ellipse(dc, (cx - r) / 48, (cy - r) / 48, (cx + r) / 48 + d, (cy + r) / 48 + d); SelectObject(dc, GetStockObject(NULL_BRUSH)); s += 4; }
        else if (*s == '(') { double r = (s[3] - 'A') * (em - 1) / 24.0, a = (s[4] - 'A') * 0.2617993878, b = (s[5] - 'A') * 0.2617993878, cx = x + (s[1] - 'A') * (em - 1) / 24.0, cy = y + (s[2] - 'A') * (em - 1) / 24.0; int i; if (b < a) b += 6.283185307; n = (int)((b - a) / 0.25) + 2; if (n > 40) n = 40; for (i = 0; i < n; i++) { double t = a + (b - a) * i / (n - 1); p[i].x = (int)floor(cx + r * cos(t) + 0.5); p[i].y = (int)floor(cy + r * sin(t) + 0.5); } Polyline(dc, p, n); s += 6; }
        else { for (n = 0; s[0] > ' ' && s[1] > ' ' && n < 40; s += 2, n++) { p[n].x = PX(s[0]); p[n].y = PY(s[1]); } Polyline(dc, p, n); if (n && w == 1) SetPixel(dc, p[n - 1].x, p[n - 1].y, k); }
        while (*s && *s != ' ') s++; while (*s == ' ') s++;
    }
    SelectObject(dc, op); SelectObject(dc, ob); DeleteObject(pen); DeleteObject(br);
}

/* ---- fonts a program brings along ("ms-appx:///Assets/Signs.ttf#Signs of mine"): registered for as long as it runs --------------- */
#define NF 16
static struct { char src[200], face[64], file[MAX_PATH], fot[MAX_PATH]; int ok, ex; } g_f[NF]; static int g_nf;
static DWORD be(const BYTE *p, int n) { DWORD v = 0; while (n-- > 0) v = v << 8 | *p++; return v; }
static int family(const BYTE *b, DWORD n, char *face)        /* the family's name in the file (Windows, English if there is one) */
{
    DWORD t, i, nt, at, c, o; int best = 0; if (n < 12) return 0; nt = be(b + 4, 2);
    for (t = 0; t < nt; t++) { const BYTE *e = b + 12 + t * 16; if (12 + (t + 1) * 16 > n) return 0; if (memcmp(e, "name", 4)) continue; at = be(e + 8, 4); if (at > n || at + 6 > n) return 0; c = be(b + at + 2, 2); o = at + be(b + at + 4, 2);
        for (i = 0; i < c && at + 6 + (i + 1) * 12 <= n; i++) { const BYTE *r = b + at + 6 + i * 12; DWORD L, q, k; int g; if (be(r, 2) != 3 || be(r + 6, 2) != 1) continue; g = be(r + 4, 2) == 0x409 ? 2 : 1; if (g <= best) continue; L = be(r + 8, 2) / 2; q = o + be(r + 10, 2); if (L > 62) L = 62; if (q + L * 2 > n) continue; for (k = 0; k < L; k++) face[k] = (char)b[q + k * 2 + 1]; face[L] = 0; best = g; }
        break; }
    return best;
}
int sy_font(HS src, char *face)                              /* 0: none of these; else its number, and the name GDI knows it by (64) */
{
    char s[200], u[260], p[MAX_PATH], tmp[MAX_PATH]; char *d; int i; HS h, f; WO *w; HANDLE x; DWORD n, k; BYTE *b; typedef int (WINAPI *EX)(LPCSTR, DWORD, void *); EX ex; if (!src) return 0; hs_to_a(src, s, sizeof s); if (!strstr(s, ".ttf") && !strstr(s, ".TTF") && !strstr(s, ".otf") && !strstr(s, ".OTF")) return 0;
    for (i = 0; i < g_nf; i++) if (!strcmp(g_f[i].src, s)) { lstrcpyA(face, g_f[i].face); return g_f[i].ok ? i + 1 : 0; } if (g_nf >= NF) return 0; i = g_nf++; lstrcpyA(g_f[i].src, s); g_f[i].ok = 0;
    if ((d = strchr(s, '#')) != NULL) *d++ = 0; if (strstr(s, "://")) lstrcpyA(u, s); else wsprintfA(u, "ms-appx:///%s", s[0] == '/' ? s + 1 : s); h = hs_a(u); w = wrt_uri(h); hs_del(h); f = w ? wrt_uri_file(wo_def(w)) : NULL; wo_rel(w); if (!f) { wrt_once("a font of the program's own is not found:", u); return 0; } hs_to_a(f, p, sizeof p); hs_del(f);
    x = wrt_open(p); if (x == INVALID_HANDLE_VALUE) { wrt_once("a font of the program's own is not found:", p); return 0; } n = GetFileSize(x, NULL); b = n && n < 0x4000000UL ? (BYTE *)wrt_alloc(n) : NULL; if (!b || !ReadFile(x, b, n, &k, NULL) || k != n) n = 0; CloseHandle(x);
    if (n && !family(b, n, g_f[i].face)) wrt_ncpy(g_f[i].face, d ? d : "", 64); GetTempPathA(MAX_PATH - 20, tmp); wsprintfA(g_f[i].file, "%sRXF%lX%d.TTF", tmp, GetCurrentProcessId() & 0xFFFF, i);
    if (n && (x = CreateFileA(g_f[i].file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)) != INVALID_HANDLE_VALUE) {
        WriteFile(x, b, n, &k, NULL); CloseHandle(x); ex = (EX)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "AddFontResourceExA");
        if (ex && ex(g_f[i].file, 0x10, NULL) > 0) g_f[i].ok = g_f[i].ex = 1; else if (AddFontResourceA(g_f[i].file) > 0) g_f[i].ok = 1;
        else { char nm[24]; wsprintfA(nm, "RXF%lX%d.TTF", GetCurrentProcessId() & 0xFFFF, i); lstrcpyA(g_f[i].fot, g_f[i].file); lstrcpyA(g_f[i].fot + lstrlenA(g_f[i].fot) - 3, "FOT"); if (tmp[0]) tmp[lstrlenA(tmp) - 1] = 0; if (CreateScalableFontResourceA(0, g_f[i].fot, nm, tmp) && AddFontResourceA(g_f[i].fot) > 0) g_f[i].ok = 1; }          /* (NT 3.x wants a .FOT beside it) */
    }
    wrt_free(b); wrt_log("font %s: \"%s\" %s", u, g_f[i].face, g_f[i].ok ? "" : "CANNOT BE USED"); lstrcpyA(face, g_f[i].face); return g_f[i].ok ? i + 1 : 0;
}
void sy_end(void)
{ int i; typedef BOOL (WINAPI *RX)(LPCSTR, DWORD, void *); RX rx = (RX)GetProcAddress(GetModuleHandleA("GDI32.DLL"), "RemoveFontResourceExA"); for (i = 0; i < g_nf; i++) if (g_f[i].file[0]) { if (g_f[i].ex && rx) rx(g_f[i].file, 0x10, NULL); else if (g_f[i].ok) RemoveFontResourceA(g_f[i].fot[0] ? g_f[i].fot : g_f[i].file); if (g_f[i].fot[0]) DeleteFileA(g_f[i].fot); DeleteFileA(g_f[i].file); } g_nf = 0; }
