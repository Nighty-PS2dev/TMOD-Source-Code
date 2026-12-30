#!/bin/sh
# ============================================================
#  TMOD - script de build
#  Prepara el entorno del toolchain de PS2 y compila TMOD.elf
# ============================================================
set -e

DIR="$(cd "$(dirname "$0")" && pwd)"

# PS2DEV: toolchain precompilado (https://github.com/ps2dev/ps2dev)
if [ -z "$PS2DEV" ]; then
	if [ -d "$DIR/../ps2dev" ]; then
		PS2DEV="$DIR/../ps2dev"
	elif [ -d /usr/local/ps2dev ]; then
		PS2DEV=/usr/local/ps2dev
	else
		echo "ERROR: no encuentro el toolchain. Define PS2DEV." >&2
		exit 1
	fi
fi

export PS2DEV
export PS2SDK="$PS2DEV/ps2sdk"
export GSKIT="$PS2DEV/gsKit"
export PATH="$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2DEV/dvp/bin:$PS2SDK/bin"

echo "PS2DEV = $PS2DEV"
echo "EE-GCC = $(command -v mips64r5900el-ps2-elf-gcc)"

cd "$DIR"
make clean
make

echo
echo "Listo: $DIR/TMOD.elf"
echo "Pruebalo en PCSX2 (File > Run ELF) o en una consola con FreeMcBoot."
