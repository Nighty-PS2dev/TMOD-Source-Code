#!/bin/bash
# Instala el ps2dev de ps2dev.tar.gz en ~/ps2dev (WSL Ubuntu).
set -eu

SRC=/mnt/c/Users/Usuario/Documents/TMOD/ps2dev.tar.gz
DEST="$HOME/ps2dev"
GCC="$DEST/ee/bin/mips64r5900el-ps2-elf-gcc"

if [ -x "$GCC" ]; then
	echo "Ya estaba extraido en $DEST"
else
	if [ -e "$DEST" ]; then
		echo "ERROR: $DEST existe pero esta incompleto; no lo sobrescribo." >&2
		exit 1
	fi
	TMP=$(mktemp -d "$HOME/ps2dev-tmp.XXXXXX")
	tar -xzf "$SRC" -C "$TMP" --checkpoint=500 --checkpoint-action=echo="extrayendo %u"
	SDK=$(find "$TMP" -maxdepth 3 -type d -name ps2sdk -print -quit)
	if [ -z "$SDK" ]; then
		echo "ERROR: el archivo no contiene ps2sdk (quedo en $TMP)." >&2
		exit 1
	fi
	mv "$(dirname "$SDK")" "$DEST"
	rm -rf "$TMP"
fi

cat > "$HOME/.ps2dev_env" <<'EOF'
export PS2DEV="$HOME/ps2dev"
export PS2SDK="$PS2DEV/ps2sdk"
export GSKIT="$PS2DEV/gsKit"
export PATH="$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2DEV/dvp/bin:$PS2SDK/bin"
EOF
grep -qF '.ps2dev_env' "$HOME/.profile" 2>/dev/null ||
	echo '. "$HOME/.ps2dev_env"' >> "$HOME/.profile"

echo "== Comprobacion =="
"$GCC" --version | head -n 1
command -v make || echo "FALTA: make"
CC1=$("$GCC" -print-prog-name=cc1)
ldd "$CC1" | grep "not found" || echo "Librerias del compilador: OK"
