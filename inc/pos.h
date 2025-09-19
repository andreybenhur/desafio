#ifndef POS_H
#define POS_H

#include <stddef.h>
#include <stdint.h>

#define MAXMSG  512
#define XORKEY  0x5A

// Log ----------
typedef struct {
   int slotBytes;
   int numSlots;
   const char* path;
} LogConfig;

extern const LogConfig gLog;
// -------------

// Erros -------
typedef enum {
   Ok = 0,
   ErroParam   = -1,
   ErroBuf     = -2,
   ErroParse   = -3,
   ErroTimeout = -4,
   ErroIO      = -5
} Ret;

// Cenários da venda
typedef enum {
   Auto    = 0,
   Aprovar = 1,
   Recusar = 2,
   Timeout = 3
} Cenario;

// Infos da venda
typedef struct {
   char szPAN[20];
   int  iValor;
   char szSTAN[7];
   char szTerminal[9];
} Venda;

// API -----------------------------------------------
int checkPAN(const char* szPAN);

//ISO 8583 -----------------
int montaMTI0200(const Venda* pIn, uint8_t* pOut, int iOutTam, int* pOutLen);
int extraiMTI0210(const uint8_t* pMsg, int iMsgLen, int* pRespCode);

// Máquina de estados ------
int executaVenda(const Venda* pIn, Cenario eCenario, int iTimeoutMs);

// Log ---------------------
int gravaLog(const void* pDados, int iTam);
int listaLogs(void);
int imprimeLogs(void);

// Dados sensíveis ---------
void maskPAN(const char* szPAN, char* sOut, size_t nOut);

// ---------------------------------------------------

#endif
