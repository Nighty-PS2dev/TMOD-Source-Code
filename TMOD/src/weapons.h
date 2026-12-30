/* TMOD - Vida del jugador, armas, proyectiles, particulas y marcas. */
#ifndef TMOD_WEAPONS_H
#define TMOD_WEAPONS_H

#include "objects.h"
#include "actors.h"

enum {
	WEAPON_GRAVITY, WEAPON_PISTOL, WEAPON_SHOTGUN, WEAPON_RIFLE,
	WEAPON_ROCKET, WEAPON_COUNT
};

#define PLAYER_MAX_HEALTH 100
#define MAX_PARTICLES     96
#define MAX_HOLES         40
#define MAX_ROCKETS       4

typedef struct {
	float pos[3], vel[3], color[3];
	float life, size;
} particle_t;

typedef struct {
	float pos[3], normal[3];
	float size;
} hole_t;

typedef struct {
	float pos[3], vel[3];
	float life;
} rocket_t;

typedef struct {
	int health;
	int current;
	int ammo[WEAPON_COUNT];
	float cooldown, reload, recoil;
	int aiming;
	particle_t particles[MAX_PARTICLES];
	hole_t holes[MAX_HOLES];
	rocket_t rockets[MAX_ROCKETS];
	int next_particle, next_hole, hole_count;
	actor_world_t *actors;	/* NPC que reciben dano; puede ser NULL */
} combat_t;

void combat_init(combat_t *c);
void combat_respawn(combat_t *c);
int weapon_capacity(int weapon);
const char *weapon_name(int weapon);
/* input_enabled=0 (menu o muerto) solo avanza proyectiles y particulas. */
void combat_update(combat_t *c, camera_t *cam, const mesh_t *map,
		   object_world_t *world, float dt, int input_enabled);
/* Empuja los objetos libres contra los que camina el jugador. */
void combat_push_objects(object_world_t *world, const camera_t *cam);
void combat_render(const combat_t *c, const camera_t *cam, const MATRIX screen,
		   object_triangle_callback callback, void *user);

#endif /* TMOD_WEAPONS_H */
