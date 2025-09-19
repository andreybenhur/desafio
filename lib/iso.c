/*
 ISO 8583
 > Monta MTI0200 em ASCII com bitmap e os campos pedidos (F2, F3, F4, F7, F11, F12, F37, F41, F49, F128)
 > Tmbm interpreta o MTI0210 e extrai o F39
 > Faz a validação do PAN pelo algoritmo Luhn (checkPAN)
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <stdlib.h>
#include "pos.h"

// FUNÇÕES AUXILIARES ------------------------------
static void setaBit(uint8_t* pBM, int iCampo); 
static int  temBit(const uint8_t* pBM, int iCampo);
static int  copiaBytes(uint8_t* pOut, int* piOff, int iMax, const void* pSrc, int iLen);
static int  stringASCII(uint8_t* pOut, int* piOff, int iMax, const char* s);
static int  escreveCampoFixo(uint8_t* pOut, int* piOff, int iMax, const char* s, int iLargura, char cPad);
static int  escreveZeros(uint8_t* pOut, int* piOff, int iMax, long long iValor, int iLargura);
static int  escreveLLVAR(uint8_t* pOut, int* piOff, int iMax, const char* sDigitos);
static void copiaLocaltime(time_t t, struct tm* pTM);
// -------------------------------------------------


// LUHN --------------------------------------------
int checkPAN(const char* szPAN)
{
    int iSoma = 0;
    int iAlterna = 0;
    int iDigitos = 0;
    int i;

    if (NULL == szPAN) return 0;

    for (i = (int)strlen(szPAN) - 1; i >= 0; --i)
    {
        char c = szPAN[i];
        int  iN;

        if (c == ' ') continue;
        if (!isdigit((unsigned char)c)) return 0;

        iN = c - '0';
        if (iAlterna) //
        {
            iN *= 2;
            if (iN > 9) iN -= 9;
        }

        iSoma += iN;
        iAlterna = !iAlterna;
        iDigitos++;
    }

    return (iDigitos >= 12) && ((iSoma % 10) == 0);
}
// -------------------------------------------------

// ISO 8583 ----------------------------------------
// montaF7F12 -- F7 (MMDDhhmmss) e F12 (hhmmss)
static void montaF7F12(char sF7[11], char sF12[7])
{
    time_t tAgora = time(NULL);
    struct tm tmLoc;

    copiaLocaltime(tAgora, &tmLoc);

    snprintf(sF7,  11, "%02d%02d%02d%02d%02d",
            tmLoc.tm_mon + 1, tmLoc.tm_mday, tmLoc.tm_hour, tmLoc.tm_min, tmLoc.tm_sec);

    snprintf(sF12, 7,  "%02d%02d%02d",
            tmLoc.tm_hour, tmLoc.tm_min, tmLoc.tm_sec);
}

// gera um RRN de 12 caractres
static void montaRRN(char sRRN[13])
{
    time_t tAgora = time(NULL);
    struct tm tmLoc;
    long iSec;

    copiaLocaltime(tAgora, &tmLoc);

    iSec = (long)(tAgora % 1000000L);
    
    snprintf(sRRN, 13, "%02d%02d%02d%06ld",
            tmLoc.tm_mon + 1, tmLoc.tm_mday, tmLoc.tm_hour, iSec);
}

int montaMTI0200(const Venda* pIn, uint8_t* pOut, int iOutTam, int* pOutLen)
{
    int      iOff = 0;
    uint8_t  aBM[8]   = {0};
    char     sF7[11]  = {0};
    char     sF12[7]  = {0};
    char     sRRN[13] = {0};
    char     sSTAN[7] = {0};
    char     sTID[9]  = {0};
    size_t   n;

    // validações
    if (NULL == pIn || NULL == pOut || NULL == pOutLen) return ErroParam;
    if (iOutTam < 20 || pIn->iValor < 0) return ErroParam;
    if (!checkPAN(pIn->szPAN)) return ErroParam;
    //for (i = strlen(szPAN) - 1; i >= 0; --i)

    // MTI0200
    if (!stringASCII(pOut, &iOff, iOutTam, "0200")) return ErroBuf;

    // Bitmap padrão
    setaBit(aBM,  2);  // LLVAR
    setaBit(aBM,  3);  // processing code
    setaBit(aBM,  4);  // amount
    setaBit(aBM,  7);  // dt
    setaBit(aBM, 11);  // STAN
    setaBit(aBM, 12);  // localtime
    setaBit(aBM, 37);  // RRN
    setaBit(aBM, 41);  // TID
    setaBit(aBM, 49);  // currency
    setaBit(aBM,128);  // MAC

    //memcpy(pOut + *piOff, 
    if (!copiaBytes(pOut, &iOff, iOutTam, aBM, 8)) return ErroBuf;

    montaF7F12(sF7, sF12);
    montaRRN(sRRN);

    // F2 (LLVAR)
    if (!escreveLLVAR(pOut, &iOff, iOutTam, pIn->szPAN)) return ErroBuf;
    // F3
    if (!escreveCampoFixo(pOut, &iOff, iOutTam, "000000", 6, '0')) return ErroBuf;
    // F4
    if (!escreveZeros(pOut, &iOff, iOutTam, (long long)pIn->iValor, 12)) return ErroBuf;
    // F7
    if (!escreveCampoFixo(pOut, &iOff, iOutTam, sF7, 10, '0')) return ErroBuf;

    // F11
    if (pIn->szSTAN[0] != '\0')
    {
        snprintf(sSTAN, sizeof(sSTAN), "%06d", atoi(pIn->szSTAN));
    }
    else
    {
        snprintf(sSTAN, sizeof(sSTAN), "%s", "000001");
    }

    if (!escreveCampoFixo(pOut, &iOff, iOutTam, sSTAN, 6, '0')) return ErroBuf;

    // F12
    if (!escreveCampoFixo(pOut, &iOff, iOutTam, sF12, 6, '0')) return ErroBuf;
    // F37
    if (!escreveCampoFixo(pOut, &iOff, iOutTam, sRRN, 12, '0')) return ErroBuf;

    // F41
    if (pIn->szTerminal[0] != '\0')
    {
        memset(sTID, 0x00, sizeof(sTID));
        n = strlen(pIn->szTerminal);
        //(n>8)?:;
        if (n > 8) n = 8;
        memcpy(sTID, pIn->szTerminal, n);

        if (n < 8) memset(sTID + n, '0', 8 - n);
    }
    else
    {
        memcpy(sTID, "TERM0001", 8);
    }

    if (!escreveCampoFixo(pOut, &iOff, iOutTam, sTID, 8, '0')) return ErroBuf;

    // F49 BRL=986
    if (!escreveCampoFixo(pOut, &iOff, iOutTam, "986", 3, '0')) return ErroBuf;
    
    // F128
    if (!escreveCampoFixo(pOut, &iOff, iOutTam, "00000000", 8, '0')) return ErroBuf;

    if (iOff > MAXMSG) return ErroBuf;

    *pOutLen = iOff;
    return Ok;
}

int extraiMTI0210(const uint8_t* pMsg, int iMsgLen, int* pRespCode)
{
    int iOff = 0;
    uint8_t aBM[8] = {0};
    int iCampo;

    if (NULL == pMsg || NULL == pRespCode || iMsgLen < 12) return ErroParam;

    if (
        !(pMsg[0]=='0' &&
          pMsg[1]=='2' &&
          pMsg[2]=='1' &&
          pMsg[3]=='0')
        )
        return ErroParse;

    iOff = 4;
    memcpy(aBM, pMsg + iOff, 8);
    iOff += 8;

    for (iCampo = 2; iCampo <= 64; ++iCampo)
    {
        if (!temBit(aBM, iCampo)) continue;
        if (iOff > iMsgLen) return ErroParse;

        switch (iCampo)
        {
            case 2:
            {
                int iTam;
                if (iOff + 2 > iMsgLen) return ErroParse;

                iTam = (pMsg[iOff]-'0')*10 + (pMsg[iOff+1]-'0');
                iOff += 2;

                if (iTam < 0 || iOff + iTam > iMsgLen) return ErroParse;
                iOff += iTam;
            }
            break;

            case 3:  iOff += 6;  break;
            case 4:  iOff += 12; break;
            case 7:  iOff += 10; break;
            case 11: iOff += 6;  break;
            case 12: iOff += 6;  break;
            case 37: iOff += 12; break;

            case 39:
            {
                int iCode;
                if (iOff + 2 > iMsgLen) return ErroParse;

                iCode = (pMsg[iOff]-'0')*10 + (pMsg[iOff+1]-'0');
                *pRespCode = iCode;

                return Ok; /* no MVP, paramos após obter o F39 */
            }

            case 41: iOff += 8;  break;
            case 49: iOff += 3;  break;

            default:
            return ErroParse;
        }
    }

    return ErroParse; // F39
}
// -------------------------------------------------


// FUNÇÕES AUXILIARES ------------------------------
// liga o bit do campo no bitmap
static void setaBit(uint8_t* pBM, int iCampo)
{
    int iIdx = (iCampo - 1) / 8;
    int iBit = (iCampo - 1) % 8;
    pBM[iIdx] |= (uint8_t)(1U << (7 - iBit)); // MSB-first
}

// verifca se o campo está ligado no bitmap
// return 1/0
static int temBit(const uint8_t* pBM, int iCampo)
{
    int iIdx = (iCampo - 1) / 8;
    int iBit = (iCampo - 1) % 8;
    return (pBM[iIdx] & (uint8_t)(1U << (7 - iBit))) != 0;
}

//
static int copiaBytes(uint8_t* pOut, int* piOff, int iMax, const void* pSrc, int iLen)
{
    if (*piOff + iLen > iMax) return 0;

    memcpy(pOut + *piOff, pSrc, (size_t)iLen);
    *piOff += iLen;
    return 1;
}

// string ASCII no pOut (sem o \0 no final)
// return 1/0
static int stringASCII(uint8_t* pOut, int* piOff, int iMax, const char* s)
{
    return copiaBytes(pOut, piOff, iMax, s, (int)strlen(s));
}

// escreve a string com largura fixa e terminando com cPad
static int escreveCampoFixo(uint8_t* pOut, int* piOff, int iMax, const char* s, int iLargura, char cPad)
{
    int iLen = (int)strlen(s);
    int i    = 0;

    if (iLen > iLargura) iLen = iLargura;
    if (*piOff + iLargura > iMax) return 0;

    memcpy(pOut + *piOff, s, (size_t)iLen);
    for (i = iLen; i < iLargura; ++i)
    {
        pOut[*piOff + i] = (uint8_t)cPad;
        //*piOff += iLargura;
    }
    
    *piOff += iLargura;
    return 1;
}

static int escreveZeros(uint8_t* pOut, int* piOff, int iMax, long long iValor, int iLargura)
{
    char sBuf[64] = {0};
    snprintf(sBuf, sizeof(sBuf), "%0*lld", iLargura, iValor);

    return stringASCII(pOut, piOff, iMax, sBuf);
}

// escreve LLVAR ASCII
// return 1/0
static int escreveLLVAR(uint8_t* pOut, int* piOff, int iMax, const char* sDigitos)
{
  int iTam = (int)strlen(sDigitos);
  char sLL[3] = {0};

  if (iTam < 0 || iTam > 99) return 0;
  snprintf(sLL, sizeof(sLL), "%02d", iTam);

  if (!stringASCII(pOut, piOff, iMax, sLL)) return 0;

  return copiaBytes(pOut, piOff, iMax, sDigitos, iTam);
}

//
static void copiaLocaltime(time_t t, struct tm* pTM)
{
    struct tm* p = localtime(&t);
    
    if (NULL != p)
        *pTM = *p;
    else
        memset(pTM, 0x00, sizeof(*pTM));
}
// -------------------------------------------------

