/* TMOD - Personajes (jugador y NPC). */
#ifndef TMOD_ACTORS_H
#define TMOD_ACTORS_H

#include "objects.h"

#define ACTOR_MODEL_COUNT 15
#define ACTOR_DEFAULT      6	/* male07 */
#define NPC_MAX            6
#define ACTOR_HEIGHT      34.0f
#define ACTOR_RADIUS       6.0f

typedef struct {
	int active, model, hostile, health;
	float pos[3];		/* pies */
	float yaw, vy, phase, walk, punch, cooldown, dead;
} npc_t;

typedef struct actor_world {
	npc_t npc[NPC_MAX];
} actor_world_t;

void actors_init(actor_world_t *a);
int actors_count(const actor_world_t *a);
/* Crea un NPC delante del jugador. Devuelve 0 si no hay hueco. */
int actors_spawn(actor_world_t *a, int model, int hostile, const camera_t *cam);
void actors_update(actor_world_t *a, const camera_t *cam, int *player_health,
		   const mesh_t *map, const collider_t *extra, int extra_count,
		   float dt);
void actor_bounds(const npc_t *n, collider_t *out);
void actor_damage(npc_t *n, int damage);
void actor_draw(const MATRIX screen, const float *feet, float yaw, int model,
		float phase, float walk, float punch, float fall, int armed,
		object_triangle_callback callback, void *user);
void actors_render(const actor_world_t *a, const MATRIX screen,
		   object_triangle_callback callback, void *user);

#endif /* TMOD_ACTORS_H */
