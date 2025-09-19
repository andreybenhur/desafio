# Desafio Técnico - PagueVeloz

Biblioteca + CLI:
- **inc/pos.h** - API
- **lib/iso.c** — Funções da ISO 8583
- **lib/mq_estados.c** Máquina de estados da venda
- **lib/logs.c** Logs cifrados
- **src/main.c** CLI
- **tst/smoke.sh** Teste smoke
- **Makefile** Build com gcc/make

---

## Requisitos
- Usei Windows com **MSYS2/MinGW**, mas pode ser Linux com GCC e Make
- `gcc`, `make`
- Rodar scripts via **Git Bash / MSYS2 Bash**

---

## Build

```bash
mingw32-make
```

Gera:
- lib estática: `libpos.a`
- exe: `pos_demo`

---

## Executar

### Venda

```bash
./pos_demo venda <PAN> <valor> [--aprovada|--recusada|--auto|--timeout] [--hexadecimal]
```

Exemplo:
```bash
# Aprovar e imprimir a MTI0200 em hexa
./pos_demo venda 4111111111111111 1250 --aprovada --hexadecimal

# Recusada
./pos_demo venda 4111111111111111 1250 --recusada

# Timeout
./pos_demo venda 4111111111111111 1250 --timeout
```

### Logs

```bash
./pos_demo logs listar

# Dump
./pos_demo logs imprimir
```

---

## Teste smoke

> Precisa usar o **Bash ou MSYS2 Bash** pq no PowerShell o `|| true` não funciona

```bash
bash tst/smoke.sh ./pos_demo
```

resposta:
```
[OK] smoke test
```

---