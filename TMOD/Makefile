# ============================================================
#  TMOD - TM Construct (sandbox homebrew para PlayStation 2)
# ============================================================
#  Uso:
#    make        -> compila TMOD.elf
#    make clean  -> borra los archivos generados
#
#  Las variables del toolchain (EE_CC, EE_LIBS, etc.) las definen
#  los Makefiles base de ps2sdk, que se incluyen al final.
#  Necesitas PS2DEV y los binarios en el PATH (build.sh lo hace).

EE_BIN = TMOD.elf
EE_OBJS = src/main.o src/map.o src/gun.o src/hud.o src/camera.o \
	src/objects.o src/object_models.o src/menu.o src/weapons.o \
	src/actors.o
EE_LIBS = -ldraw -lgraph -lmath3d -lpacket -ldma -lpad -lm

all: $(EE_BIN)
	$(EE_STRIP) --strip-all $(EE_BIN)

clean:
	rm -f $(EE_BIN) $(EE_OBJS)

# Requiere un PS2 real/emulador con ps2client escuchando en la red.
run: $(EE_BIN)
	ps2client execee host:$(EE_BIN)

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
