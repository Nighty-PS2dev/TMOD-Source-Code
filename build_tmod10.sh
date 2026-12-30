#!/bin/bash
# Pruebas host y compilacion de TMOD10.elf (no toca TMOD.elf).
set -e
. "$HOME/.ps2dev_env"
cd /mnt/c/Users/Usuario/Documents/TMOD/TMOD

echo "== Pruebas host =="
if command -v gcc >/dev/null; then
	sh tools/test_host.sh || echo "AVISO: las pruebas host fallaron"
else
	echo "AVISO: no hay gcc en Ubuntu; pruebas omitidas"
fi

echo "== Compilacion =="
make -B EE_BIN=TMOD10.elf
ls -l TMOD.elf TMOD10.elf
file TMOD10.elf 2>/dev/null || true
