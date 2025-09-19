/*
 Log com buffer
 > salva os registros fixos em arquivo (com XORKEY)
 > Lista e imprime o dump
 > Verifica CRC8
 > Usa uma mascara PAN antes de exibir
 -- Tá com persistência só em arquivo, salvo na raiz
*/

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include "pos.h"

// Assinatura do slot
#define SIGNATURE 0x504C4F47u // PLOG em ASCII

// Config default
const LogConfig gLog = { 128, 32, "pos.log" }; //byte, slot, arquivo

#pragma pack(push,1)
// Cabeçalho
typedef struct {
   uint32_t iLog_Signature;
   uint32_t iTs;
   uint16_t iLen;
   uint8_t  iCrc8;
   uint8_t  iRsv; //reservado
} Cabec;
#pragma pack(pop)

static int iCursor = 0; // reinicia na nova execução

// FUNÇÕES AUXILIARES ------------------------------

// Calcula CRC-8 //0x07
static uint8_t calculaCRC8(const uint8_t* p, int iN)
{
   uint8_t c = 0;
   int i = 0, b = 0;

   for (i = 0; i < iN; i++)
   {
      c ^= p[i];
      for (b = 0; b < 8; b++)
      {
         if (c & 0x80) c = (uint8_t)((c << 1) ^ 0x07);
         else c = (uint8_t)(c << 1);
      }
   }

   return c;
}

// Aplica XOR simples
static void aplicaXOR(uint8_t* p, int iN)
{
   int i = 0;
   for (i = 0; i < iN; i++) p[i] ^= XORKEY;
}

static void copiaLocaltime(time_t t, struct tm* pTM)
{
   struct tm* p = localtime(&t);

   if (NULL != p) *pTM = *p;
   else memset(pTM, 0x00, sizeof(*pTM));
}

// Cria o arquivo com zeros se necessário
static FILE* abreFlash(void)
{
   FILE* f = fopen(gLog.path, "r+b");
   if (NULL != f) return f;

   // Cria e zera
   f = fopen(gLog.path, "w+b");
   if (f == NULL) return NULL;

   uint8_t* pZero = (uint8_t*)malloc((size_t)gLog.slotBytes);
   int i = 0;

   if (NULL == pZero)
   {
      fclose(f);
      return NULL;
   }

   memset(pZero, 0x00, (size_t)gLog.slotBytes);

   for (i = 0; i < gLog.numSlots; i++)
   {
      fwrite(pZero, 1, (size_t)gLog.slotBytes, f);
   }

   free(pZero);

   fflush(f);
   fseek(f, 0L, SEEK_SET);

   return f;
}

// Retorna ponteiro para o valor
static const char* buscaValor(const char* sBuf, int iLen, const char* sKey)
{
   const char* sFim = sBuf + iLen;
   const char* p = sBuf;
   size_t nKey = strlen(sKey);

   while (p + nKey <= sFim)
   {
      if (memcmp(p, sKey, nKey) == 0) return p + (int)nKey;
      p++;
   }

   return NULL;
}
// -------------------------------------------------

// API ---------------------------------------------

// máscara 6-4 no PAN
void maskPAN(const char* szPAN, char* sOut, size_t nOut)
{
   size_t n = 0, nEsq = 6, nDir = 4, i = 0, o = 0;

   if (szPAN == NULL || sOut == NULL || nOut == 0U) return;

   n = strlen(szPAN);
   if (n < 10U)
   {
      snprintf(sOut, nOut, "****");
      return;
   }

   if (n <= nEsq + nDir)
   {
      nEsq = 1U;
      nDir = 1U;
   }

   while (i < n && (o + 1U) < nOut)
   {
      sOut[o++] = (i < nEsq || i >= n - nDir) ? szPAN[i] : '*';
      i++;
   }

   if (o < nOut) sOut[o] = '\0';
}

int gravaLog(const void* pDados, int iTam)
{
   FILE* f = NULL;
   Cabec h = {0};
   uint8_t* pSlot = NULL;
   long iOff = 0;

   if (NULL == pDados || iTam <= 0 || iTam > (gLog.slotBytes - (int)sizeof(Cabec))) {
   return ErroParam;
   }

   f = abreFlash();
   if (f == NULL) return ErroIO;

   h.iLog_Signature = SIGNATURE;
   h.iTs    = (uint32_t)time(NULL);
   h.iLen   = (uint16_t)iTam;
   h.iCrc8  = calculaCRC8((const uint8_t*)pDados, iTam);
   h.iRsv   = 0;

   pSlot = (uint8_t*)malloc((size_t)gLog.slotBytes);
   if (NULL == pSlot) { fclose(f); return ErroIO; }
   memset(pSlot, 0x00, (size_t)gLog.slotBytes);

   memcpy(pSlot, &h, sizeof(h));
   memcpy(pSlot + sizeof(h), pDados, (size_t)iTam);
   aplicaXOR(pSlot + sizeof(h), iTam);

   iOff = (long)(iCursor % gLog.numSlots) * gLog.slotBytes;
   fseek(f, iOff, SEEK_SET);
   fwrite(pSlot, 1, (size_t)gLog.slotBytes, f);
   fflush(f);
   fclose(f);
   free(pSlot);

   iCursor = (iCursor + 1) % gLog.numSlots;
   return Ok;
}

int listaLogs(void)
{
   FILE* f = fopen(gLog.path, "rb");
   uint8_t* pSlot = NULL;
   int i = 0;

   if (f == NULL)
   {
      puts("(sem logs)");
      return Ok;
   }

   pSlot = (uint8_t*)malloc((size_t)gLog.slotBytes);
   if (pSlot == NULL)
   {
      fclose(f);
      return ErroIO;
   }

   for (i = 0; i < gLog.numSlots; i++)
   {
      Cabec h = {0};
      char* sPL = NULL;
      time_t t = 0;
      struct tm tmLoc;
      char sTS[32] = {0}, sStatus[32] = {0}, sPan[40] = {0};
      const char* pStatus = NULL;
      const char* pPan = NULL;
      size_t k = 0U;

      if (fread(pSlot, 1, (size_t)gLog.slotBytes, f) != (size_t)gLog.slotBytes) break;

      memcpy(&h, pSlot, sizeof(h));
      if (h.iLog_Signature != SIGNATURE || h.iLen == 0U || h.iLen > (gLog.slotBytes - (int)sizeof(h)))
      {
         continue;
      }

      aplicaXOR(pSlot + sizeof(h), (int)h.iLen);
      sPL = (char*)(pSlot + sizeof(h));

      t = (time_t)h.iTs;
      copiaLocaltime(t, &tmLoc);
      snprintf(sTS, sizeof(sTS), "%04d-%02d-%02d %02d:%02d:%02d",
      tmLoc.tm_year+1900, tmLoc.tm_mon+1, tmLoc.tm_mday,
      tmLoc.tm_hour, tmLoc.tm_min, tmLoc.tm_sec);

      pStatus = buscaValor(sPL, (int)h.iLen, "status=");
      if (NULL != pStatus)
      {
         k = 0U;
         while (k < sizeof(sStatus) - 1U && pStatus[k] != '\0' && pStatus[k] != ';' && pStatus[k] != ' ')
         {
            sStatus[k] = pStatus[k]; k++;
         }
         sStatus[k] = '\0';
      }
      else
      {
         strcpy(sStatus, "?");
      }

      pPan = buscaValor(sPL, (int)h.iLen, "pan=");
      if (NULL != pPan)
      {
         k = 0U;
         while (k < sizeof(sPan) - 1U && pPan[k] != '\0' && pPan[k] != ';' && pPan[k] != ' ')
         {
            sPan[k] = pPan[k]; k++;
         }
         sPan[k] = '\0';
      }
      else
      {
         strcpy(sPan, "****");
      }

      printf("#%02d ts=%s status=%s pan=%s\n", i, sTS, sStatus, sPan);
   }

   free(pSlot);
   fclose(f);
   return Ok;
}

int imprimeLogs(void)
{
   FILE* f = fopen(gLog.path, "rb");
   uint8_t* pSlot = NULL;
   int i = 0;

   if (NULL == f)
   {
      puts("(sem logs)");
      return Ok;
   }

   pSlot = (uint8_t*)malloc((size_t)gLog.slotBytes);
   if (NULL == pSlot)
   {
      fclose(f);
      return ErroIO;
   }

   for (i = 0; i < gLog.numSlots; i++)
   {
      Cabec h = {0};
      char* sPL = NULL;
      uint8_t c = 0;
      int k = 0;

      if (fread(pSlot, 1, (size_t)gLog.slotBytes, f) != (size_t)gLog.slotBytes) break;

      memcpy(&h, pSlot, sizeof(h));
      if (h.iLog_Signature != SIGNATURE || h.iLen == 0U || h.iLen > (gLog.slotBytes - (int)sizeof(h)))
      {
         continue;
      }

      aplicaXOR(pSlot + sizeof(h), (int)h.iLen);
      sPL = (char*)(pSlot + sizeof(h));

      c = calculaCRC8((uint8_t*)sPL, (int)h.iLen);
      if (c != h.iCrc8) printf("[Aviso!] crc invalido\n");

      printf("len=%u status=", h.iLen);
      for (k = 0; k < (int)h.iLen; k++)
      {
         if (sPL[k] == ';') break;
         putchar(sPL[k]);
      }
      
      printf(" | payload: ");
      for (k = 0; k < (int)h.iLen; k++) putchar(sPL[k]);
      putchar('\n');
   }

   free(pSlot);
   fclose(f);
   return Ok;
}
