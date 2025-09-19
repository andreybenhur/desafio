#!/usr/bin/env bash
set -euo pipefail

BIN="${1:-./pos_demo}"
if [ -f "${BIN}.exe" ] && [ ! -f "$BIN" ]; then BIN="${BIN}.exe"; fi

# hexdump do 0200
$BIN venda 4111111111111111 1250 --aprovada --hexadecimal | grep -q "MTI0200"

# condicionais
$BIN venda 4111111111111111 1250 --recusada || true
$BIN venda 4111111111111111 1250 --timeout || true

# log básico
$BIN logs listar   | grep -E -q "\*\*\*\*|APROVADO|RECUSADO"
$BIN logs imprimir | grep -q "status"

echo "[OK] smoke test"
