/* TMOD - Personajes low-poly, animacion e IA de los NPC. */

#include <math.h>
#include <tamtypes.h>
#include <math3d.h>

#include "actors.h"

#define NPC_SPEED     55.0f
#define PUNCH_RANGE   18.0f
#define PUNCH_TIME     0.35f
#define PUNCH_DELAY    0.9f
#define PUNCH_DAMAGE  10
#define STEP_UP        9.0f

enum { HAIR_BALD, HAIR_SHORT, HAIR_LONG, HAIR_TAIL };

typedef struct {
	float skin[3], hair[3];
	int style, beard, female;
} look_t;

#define PALE  {0.86f, 0.66f, 0.54f}
#define TAN   {0.74f, 0.55f, 0.40f}
#define DARK  {0.40f, 0.26f, 0.18f}
#define BLACK {0.07f, 0.06f, 0.05f}
#define BROWN {0.26f, 0.16f, 0.09f}
#define LIGHT {0.48f, 0.34f, 0.17f}
#define GRAY  {0.52f, 0.51f, 0.49f}

/* male01..male09, female01..04, female06, female07 */
static const look_t LOOKS[ACTOR_MODEL_COUNT] = {
	{DARK, BLACK, HAIR_SHORT, 0, 0}, {PALE, BROWN, HAIR_SHORT, 0, 0},
	{DARK, BLACK, HAIR_BALD,  1, 0}, {PALE, LIGHT, HAIR_SHORT, 0, 0},
	{PALE, BROWN, HAIR_BALD,  0, 0}, {TAN,  BLACK, HAIR_SHORT, 1, 0},
	{PALE, BROWN, HAIR_SHORT, 0, 0}, {PALE, LIGHT, HAIR_SHORT, 1, 0},
	{TAN,  GRAY,  HAIR_SHORT, 1, 0}, {PALE, BROWN, HAIR_LONG,  0, 1},
	{DARK, BLACK, HAIR_TAIL,  0, 1}, {TAN,  BLACK, HAIR_LONG,  0, 1},
	{TAN,  BROWN, HAIR_TAIL,  0, 1}, {PALE, LIGHT, HAIR_TAIL,  0, 1},
	{DARK, BLACK, HAIR_LONG,  0, 1}
};

typedef struct {
	const float *feet;
	const float *screen;
	float sy, cy, fs, fc;
	object_triangle_callback callback;
	void *user;
} draw_t;

/* Caja en coordenadas del cuerpo (frente = -Z), girada 'ang' en torno a
 * la altura 'pivot' (positivo = hacia delante). */
static void box(const draw_t *d, float x0, float y0, float z0,
		float x1, float y1, float z1, float pivot, float ang,
		const float *color)
{
	static const int face[6][4] = {
		{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1},
		{2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}
	};
	static const float shade[6] = {0.75f, 0.85f, 0.55f, 1.0f, 0.95f, 0.70f};
	float s = sinf(ang), c = cosf(ang);
	VECTOR v[8], col;
	int i;

	for (i = 0; i < 8; i++) {
		float x = (i & 4) ? x1 : x0;
		float y = ((i & 2) ? y1 : y0) - pivot;
		float z = (i & 1) ? z1 : z0;
		float ry = pivot + y * c - z * s;
		float rz = y * s + z * c;
		/* Caida del cuerpo entero alrededor de los pies. */
		float fy = ry * d->fc - rz * d->fs;
		float fz = ry * d->fs + rz * d->fc;

		v[i][0] = d->feet[0] + x * d->cy + fz * d->sy;
		v[i][1] = d->feet[1] + fy;
		v[i][2] = d->feet[2] - x * d->sy + fz * d->cy;
		v[i][3] = 1.0f;
	}
	for (i = 0; i < 6; i++) {
		const int *f = face[i];
		col[0] = color[0] * shade[i];
		col[1] = color[1] * shade[i];
		col[2] = color[2] * shade[i];
		col[3] = 1.0f;
		d->callback(d->screen, &v[f[0]], &v[f[1]], &v[f[2]], col, d->user);
		d->callback(d->screen, &v[f[0]], &v[f[2]], &v[f[3]], col, d->user);
	}
}

void actor_draw(const MATRIX screen, const float *feet, float yaw, int model,
		float phase, float walk, float punch, float fall, int armed,
		object_triangle_callback callback, void *user)
{
	static const float shirt[3] = {0.27f, 0.39f, 0.55f};
	static const float pants[3] = {0.18f, 0.27f, 0.40f};
	static const float boots[3] = {0.20f, 0.14f, 0.10f};
	static const float eyes[3] = {0.08f, 0.07f, 0.07f};
	static const float lips[3] = {0.55f, 0.28f, 0.26f};
	static const float metal[3] = {0.12f, 0.12f, 0.13f};
	const look_t *k = &LOOKS[model];
	draw_t d = { feet, screen, sinf(yaw), cosf(yaw), sinf(fall), cosf(fall),
		     callback, user };
	float swing = sinf(phase) * 0.65f * walk;
	float w = k->female ? 3.6f : 4.4f;	/* medio ancho del torso */
	float hit = punch > 0.0f ? sinf(punch / PUNCH_TIME * 3.14159265f) : 0.0f;
	int side;

	for (side = -1; side <= 1; side += 2) {
		float x = side * 2.0f;
		float leg = swing * side;
		float arm = -swing * side * 0.8f;
		float ax = side * (w + 1.3f);

		box(&d, x - 1.6f, 2.5f, -1.7f, x + 1.6f, 15.0f, 1.7f,
		    15.0f, leg, pants);
		box(&d, x - 1.7f, 0.0f, -2.8f, x + 1.7f, 2.5f, 1.8f,
		    15.0f, leg, boots);
		if (side > 0) {
			arm += hit * 1.55f;
			if (armed) arm = 1.45f;
		}
		box(&d, ax - 1.2f, 18.5f, -1.3f, ax + 1.2f, 26.5f, 1.3f,
		    25.5f, arm, shirt);
		box(&d, ax - 1.0f, 14.5f, -1.0f, ax + 1.0f, 18.5f, 1.0f,
		    25.5f, arm, k->skin);
		if (side > 0 && armed)
			box(&d, ax - 0.6f, 10.0f, -1.2f, ax + 0.6f, 15.0f, 0.8f,
			    25.5f, arm, metal);
	}

	box(&d, -w, 15.0f, -2.2f, w, 26.5f, 2.2f, 0, 0, shirt);
	box(&d, -1.3f, 26.5f, -1.2f, 1.3f, 27.5f, 1.2f, 0, 0, k->skin);
	box(&d, -2.8f, 27.5f, -2.7f, 2.8f, 33.5f, 2.7f, 0, 0, k->skin);
	/* Cara */
	box(&d, -1.8f, 30.8f, -2.95f, -0.7f, 31.6f, -2.7f, 0, 0, eyes);
	box(&d,  0.7f, 30.8f, -2.95f,  1.8f, 31.6f, -2.7f, 0, 0, eyes);
	box(&d, -0.5f, 29.4f, -3.3f,  0.5f, 30.7f, -2.7f, 0, 0, k->skin);
	box(&d, -1.2f, 28.5f, -2.95f, 1.2f, 29.0f, -2.7f, 0, 0,
	    k->female ? lips : eyes);
	if (k->beard)
		box(&d, -2.0f, 27.3f, -2.85f, 2.0f, 28.4f, -1.5f, 0, 0, k->hair);
	/* Pelo */
	if (k->style == HAIR_BALD) {
		box(&d, -3.0f, 29.5f, 1.0f, 3.0f, 31.5f, 3.0f, 0, 0, k->hair);
		return;
	}
	box(&d, -3.0f, 32.6f, -2.9f, 3.0f, 34.2f, 3.0f, 0, 0, k->hair);
	box(&d, -3.0f, 29.5f, 1.8f, 3.0f, 32.6f, 3.0f, 0, 0, k->hair);
	if (k->style == HAIR_LONG) {
		box(&d, -3.3f, 26.0f, 0.0f, -2.8f, 32.6f, 3.0f, 0, 0, k->hair);
		box(&d,  2.8f, 26.0f, 0.0f,  3.3f, 32.6f, 3.0f, 0, 0, k->hair);
		box(&d, -3.0f, 25.0f, 2.2f,  3.0f, 29.5f, 3.3f, 0, 0, k->hair);
	} else if (k->style == HAIR_TAIL) {
		box(&d, -1.0f, 26.0f, 3.0f, 1.0f, 31.5f, 4.4f, 0, 0, k->hair);
	}
}

void actors_init(actor_world_t *a)
{
	int i;

	for (i = 0; i < NPC_MAX; i++) a->npc[i].active = 0;
}

int actors_count(const actor_world_t *a)
{
	int i, n = 0;

	for (i = 0; i < NPC_MAX; i++) n += a->npc[i].active;
	return n;
}

int actors_spawn(actor_world_t *a, int model, int hostile, const camera_t *cam)
{
	float limit = TMOD_MAP_HALF - 30.0f;
	int i;

	for (i = 0; i < NPC_MAX; i++) {
		npc_t *n = &a->npc[i];
		if (n->active) continue;
		n->active = 1;
		n->model = model;
		n->hostile = hostile;
		n->health = 100;
		n->pos[0] = cam->pos[0] - sinf(cam->yaw) * 70.0f;
		n->pos[1] = cam->pos[1] - TMOD_EYE_HEIGHT;
		n->pos[2] = cam->pos[2] - cosf(cam->yaw) * 70.0f;
		if (n->pos[0] > limit) n->pos[0] = limit;
		if (n->pos[0] < -limit) n->pos[0] = -limit;
		if (n->pos[2] > limit) n->pos[2] = limit;
		if (n->pos[2] < -limit) n->pos[2] = -limit;
		n->yaw = cam->yaw + 3.14159265f;
		n->vy = n->phase = n->walk = n->punch = n->dead = 0.0f;
		n->cooldown = 1.0f;
		return 1;
	}
	return 0;
}

void actor_bounds(const npc_t *n, collider_t *out)
{
	out->x0 = n->pos[0] - ACTOR_RADIUS;
	out->x1 = n->pos[0] + ACTOR_RADIUS;
	out->y0 = n->pos[1];
	out->y1 = n->pos[1] + ACTOR_HEIGHT;
	out->z0 = n->pos[2] - ACTOR_RADIUS;
	out->z1 = n->pos[2] + ACTOR_RADIUS;
}

void actor_damage(npc_t *n, int damage)
{
	if (!n->active || n->health <= 0) return;
	n->health -= damage;
	if (n->health <= 0) {
		n->health = 0;
		n->dead = 3.0f;
	}
}

static int overlaps(const collider_t *c, float x, float z)
{
	return x + ACTOR_RADIUS > c->x0 && x - ACTOR_RADIUS < c->x1 &&
	       z + ACTOR_RADIUS > c->z0 && z - ACTOR_RADIUS < c->z1;
}

static int blocked(const npc_t *n, float x, float z, const collider_t *list,
		   int count)
{
	int i;

	for (i = 0; i < count; i++)
		if (overlaps(&list[i], x, z) && list[i].y1 > n->pos[1] + STEP_UP &&
		    list[i].y0 < n->pos[1] + ACTOR_HEIGHT)
			return 1;
	return 0;
}

static float ground(const npc_t *n, float best, const collider_t *list,
		    int count)
{
	int i;

	for (i = 0; i < count; i++)
		if (overlaps(&list[i], n->pos[0], n->pos[2]) &&
		    list[i].y1 > best && list[i].y1 <= n->pos[1] + STEP_UP)
			best = list[i].y1;
	return best;
}

static float dist_xz(const float *a, float x, float z)
{
	return sqrtf((a[0] - x) * (a[0] - x) + (a[2] - z) * (a[2] - z));
}

void actors_update(actor_world_t *a, const camera_t *cam, int *player_health,
		   const mesh_t *map, const collider_t *extra, int extra_count,
		   float dt)
{
	float feet = cam->pos[1] - TMOD_EYE_HEIGHT;
	int i, j;

	for (i = 0; i < NPC_MAX; i++) {
		npc_t *n = &a->npc[i];
		npc_t *enemy = 0;
		float tx = 0.0f, ty = 0.0f, tz = 0.0f, dist = 1e9f, floor_y;
		int has_target = 0, attack = 0;

		if (!n->active) continue;
		if (n->health <= 0) {
			n->dead -= dt;
			if (n->dead <= 0.0f) n->active = 0;
			continue;
		}
		if (n->cooldown > 0.0f) n->cooldown -= dt;
		if (n->punch > 0.0f) n->punch -= dt;

		/* Enemigo: jugador o amigo mas cercano. Amigo: enemigo cercano. */
		if (n->hostile && *player_health > 0) {
			tx = cam->pos[0]; ty = feet; tz = cam->pos[2];
			dist = dist_xz(n->pos, tx, tz);
			has_target = attack = 1;
		}
		for (j = 0; j < NPC_MAX; j++) {
			npc_t *o = &a->npc[j];
			float len;
			if (!o->active || o->health <= 0 || o->hostile == n->hostile)
				continue;
			len = dist_xz(n->pos, o->pos[0], o->pos[2]);
			if (len >= dist || (!n->hostile && len > 250.0f)) continue;
			dist = len;
			enemy = o;
			tx = o->pos[0]; ty = o->pos[1]; tz = o->pos[2];
			has_target = attack = 1;
		}
		if (!has_target && !n->hostile) {
			tx = cam->pos[0]; ty = feet; tz = cam->pos[2];
			dist = dist_xz(n->pos, tx, tz);
			has_target = 1;
		}

		n->walk = 0.0f;
		if (has_target && dist > 0.01f) {
			float stop = attack ? PUNCH_RANGE - 3.0f : 45.0f;

			/* Distancia "cuadrada", como las cajas de colision: evita que
			 * un NPC en diagonal se meta dentro del jugador. */
			float reach = fmaxf(fabsf(n->pos[0] - tx), fabsf(n->pos[2] - tz));

			n->yaw = atan2f(n->pos[0] - tx, n->pos[2] - tz);
			if (reach > stop) {
				float step = NPC_SPEED * dt / dist;
				float nx = n->pos[0] + (tx - n->pos[0]) * step;
				float nz = n->pos[2] + (tz - n->pos[2]) * step;

				if (!blocked(n, nx, n->pos[2], map->colliders,
					     map->collider_count) &&
				    !blocked(n, nx, n->pos[2], extra, extra_count))
					n->pos[0] = nx;
				if (!blocked(n, n->pos[0], nz, map->colliders,
					     map->collider_count) &&
				    !blocked(n, n->pos[0], nz, extra, extra_count))
					n->pos[2] = nz;
				n->walk = 1.0f;
				n->phase += dt * 9.0f;
			}
			if (attack && reach <= PUNCH_RANGE && n->cooldown <= 0.0f &&
			    fabsf(ty - n->pos[1]) < 25.0f) {
				n->cooldown = PUNCH_DELAY;
				n->punch = PUNCH_TIME;
				if (enemy) {
					actor_damage(enemy, PUNCH_DAMAGE);
				} else {
					*player_health -= PUNCH_DAMAGE;
					if (*player_health < 0) *player_health = 0;
				}
			}
		}

		/* Separacion entre NPC para que no se solapen. */
		for (j = 0; j < NPC_MAX; j++) {
			npc_t *o = &a->npc[j];
			float len, nx, nz;
			if (j == i || !o->active || o->health <= 0) continue;
			len = dist_xz(n->pos, o->pos[0], o->pos[2]);
			if (len >= ACTOR_RADIUS * 2.0f || len < 0.01f) continue;
			nx = n->pos[0] + (n->pos[0] - o->pos[0]) / len * 30.0f * dt;
			nz = n->pos[2] + (n->pos[2] - o->pos[2]) / len * 30.0f * dt;
			if (!blocked(n, nx, nz, map->colliders, map->collider_count)) {
				n->pos[0] = nx;
				n->pos[2] = nz;
			}
		}

		floor_y = ground(n, 0.0f, map->colliders, map->collider_count);
		floor_y = ground(n, floor_y, extra, extra_count);
		n->vy -= 420.0f * dt;
		n->pos[1] += n->vy * dt;
		if (n->pos[1] <= floor_y) {
			n->pos[1] = floor_y;
			n->vy = 0.0f;
		}
	}
}

void actors_render(const actor_world_t *a, const MATRIX screen,
		   object_triangle_callback callback, void *user)
{
	static const float green[3] = {0.10f, 0.85f, 0.20f};
	static const float red[3] = {0.90f, 0.10f, 0.08f};
	int i;

	for (i = 0; i < NPC_MAX; i++) {
		const npc_t *n = &a->npc[i];
		float fall = 0.0f;

		if (!n->active) continue;
		if (n->health <= 0) {
			fall = (3.0f - n->dead) * 4.0f;
			if (fall > 1.5f) fall = 1.5f;
		}
		actor_draw(screen, n->pos, n->yaw, n->model, n->phase, n->walk,
			   n->punch, fall, 0, callback, user);
		if (n->health > 0) {
			/* Barra de vida: verde amigo, roja enemigo. */
			draw_t d = { n->pos, screen, sinf(n->yaw), cosf(n->yaw),
				     0.0f, 1.0f, callback, user };
			float half = 5.0f * n->health / 100.0f;
			box(&d, -half, 37.0f, -0.3f, half, 38.2f, 0.3f, 0, 0,
			    n->hostile ? red : green);
		}
	}
}
