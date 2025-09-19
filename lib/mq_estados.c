/*
 Máquina de estados
 > Controla o fluxo da transação: monta 0200, moca um 0210 e o timeout
 > Faz a leitura do F39 na resposta pra concluir sucesso/falha
 > Salva os logs com PAN com dados omitidos
 -- simulação conforme Cenario setado
*/

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "pos.h"

// FUNÇÕES AUXILIARES ------------------------------
//
static void copiaLocaltime(time_t t, struct tm* pTM)
{
    struct tm* p = localtime(&t);
    if (NULL != p)
        *pTM = *p;
    else
        memset(pTM, 0x00, sizeof(*pTM));
}

// MSB
// Liga bit no bitmaP
static void setaBit(uint8_t* pBM, int iCampo)
{
    int iIdx = (iCampo - 1) / 8;
    int iBit = (iCampo - 1) % 8;
    pBM[iIdx] |= (uint8_t)(1U << (7 - iBit));
}
// -------------------------------------------------

// 0210 ------------------------------
// Gera uma 0210 a partir da 0200 e adiciona F39
static int montaMTI0210(const Venda* pIn, int iRC, uint8_t* pOut, int iOutTam, int* pOutLen)
{
    uint8_t aTmp[MAXMSG] = {0};
    int iLen = 0;
    int iOff;
    uint8_t* pBM;
    int iPanLen;

    int iR = montaMTI0200(pIn, aTmp, (int)sizeof(aTmp), &iLen);

    if (iR != Ok) return iR;

    // 0200 >> 0210
    aTmp[0]='0'; aTmp[1]='2'; aTmp[2]='1'; aTmp[3]='0';

    // F39 no bitmap
    pBM = aTmp + 4;
    setaBit(pBM, 39);

    // inserir F39 ---------------
    iOff = 12; // MTI+bitmap
    iPanLen = (aTmp[iOff]-'0')*10 + (aTmp[iOff+1]-'0');
    iOff += 2 + iPanLen; //F2
    iOff += 6 + 12 + 10 + 6 + 6 + 12; //F3,F4,F7,F11,F12,F37

    // 
    if (iLen + 2 > iOutTam) return ErroBuf;

    memmove(aTmp + iOff + 2, aTmp + iOff, (size_t)(iLen - iOff));
    aTmp[iOff + 0] = (uint8_t)('0' + ((iRC/10) % 10));
    aTmp[iOff + 1] = (uint8_t)('0' + (iRC % 10));
    iLen += 2;

    memcpy(pOut, aTmp, (size_t)iLen);
    *pOutLen = iLen;
    return Ok;
}
// -----------------------------------

// FSM | FLUXO VENDA -----------------
int executaVenda(const Venda* pIn, Cenario eCenario, int iTimeoutMs)
{
    uint8_t a0200[MAXMSG] = {0};
    int iN0200 = 0;
    int iR = 0;
    int iRC = 0;

    (void)iTimeoutMs;

    if (NULL == pIn) return ErroParam;

    // 0200
    iR = montaMTI0200(pIn, a0200, (int)sizeof(a0200), &iN0200);
    if (iR != Ok) return iR;

    // Timeout
    if (eCenario == Timeout)
    {
        char sPanMask[32] = {0};
        char sLinha[160] = {0};
        time_t tAgora = time(NULL);
        struct tm tmLoc;

        maskPAN(pIn->szPAN, sPanMask, (size_t)sizeof(sPanMask));
        copiaLocaltime(tAgora, &tmLoc);

        //"ts=%04d-%02d-%02d %02d:%02d:%02d; pan=%s
        snprintf(sLinha, sizeof(sLinha),
                "ts=%04d-%02d-%02d %02d:%02d:%02d; pan=%s; amount=%d; status=TIMEOUT_REVERSO",
                tmLoc.tm_year+1900, tmLoc.tm_mon+1, tmLoc.tm_mday,
                tmLoc.tm_hour, tmLoc.tm_min, tmLoc.tm_sec,
                sPanMask, pIn->iValor);

        gravaLog(sLinha, (int)strlen(sLinha));
        return ErroTimeout;
    }

    // RESPOSTA ------------------
    iRC = (eCenario == Recusar) ? 5 : 0; // 05 = recusado | 00 = aprovado
    
    uint8_t a0210[MAXMSG] = {0};
    int iN0210 = 0;
    int iCod   = -1;
    char sPanMask[32] = {0};
    char sLinha[200]  = {0};
    time_t tAgora = time(NULL);
    struct tm tmLoc;

    iR = montaMTI0210(pIn, iRC, a0210, (int)sizeof(a0210), &iN0210);
    if (iR != Ok) return iR;

    iR = extraiMTI0210(a0210, iN0210, &iCod);
    if (iR != Ok) return iR;

    maskPAN(pIn->szPAN, sPanMask, (size_t)sizeof(sPanMask));
    //tm* p = localtime(&t)
    copiaLocaltime(tAgora, &tmLoc);

    snprintf(sLinha, sizeof(sLinha),
             "ts=%04d-%02d-%02d %02d:%02d:%02d; pan=%s; amount=%d; status=%s",
             tmLoc.tm_year+1900, tmLoc.tm_mon+1, tmLoc.tm_mday,
             tmLoc.tm_hour, tmLoc.tm_min, tmLoc.tm_sec,
             sPanMask, pIn->iValor, (iCod==0) ? "APROVADO" : "RECUSADO");

    gravaLog(sLinha, (int)strlen(sLinha));

    return (iCod==0)? Ok: ErroParse;
    // ---------------------------
}
// -----------------------------------