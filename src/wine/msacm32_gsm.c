/*
 * msacm32_gsm.c - GSM 6.10 inside MSACM32.DLL (Wine's MSGSM32.ACM)
 * by the Retro Driver Consortium (initial development: ages2001)
 */
#define NDEBUG
#define GSM_DriverProc rxa_wine_gsm
#include "msgsm32.acm/msgsm32.c"
#undef GSM_DriverProc

LRESULT CALLBACK GSM_DriverProc(DWORD_PTR id, HDRVR drv, UINT msg, LPARAM a, LPARAM b)
{
    /* what is suggested is written into the caller's structure: its size counts, not what is in it (Wine's driver looks at
     * cbSize there, which is 0 in a structure that was only cleared) */
    ACMDRVFORMATSUGGEST *s = (ACMDRVFORMATSUGGEST *)a;
    if (msg == ACMDM_FORMAT_SUGGEST && s->cbwfxDst >= sizeof(GSM610WAVEFORMAT) && (!(s->fdwSuggest & ACM_FORMATSUGGESTF_WFORMATTAG) || s->pwfxDst->wFormatTag == WAVE_FORMAT_GSM610)) s->pwfxDst->cbSize = sizeof(WORD);
    return rxa_wine_gsm(id, drv, msg, a, b);
}
