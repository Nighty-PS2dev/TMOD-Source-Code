#!/bin/sh
# Pruebas host de fisica, objetos, physics gun, colisiones dinamicas y menu.
set -e
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
PS2DEV=${PS2DEV:-$ROOT/../ps2dev}
if [ ! -d "$PS2DEV/ps2sdk" ]; then PS2DEV=/usr/local/ps2dev; fi
CC=${CC:-gcc}
TMP=$(mktemp -d /tmp/tmod-host-tests.XXXXXX)
trap 'rm -rf "$TMP"' EXIT HUP INT TERM
CFLAGS="-std=gnu11 -O0 -w -D_EE -DTMOD_HOST_TEST -I$ROOT/src -I$PS2DEV/ps2sdk/ee/include -I$PS2DEV/ps2sdk/common/include"

$CC $CFLAGS "$ROOT/tools/test_physics.c" -lm -o "$TMP/physics"
"$TMP/physics"

$CC $CFLAGS "$ROOT/tools/test_objects.c" "$ROOT/tools/math3d_host.c" \
	"$ROOT/src/objects.c" "$ROOT/src/object_models.c" "$ROOT/src/map.c" \
	"$ROOT/src/camera.c" -lm -o "$TMP/objects"
"$TMP/objects"

$CC $CFLAGS "$ROOT/tools/test_gun.c" "$ROOT/tools/math3d_host.c" \
	"$ROOT/src/objects.c" "$ROOT/src/object_models.c" "$ROOT/src/map.c" \
	-lm -o "$TMP/gun"
"$TMP/gun"

$CC $CFLAGS "$ROOT/tools/test_dynamic.c" "$ROOT/tools/math3d_host.c" \
	"$ROOT/src/objects.c" "$ROOT/src/object_models.c" "$ROOT/src/map.c" \
	-lm -o "$TMP/dynamic"
"$TMP/dynamic"

$CC $CFLAGS "$ROOT/tools/test_menu.c" "$ROOT/tools/math3d_host.c" \
	"$ROOT/src/objects.c" "$ROOT/src/object_models.c" "$ROOT/src/map.c" \
	"$ROOT/src/menu.c" "$ROOT/src/actors.c" -lm -o "$TMP/menu"
"$TMP/menu"

echo "todas las pruebas host: OK"
