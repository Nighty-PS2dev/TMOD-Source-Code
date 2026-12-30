/*
 * TMOD - Objetos dinamicos, menu y physics gun
 */
#ifndef TMOD_OBJECTS_H
#define TMOD_OBJECTS_H

#include "tmod.h"

#define OBJECT_TYPE_COUNT   15
#define OBJECT_MAX_INSTANCES 32
/* Los modelos se dibujan en unidades locales pequeñas; el mundo y el
 * jugador usan unidades mucho mayores. */
#define OBJECT_SCALE        5.0f

typedef struct {
	const char *name;
	mesh_t mesh;                 /* mesh local compartido por instancias */
	collider_t bounds;           /* AABB local real, ya escalado */
	VECTOR icon;                 /* color para el menu */
} object_type_t;

typedef enum {
	OBJECT_FREE = 0,
	OBJECT_HELD = 1,
	OBJECT_SUSPENDED = 2
} object_state_t;

typedef struct {
	int active;
	int type;
	VECTOR pos;                  /* centro del objeto en el mundo */
	VECTOR rot;                  /* pitch, yaw, roll en radianes */
	VECTOR vel;                  /* velocidad lineal, unidades/s */
	VECTOR angular_vel;          /* velocidad angular, radianes/s */
	VECTOR settle_rot;           /* orientacion objetivo al posarse */
	object_state_t state;
	int highlighted;
	float hold_distance;
	MATRIX model;
	MATRIX screen;
	collider_t world_bounds;     /* AABB conservador de la caja rotada */
	int grounded;                /* hay contacto con una superficie */
	int settled;                 /* ya apoyo una cara completa yreposo */
	int settling;                /* se esta acomodando tras tocar una esquina */
} object_instance_t;

typedef struct {
	object_type_t types[OBJECT_TYPE_COUNT];
	object_instance_t instances[OBJECT_MAX_INSTANCES];
	int count;                   /* cantidad de instancias activas */
	int held;                    /* indice retenido con R2, -1 si none */
	int target;                  /* indice bajo el rayo, -1 si none */
	float target_distance;
	int manipulating;
	int manipulate_index;
	int manipulate_previous_state;
	int ray_active;
	VECTOR ray_point;
	int r2_lock;                 /* evita regrabar tras R3 o un lanzamiento */
} object_world_t;

typedef struct {
	int open;
	int selected;
	int placing;                 /* primer X eligio; segundo X coloca */
	int placement_visible;       /* hay un punto de apoyo para la ghost */
	int placement_valid;         /* el punto ademas esta libre */
	VECTOR placement_pos;        /* centro donde aparecera el objeto */
	int tab;                     /* MENU_TAB_* */
	int npc_model, npc_hostile;
	int player_model, player_cursor;
	struct actor_world *actors;  /* destino de los NPC creados */
} object_menu_t;

#define MENU_TAB_OBJECTS 0
#define MENU_TAB_NPC     1
#define MENU_TAB_PLAYER  2
#define MENU_TAB_COUNT   3

/* Callback usado por el renderizador propio de main.c. MATRIX y VECTOR
 * son arreglos de ps2sdk; el callback recibe punteros a esos arreglos. */
typedef void (*object_triangle_callback)(const MATRIX screen,
		const VECTOR *a, const VECTOR *b, const VECTOR *c,
		VECTOR col, void *user);

/* object_models.c */
void object_model_build(object_type_t *type, int index);

/* objects.c */
void objects_init(object_world_t *world);
int objects_spawn(object_world_t *world, int type, const VECTOR *center);
void objects_sync(object_world_t *world);
int objects_collision_list(object_world_t *world, collider_t *out, int max_out);
void objects_update(object_world_t *world, camera_t *cam, const mesh_t *map,
		    float dt, int input_enabled);
void objects_collide_player(object_world_t *world, camera_t *cam);
void objects_render(object_world_t *world, MATRIX world_view,
		    MATRIX view_screen, object_triangle_callback callback,
		    void *user);
void objects_render_preview(object_world_t *world, const object_menu_t *menu,
			    MATRIX world_view, MATRIX view_screen,
			    object_triangle_callback callback, void *user);
int objects_compute_placement(object_world_t *world, object_menu_t *menu,
			      camera_t *cam, const mesh_t *map);
qword_t *objects_draw_overlay(qword_t *q, int context, object_world_t *world,
			  const object_menu_t *menu, const MATRIX local_screen,
			  int screen_w, int screen_h);

#endif /* TMOD_OBJECTS_H */
