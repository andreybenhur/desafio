/*
 CLI do desafio
 > Comando de venda com a seguinte estrutura:
 venda <pan> <valor_centavos> [--aprovada|--recusada|--auto|--timeout] [--hexadecimal]
 
 > Comandos de logs: "logs listar" e "logs imprimir"
 > Chama a máquina de estado (executaVenda) e pode imprimir o 0200 em hexa
 -- comandos listados no readme
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pos.h"

// como usar
static void uso(void)
{
    puts("uso:\n"
    "  pos_demo venda <pan> <valor> [--aprovada|--recusada|--auto|--timeout] [--hexadecimal]\n"
    "  pos_demo logs listar\n"
    "  pos_demo logs imprimir");
}

int main(int iArgc, char** aArgv)
{
    // validações
    if (iArgc < 2)
    {
        uso();
        return 1;
    }

    int bVenda = (!strcmp(aArgv[1],"venda"));
    int bLogs  = (!strcmp(aArgv[1],"logs"));

    if (bVenda)
    {
        Venda v = (Venda){0};
        Cenario eCen = Auto;
        int bHex = 0;
        int i;

        if (iArgc < 4)
        {
            uso();
            return 1;
        }

        // estrutura básica da venda
        snprintf(v.szPAN, sizeof(v.szPAN), "%s", aArgv[2]);
        v.iValor = atoi(aArgv[3]);
        snprintf(v.szSTAN, sizeof(v.szSTAN), "000001");
        snprintf(v.szTerminal, sizeof(v.szTerminal), "TERM0001");

        // verifica as flags do cenário e hexa
        for (i = 4; i < iArgc; i++)
        {
            if (!strcmp(aArgv[i],"--aprovada")) eCen = Aprovar;
            else if (!strcmp(aArgv[i],"--recusada")) eCen = Recusar;
            else if (!strcmp(aArgv[i],"--timeout")) eCen = Timeout;
            else if (!strcmp(aArgv[i],"--auto")) eCen = Auto;
            else if (!strcmp(aArgv[i],"--hexadecimal")) bHex = 1;
        }

        // hex do 0200
        if (bHex)
        {
            uint8_t aBuf[MAXMSG] = {0};
            int iLen = 0;

            if (montaMTI0200(&v, aBuf, (int)sizeof(aBuf), &iLen) == Ok)
            {
                int k = 0;
                printf("MTI0200 len=%d\n", iLen);

                for (k = 0; k < iLen; k++) printf("%02X", aBuf[k]);
                puts("");
            }
            else
            {
                puts("erro ao montar MTI0200");
            }
        }

        // venda -----------
        int iR = executaVenda(&v, eCen, 1500);
        
        if (iR == Ok) puts("Transacao concluida!");
        else if (iR == ErroTimeout) puts("Timeout! reverso gerado.");
        else puts("Erro na transacao!");

        return (iR == Ok) ? 0 : 1;
        // -----------
    }

    // Logs
    if (bLogs && iArgc >= 3)
    {
        if (!strcmp(aArgv[2],"listar"))   return listaLogs();
        if (!strcmp(aArgv[2],"imprimir")) return imprimeLogs();
    }

    uso();
    return 1;
}
