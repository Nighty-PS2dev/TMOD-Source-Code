# TMOD — TM Construct (sandbox homebrew para PlayStation 2)

Prototipo de **TMOD**, un sandbox 3D propio para PS2 construido con el
toolchain **ps2dev**. El escenario **TM Construct** mide **1200×1200
unidades**, se genera por código y conserva recorridos continuos: avenida
central, plazas, construcción con escaleras y pasarela, torre escalonada y
estanque con puente.

> TMOD no es un port de Garry's Mod. Es un sandbox independiente para la
> PlayStation 2, con vista en primera persona y un gravity gun procedural.

---

## 1. Controles

### Exploración

| Control | Acción |
|---|---|
| **Analogico izquierdo** | Moverse relativo a la cámara |
| **Analogico derecho** | Mirar horizontal y verticalmente |
| **X (cross)** | Saltar en modo normal; lanza el objeto retenido con R2 |
| **Cuadrado** | Correr |
| **Start** | Volver al spawn |

El jugador tiene gravedad, salto, pasos de escalones y colisiones AABB.
La altura de los ojos es `30` unidades y el spawn es `(0, 30, 500)`,
mirando hacia **−Z**.

### Menú y colocación

| Control | Acción |
|---|---|
| **Triángulo** | Abrir o cerrar el menú de 15 objetos |
| **D-pad arriba/abajo** | Cambiar de fila (3 filas) |
| **D-pad izquierda/derecha** | Cambiar de columna (5 columnas) |
| **Primer X** | Elegir el objeto y mostrar su preview |
| **Segundo X** | Colocar el objeto si la preview es válida y cerrar el menú |
| **Círculo** | Cancelar la preview y volver a la cuadrícula |
| **Triángulo durante la preview** | Cancelar y cerrar el menú |

La preview sigue la mira. El rayo debe apuntar a una superficie horizontal:
suelo, tapa de una caja del mapa o tapa de otro objeto. Si la posición está
ocupada o el jugador está dentro de la caja, el contorno de la preview se
vuelve rojo y X no crea la instancia. Los objetos se colocan con su base
real apoyada en la superficie, no con el centro en el suelo.

### Physics gun

El modelo del arma permanece visible en la mano derecha y en la parte
inferior derecha de la pantalla.

| Control | Acción |
|---|---|
| **Mantener R2** | Agarra el objeto bajo el rayo; al soltar R2 lo libera |
| **D-pad arriba/abajo con R2** | Acerca o aleja el objeto retenido |
| **X con R2** | Lanza el objeto retenido con dirección, impulso del jugador y rotación |
| **R3** | Alterna el objeto apuntado (o el sostenido) entre libre y suspendido |
| **Mantener L2 sobre un objeto** | Activa la manipulación del objeto |
| **Stick derecho con L2** | Rota: horizontal sobre **X** y vertical sobre **Y** |
| **Stick izquierdo con L2** | Mueve el objeto en **X/Y** del mundo |
| **Cuadrado con L2** | Mueve el objeto hacia **+Z** |
| **Círculo con L2** | Mueve el objeto hacia **−Z** |

Mientras R2 sostiene un objeto, este sigue la posición y dirección de la
cámara. El objeto apuntado por el rayo recibe un **contorno celeste**.
Los objetos libres caen con gravedad; los suspendidos permanecen en el aire
hasta que se vuelven a soltar o se vuelve a presionar R3.

El loop alterna los modos `NORMAL`, `HOLD`, `MANIPULATE`, `MENU` y `PLACE`.
En `HOLD`, X se reserva para el lanzamiento y no salta; al soltar R2 sin X,
el objeto queda libre. Si X y la liberación de R2 ocurren en el mismo frame,
el lanzamiento tiene prioridad y conserva su impulso.

## 2. Catálogo

Los modelos son low-poly procedurales con detalles de color, inspirados en
las referencias proporcionadas. El orden de la cuadrícula es:

1. Roca
2. Caja de cartón
3. Caja de madera
4. Cubo gris remachado
5. Rueda/neumático
6. Cocina/horno
7. Cofre de tesoro
8. Semáforo
9. Paquete de dinamita con temporizador
10. Lámpara de pie
11. Consola Sega de 16 bits
12. PlayStation 1
13. PlayStation 2 slim
14. Sega Dreamcast
15. PC gamer

Hay espacio para **32 instancias**. Cada instancia tiene un AABB mundial
conservador que se actualiza al trasladarla o rotarla y participa en las
colisiones del jugador, del mapa y de otros objetos.

## 3. Compilar

```sh
cd /home/user/TMOD
./build.sh
```

El script prepara `PS2DEV`, `PS2SDK` y `GSKIT` y genera **TMOD.elf**.
El Makefile incluye `main`, `map`, `gun`, `hud`, `camera`, `objects`,
`object_models` y `menu`.

Para regenerar la preview host anterior del mapa y del arma:

```sh
python3 tools/preview.py --png preview.png
python3 tools/preview.py > preview.svg
```

Esa preview es una aproximación del render; la validación definitiva de
GS, DMA, zbuffer y pad debe hacerse en PCSX2 o en una consola real.
`catalog_preview.png` es otra preview host del catálogo de objetos.

## 4. Pruebas host

```sh
cd /home/user/TMOD
./tools/test_host.sh
```

El script compila utilidades host con `-DTMOD_HOST_TEST` y comprueba:

- movimiento, gravedad, salto, torre y escaleras del jugador;
- colocación, caída y apoyo de objetos;
- rayo, agarre con R2, suspensión con R3 y manipulación con L2;
- ajuste de distancia con D-pad, lanzamiento con X y bloqueo del salto en HOLD;
- transiciones entre `NORMAL`, `HOLD`, `MANIPULATE`, `MENU` y `PLACE`;
- bloqueo del jugador por objetos, apoyo sobre ellos y apilado;
- navegación del menú, preview y creación de la instancia.

Las pruebas no sustituyen una ejecución en PS2: el render GS y el pad real
requieren emulador o hardware.

## 5. Probarlo en PS2

- **Emulador (recomendado):** [PCSX2](https://pcsx2.net/) → `File > Run ELF…`
  → elegir `TMOD.elf`.
- **Consola real:** copiá `TMOD.elf` a una USB y cargalo con **uLaunchELF**
  (FreeMcBoot), o envíalo por red con `ps2client execee host:TMOD.elf`.

Checklist de physics gun en emulador o consola:

1. Apuntar a un objeto y mantener R2: debe quedar retenido y seguir la mira.
2. Con R2, probar D-pad arriba/abajo: la distancia debe disminuir/aumentar.
3. Presionar X: el objeto sale con impulso y rotación, sin saltar el jugador.
4. Soltar R2 sin X: el objeto queda libre; X y soltar R2 a la vez también
   deben lanzar, no soltar sin impulso.
5. Probar L2 para manipular, R3 para suspender y Triángulo para abrir el
   menú/colocación; X no debe saltar en esos modos.

## 6. Estructura del proyecto

```
TMOD/
├── build.sh                  # entorno y compilación PS2
├── Makefile                  # Makefiles base de ps2sdk
├── src/
│   ├── tmod.h                # meshes, colisiones, cámara y prototipos
│   ├── main.c                # matrices, clipping, GS y bucle principal
│   ├── map.c                 # mapa procedural y colisiones AABB
│   ├── gun.c                 # gravity gun procedural en espacio de cámara
│   ├── camera.c              # pad, mirada, movimiento y colisiones
│   ├── objects.h/objects.c   # instancias, rayo, física y physics gun
│   ├── object_models.c       # los 15 modelos low-poly
│   ├── menu.h/menu.c         # cuadrícula y colocación
│   ├── hud.c/hud.h           # HUD, fuente 5×7 y utilidades de texto
├── tools/
│   ├── preview.py            # preview host del mapa y del arma
│   ├── map_dump.c            # dump host; no se enlaza en el ELF
│   ├── test_host.sh          # suites host reproducibles
│   └── test_*.c, math3d_host.c
├── preview.svg / preview.png # previews host del mapa y del arma
├── catalog_preview.png       # preview host de los 15 objetos
└── TMOD.elf                  # binario final
```

## 7. Detalles técnicos

- **Render:** cada triángulo se transforma y recorta contra los siete
  planos del frustum antes de proyectarlo. Los objetos usan el mismo
  clipping que el mapa; los objetos detrás de la cámara se descartan antes.
- **Arma:** sus vértices están en espacio de cámara; solo se aplica la
  proyección para mantenerla anclada a la vista.
- **Coordenadas GS:** `XYOFFSET = 2048`; la conversión propia lleva el NDC
  al framebuffer de 640×512 y conserva `w` para corrección de perspectiva.
- **Profundidad:** zbuffer de 32 bits y conversión Z limitada para evitar
  overflow al pasar a 32 bits.
- **Color:** colores de vértice en escala 0–255; alpha `0x80` en el mundo.
- **Física:** movimiento por ejes y subpasos, apoyo sobre cajas, escalones
  de hasta 14 unidades y colisión de cabeza contra losas.
- **Objetos:** AABB local real escalado, AABB mundial conservador al rotar,
  gravedad, suspensión, rayo y colisiones entre instancias.
- **HUD:** fuente bitmap 5×7 propia, mira central y menú sin texturas
  externas.
- **Pad:** `libpad`, con fallback a SIO2MAN/PADMAN y activación de DualShock.
- **Packets:** se reserva espacio para HUD/menu y se respeta el límite QWC
  del DMA de ps2sdk.

## 8. Toolchain

Toolchain precompilado de ps2dev en `../ps2dev`: compilador cruzado
`mips64r5900el-ps2-elf-gcc` (GCC 15.2.0), ps2sdk 2.0 y gsKit.
Fuente: <https://github.com/ps2dev/ps2dev/releases>.

## 9. Próximos pasos sugeridos

1. Colisión de rampas además de las escaleras AABB.
2. Más recorridos y zonas conectadas al mapa.
3. Texturas con gsKit para el arma y el escenario.
4. Cargar y guardar mapas desde archivo.

## Créditos

- ps2dev (<https://ps2dev.github.io/>) por el toolchain y ps2sdk.
- Ejemplos `ps2sdk/samples/draw/cube` y `ps2sdk/samples/rpc/padx`.
- Referencias visuales de objetos y gravity gun proporcionadas por el usuario.
