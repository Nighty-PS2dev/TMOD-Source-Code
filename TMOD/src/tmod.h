/*
 * TMOD - TM Construct
 * Cabeceras comunes del proyecto.
 */

#ifndef TMOD_H
#define TMOD_H

#include <tamtypes.h>
#include <math3d.h>

#define TMOD_MAP_HALF       600.0f
#define TMOD_EYE_HEIGHT     30.0f
#define TMOD_SPAWN_X         0.0f
#define TMOD_SPAWN_Z       500.0f

/* Mascaras de botones usadas por camara, menu y physics gun. */
#define TMOD_PAD_UP       0x0010
#define TMOD_PAD_DOWN     0x0040
#define TMOD_PAD_LEFT     0x0080
#define TMOD_PAD_RIGHT    0x0020
#define TMOD_PAD_START    0x0008
#define TMOD_PAD_SELECT   0x0001
#define TMOD_PAD_R3       0x0004
#define TMOD_PAD_SQUARE   0x8000
#define TMOD_PAD_CROSS    0x4000
#define TMOD_PAD_CIRCLE   0x2000
#define TMOD_PAD_TRIANGLE 0x1000
#define TMOD_PAD_R2       0x0200
#define TMOD_PAD_L2       0x0100
#define TMOD_PAD_L1       0x0400
#define TMOD_PAD_R1       0x0800

/* ------------------------------------------------------------------ */
/*  Mesh y colisiones                                                  */
/* ------------------------------------------------------------------ */
typedef struct {
	float x0, y0, z0;
	float x1, y1, z1;
} collider_t;

typedef struct {
	int vert_count;
	int tri_count;
	VECTOR *verts;          /* posiciones (x,y,z,w) */
	VECTOR *cols;           /* colores (r,g,b,1) */
	int *tris;              /* 3 indices por triangulo */
	collider_t *colliders;  /* cajas solidas; NULL si capacity=0 */
	int collider_count;
	int collider_capacity;
	int vert_capacity;
	int tri_capacity;
} mesh_t;

void mesh_init(mesh_t *m, int max_verts, int max_tris, int max_colliders);
void mesh_free(mesh_t *m);
void mesh_quad(mesh_t *m, VECTOR a, VECTOR b, VECTOR c, VECTOR d, VECTOR base);
void mesh_tri(mesh_t *m, VECTOR a, VECTOR b, VECTOR c, VECTOR base);
/* mesh_box añade una colision AABB cuando el mesh tiene capacidad para ella. */
void mesh_box(mesh_t *m, float x0, float y0, float z0,
	      float x1, float y1, float z1, VECTOR base);
void mesh_wedge(mesh_t *m, float x0, float x1,
		float z0, float z1, float y0, float y1, VECTOR base);

/* atajos para crear vectores: V(x,y,z) y C(r,g,b) */
#define V(x, y, z)         (VECTOR){(float)(x), (float)(y), (float)(z), 1.0f}
#define C(r, g, b)         (VECTOR){(float)(r), (float)(g), (float)(b), 1.0f}

/* ------------------------------------------------------------------ */
/*  Mapa "TM Construct"                                                */
/* ------------------------------------------------------------------ */
void build_map(mesh_t *m);

/* ------------------------------------------------------------------ */
/*  Gravity gun: modelo procedural en espacio de camara                */
/* ------------------------------------------------------------------ */
void build_gun(mesh_t *m);

/* ------------------------------------------------------------------ */
/*  Camara + pad + controlador en primera persona                      */
/* ------------------------------------------------------------------ */
typedef struct {
	VECTOR pos;                 /* pos de los ojos */
	float yaw;                  /* 0 = mirando hacia -Z */
	float pitch;                /* + = mirar arriba */
	float vertical_velocity;
	int on_ground;
	VECTOR velocity;            /* impulso lineal aproximado del jugador */
	/* Estado compartido con el menu y la gravity gun. */
	unsigned short buttons_down;
	unsigned short buttons_pressed;
	float left_x, left_y;
	float right_x, right_y;
} camera_t;

/* Modos de interaccion. MENU bloquea todo; PLACE permite mirar para
 * apuntar la preview; MANIPULATE reserva ambos sticks; HOLD permite
 * moverse y mirar, pero X se reserva para lanzar el objeto. */
#define TMOD_INPUT_NORMAL      0
#define TMOD_INPUT_MENU        1
#define TMOD_INPUT_PLACE       2
#define TMOD_INPUT_MANIPULATE  3
#define TMOD_INPUT_HOLD        4

void camera_init(camera_t *cam);
void camera_respawn(camera_t *cam);
void camera_set_controls_enabled(int enabled);
void camera_set_interaction_mode(int mode);
/* Resolucion unica de los modos del loop principal; tambien es reusable
 * en las pruebas host para verificar las transiciones de entrada. */
int camera_mode_for_state(int menu_open, int placing, int manipulating,
			  int held);
void camera_update(camera_t *cam, float dt, const mesh_t *world);
/* La version con colisionadores dinamicos se usa para que los objetos también
 * bloqueen al jugador y sirvan de superficie de apoyo. */
void camera_update_with_colliders(camera_t *cam, float dt, const mesh_t *world,
				  const collider_t *extra, int extra_count);

/* Modelos en mano: 1 pistola, 2 escopeta, 3 rifle, 4 lanzamisiles. */
void build_weapon(mesh_t *m, int type);

#endif /* TMOD_H */
