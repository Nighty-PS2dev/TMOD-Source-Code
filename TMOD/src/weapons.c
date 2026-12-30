/* TMOD - Armas hitscan, lanzamisiles, particulas y agujeros de bala. */

#include <math.h>
#include <tamtypes.h>
#include <math3d.h>

#include "weapons.h"

#define BULLET_RANGE   900.0f
#define BLAST_RADIUS    90.0f
#define BLAST_DAMAGE   140.0f
#define ROCKET_SPEED   280.0f

typedef struct {
	const char *name;
	int capacity, pellets, automatic;
	float delay, reload, spread, recoil, impulse;
} weapon_info_t;

static const weapon_info_t INFO[WEAPON_COUNT] = {
	{"GRAVITY",      0, 0, 0, 0.00f, 0.0f, 0.000f, 0.000f,  0.0f},
	{"PISTOLA",     12, 1, 0, 0.22f, 1.0f, 0.012f, 0.025f, 35.0f},
	{"ESCOPETA",     6, 8, 0, 0.75f, 1.8f, 0.075f, 0.075f, 18.0f},
	{"RIFLE",       30, 1, 1, 0.10f, 1.6f, 0.028f, 0.016f, 28.0f},
	{"LANZAMISILES", 1, 0, 0, 0.90f, 1.8f, 0.000f, 0.090f,  0.0f}
};

int weapon_capacity(int weapon) { return INFO[weapon].capacity; }
const char *weapon_name(int weapon) { return INFO[weapon].name; }

static unsigned int seed = 12345u;

/* Aleatorio uniforme en [-1, 1]. */
static float rnd(void)
{
	seed = seed * 1103515245u + 12345u;
	return (float)((seed >> 16) & 0x7fff) / 16383.5f - 1.0f;
}

void combat_respawn(combat_t *c)
{
	int i;

	c->health = PLAYER_MAX_HEALTH;
	for (i = 0; i < WEAPON_COUNT; i++) c->ammo[i] = INFO[i].capacity;
	for (i = 0; i < MAX_ROCKETS; i++) c->rockets[i].life = 0.0f;
	c->cooldown = c->reload = c->recoil = 0.0f;
	c->aiming = 0;
}

void combat_init(combat_t *c)
{
	int i;

	for (i = 0; i < MAX_PARTICLES; i++) c->particles[i].life = 0.0f;
	c->next_particle = c->next_hole = c->hole_count = 0;
	c->current = WEAPON_GRAVITY;
	c->actors = 0;
	combat_respawn(c);
}

static void burst(combat_t *c, const float *pos, int count, float speed,
		  float life, float size, float r, float g, float b)
{
	int i, k;

	for (i = 0; i < count; i++) {
		particle_t *p = &c->particles[c->next_particle];
		c->next_particle = (c->next_particle + 1) % MAX_PARTICLES;
		for (k = 0; k < 3; k++) {
			p->pos[k] = pos[k];
			p->vel[k] = rnd() * speed;
		}
		p->color[0] = r; p->color[1] = g; p->color[2] = b;
		p->life = life * (0.75f + 0.25f * rnd());
		p->size = size;
	}
}

static void add_hole(combat_t *c, const float *pos, const float *normal,
		     float size)
{
	hole_t *h = &c->holes[c->next_hole];
	int k;

	c->next_hole = (c->next_hole + 1) % MAX_HOLES;
	if (c->hole_count < MAX_HOLES) c->hole_count++;
	for (k = 0; k < 3; k++) {
		h->pos[k] = pos[k] + normal[k] * 0.25f;
		h->normal[k] = normal[k];
	}
	h->size = size;
}

static int ray_box(const float *o, const float *d, const collider_t *box,
		   float *t_hit, int *axis_hit)
{
	float lo[3] = { box->x0, box->y0, box->z0 };
	float hi[3] = { box->x1, box->y1, box->z1 };
	float tmin = 0.0f, tmax = *t_hit;
	int axis = -1, i;

	for (i = 0; i < 3; i++) {
		float a, b, swap;
		if (fabsf(d[i]) < 0.000001f) {
			if (o[i] < lo[i] || o[i] > hi[i]) return 0;
			continue;
		}
		a = (lo[i] - o[i]) / d[i];
		b = (hi[i] - o[i]) / d[i];
		if (a > b) { swap = a; a = b; b = swap; }
		if (a > tmin) { tmin = a; axis = i; }
		if (b < tmax) tmax = b;
		if (tmin > tmax) return 0;
	}
	if (axis < 0) return 0;
	*t_hit = tmin;
	*axis_hit = axis;
	return 1;
}

/* Primer impacto contra suelo, mapa u objetos dentro de 'range'. */
static int trace(const mesh_t *map, const object_world_t *world,
		 const float *o, const float *d, float range,
		 float *hit, float *normal, int *object)
{
	float t = range;
	int axis = -1, i, k;

	*object = -1;
	if (d[1] < -0.000001f && -o[1] / d[1] < t && -o[1] / d[1] >= 0.0f) {
		t = -o[1] / d[1];
		axis = 1;
	}
	for (i = 0; map && i < map->collider_count; i++)
		ray_box(o, d, &map->colliders[i], &t, &axis);
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		if (!world->instances[i].active) continue;
		if (ray_box(o, d, &world->instances[i].world_bounds, &t, &axis))
			*object = i;
	}
	if (axis < 0) return 0;
	for (k = 0; k < 3; k++) {
		hit[k] = o[k] + d[k] * t;
		normal[k] = 0.0f;
	}
	normal[axis] = d[axis] > 0.0f ? -1.0f : 1.0f;
	return 1;
}

/* NPC vivo mas cercano dentro de 'range' (que se acorta al impactar). */
static npc_t *npc_trace(actor_world_t *a, const float *o, const float *d,
			float *range)
{
	npc_t *best = 0;
	int i, axis;

	for (i = 0; a && i < NPC_MAX; i++) {
		collider_t box;
		if (!a->npc[i].active || a->npc[i].health <= 0) continue;
		actor_bounds(&a->npc[i], &box);
		if (ray_box(o, d, &box, range, &axis)) best = &a->npc[i];
	}
	return best;
}

static float point_dist(const float *a, const float *b)
{
	float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];

	return sqrtf(x * x + y * y + z * z);
}

static void push_instance(object_instance_t *obj, float x, float y, float z)
{
	if (!obj->active || obj->state != OBJECT_FREE) return;
	obj->vel[0] += x;
	obj->vel[1] += y;
	obj->vel[2] += z;
	obj->settled = 0;
}

static void explode(combat_t *c, camera_t *cam, object_world_t *world,
		    const float *pos)
{
	float d[3], dist;
	int i, k;

	burst(c, pos, 24, 90.0f, 0.55f, 4.0f, 1.0f, 0.50f, 0.05f);
	burst(c, pos, 12, 50.0f, 0.90f, 6.0f, 0.35f, 0.35f, 0.35f);
	burst(c, pos, 8, 130.0f, 0.35f, 2.0f, 1.0f, 0.90f, 0.40f);

	/* Distancia al centro del cuerpo del jugador. */
	for (k = 0; k < 3; k++) d[k] = cam->pos[k] - pos[k];
	d[1] -= TMOD_EYE_HEIGHT * 0.5f;
	dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
	if (dist < BLAST_RADIUS && c->health > 0) {
		c->health -= (int)(BLAST_DAMAGE * (1.0f - dist / BLAST_RADIUS));
		if (c->health < 0) c->health = 0;
	}

	for (i = 0; c->actors && i < NPC_MAX; i++) {
		npc_t *n = &c->actors->npc[i];
		float center[3] = { n->pos[0], n->pos[1] + 17.0f, n->pos[2] };

		dist = point_dist(center, pos);
		if (n->active && dist < BLAST_RADIUS)
			actor_damage(n, (int)(BLAST_DAMAGE *
					      (1.0f - dist / BLAST_RADIUS)));
	}

	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		float force;
		if (!obj->active) continue;
		for (k = 0; k < 3; k++) d[k] = obj->pos[k] - pos[k];
		dist = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
		if (dist >= BLAST_RADIUS) continue;
		if (dist < 1.0f) dist = 1.0f;
		force = 220.0f * (1.0f - dist / BLAST_RADIUS) / dist;
		push_instance(obj, d[0] * force, d[1] * force + 90.0f, d[2] * force);
	}
}

static void fire(combat_t *c, camera_t *cam, const mesh_t *map,
		 object_world_t *world)
{
	const weapon_info_t *w = &INFO[c->current];
	float cp = cosf(cam->pitch), sp = sinf(cam->pitch);
	float sy = sinf(cam->yaw), cy = cosf(cam->yaw);
	float fwd[3] = { -sy * cp, sp, -cy * cp };
	float right[3] = { cy, 0.0f, -sy };
	float o[3] = { cam->pos[0], cam->pos[1], cam->pos[2] };
	float muzzle[3];
	float side = c->aiming ? 0.0f : 4.0f;
	float spread = w->spread * (c->aiming ? 0.4f : 1.0f);
	int i, k;

	c->ammo[c->current]--;
	c->cooldown = w->delay;
	for (k = 0; k < 3; k++) muzzle[k] = o[k] + fwd[k] * 14.0f + right[k] * side;
	muzzle[1] -= 3.5f;
	burst(c, muzzle, 3, 8.0f, 0.06f, 0.8f, 1.0f, 0.75f, 0.15f);

	if (c->current == WEAPON_ROCKET) {
		for (i = 0; i < MAX_ROCKETS; i++) {
			rocket_t *r = &c->rockets[i];
			if (r->life > 0.0f) continue;
			/* Sale desde el ojo para no atravesar paredes cercanas. */
			for (k = 0; k < 3; k++) {
				r->pos[k] = o[k];
				r->vel[k] = fwd[k] * ROCKET_SPEED;
			}
			r->life = 4.0f;
			break;
		}
	}

	for (i = 0; i < w->pellets; i++) {
		float d[3], hit[3], normal[3], len;
		int object, solid;
		npc_t *npc;

		for (k = 0; k < 3; k++) d[k] = fwd[k] + rnd() * spread;
		len = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
		for (k = 0; k < 3; k++) d[k] /= len;
		solid = trace(map, world, o, d, BULLET_RANGE, hit, normal, &object);
		len = solid ? point_dist(o, hit) : BULLET_RANGE;
		npc = npc_trace(c->actors, o, d, &len);
		if (npc) {
			actor_damage(npc, c->current == WEAPON_SHOTGUN ? 12 :
				     c->current == WEAPON_PISTOL ? 25 : 15);
			for (k = 0; k < 3; k++) hit[k] = o[k] + d[k] * len;
			burst(c, hit, 3, 20.0f, 0.3f, 0.8f, 0.7f, 0.02f, 0.02f);
			continue;
		}
		if (!solid) continue;
		burst(c, hit, w->pellets > 1 ? 2 : 5, 25.0f, 0.3f, 0.7f,
		      1.0f, 0.65f, 0.20f);
		if (object >= 0)
			push_instance(&world->instances[object], d[0] * w->impulse,
				      d[1] * w->impulse + 4.0f, d[2] * w->impulse);
		else
			add_hole(c, hit, normal, 0.9f);
	}

	/* Retroceso: sube la mira y desplaza el arma. */
	cam->pitch += w->recoil * (c->aiming ? 0.6f : 1.0f);
	if (cam->pitch > 1.45f) cam->pitch = 1.45f;
	c->recoil = 1.0f;
}

static void update_weapon(combat_t *c, camera_t *cam, const mesh_t *map,
			  object_world_t *world, float dt)
{
	const weapon_info_t *w;
	unsigned short down = cam->buttons_down, pressed = cam->buttons_pressed;
	int step = 0, trigger;

	if (!world->manipulating) {
		if (pressed & TMOD_PAD_R1) step = 1;
		if (pressed & TMOD_PAD_L1) step = WEAPON_COUNT - 1;
	}
	if (step) {
		c->current = (c->current + step) % WEAPON_COUNT;
		c->reload = 0.0f;
		c->cooldown = 0.25f;
	}
	if (c->current == WEAPON_GRAVITY) {
		c->aiming = 0;
		return;
	}
	w = &INFO[c->current];
	c->aiming = (down & TMOD_PAD_L2) != 0;

	if (c->reload > 0.0f) {
		c->reload -= dt;
		if (c->reload <= 0.0f) {
			c->reload = 0.0f;
			c->ammo[c->current] = w->capacity;
		}
		return;
	}
	if (((pressed & TMOD_PAD_SQUARE) && c->ammo[c->current] < w->capacity) ||
	    c->ammo[c->current] <= 0) {
		c->reload = w->reload;
		return;
	}
	trigger = ((w->automatic ? down : pressed) & TMOD_PAD_R2) != 0;
	if (trigger && c->cooldown <= 0.0f)
		fire(c, cam, map, world);
}

void combat_update(combat_t *c, camera_t *cam, const mesh_t *map,
		   object_world_t *world, float dt, int input_enabled)
{
	int i, k;

	if (c->cooldown > 0.0f) c->cooldown -= dt;
	c->recoil -= dt * 7.0f;
	if (c->recoil < 0.0f) c->recoil = 0.0f;

	if (input_enabled) update_weapon(c, cam, map, world, dt);
	else c->aiming = 0;

	for (i = 0; i < MAX_ROCKETS; i++) {
		rocket_t *r = &c->rockets[i];
		float d[3], hit[3], normal[3];
		float step = ROCKET_SPEED * dt;
		int object;

		if (r->life <= 0.0f) continue;
		r->life -= dt;
		for (k = 0; k < 3; k++) d[k] = r->vel[k] / ROCKET_SPEED;
		{
			float len = step;
			if (npc_trace(c->actors, r->pos, d, &len)) {
				r->life = 0.0f;
				for (k = 0; k < 3; k++) hit[k] = r->pos[k] + d[k] * len;
				explode(c, cam, world, hit);
				continue;
			}
		}
		if (trace(map, world, r->pos, d, step, hit, normal, &object)) {
			r->life = 0.0f;
			for (k = 0; k < 3; k++) hit[k] += normal[k] * 0.5f;
			explode(c, cam, world, hit);
			if (object < 0) add_hole(c, hit, normal, 9.0f);
			continue;
		}
		for (k = 0; k < 3; k++) r->pos[k] += d[k] * step;
		burst(c, r->pos, 1, 6.0f, 0.3f, 1.8f, 0.55f, 0.55f, 0.55f);
		if (r->life <= 0.0f) explode(c, cam, world, r->pos);
	}

	for (i = 0; i < MAX_PARTICLES; i++) {
		particle_t *p = &c->particles[i];
		if (p->life <= 0.0f) continue;
		p->life -= dt;
		p->vel[1] -= 60.0f * dt;
		for (k = 0; k < 3; k++) p->pos[k] += p->vel[k] * dt;
	}
}

void combat_push_objects(object_world_t *world, const camera_t *cam)
{
	float feet = cam->pos[1] - TMOD_EYE_HEIGHT;
	float x = cam->pos[0], z = cam->pos[2];
	float reach = 8.0f; /* radio del jugador (7) + margen */
	int i;

	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		const collider_t *b = &obj->world_bounds;
		float dx, dz;

		if (!obj->active || obj->state != OBJECT_FREE) continue;
		if (x + reach <= b->x0 || x - reach >= b->x1 ||
		    z + reach <= b->z0 || z - reach >= b->z1) continue;
		if (b->y1 <= feet + 1.0f || b->y0 >= feet + 34.0f) continue;
		dx = obj->pos[0] - x;
		dz = obj->pos[2] - z;
		if (cam->velocity[0] * dx + cam->velocity[2] * dz <= 0.0f) continue;
		obj->vel[0] = cam->velocity[0] * 0.8f;
		obj->vel[2] = cam->velocity[2] * 0.8f;
		obj->settled = 0;
	}
}

/* Cuadrado centrado en p, con semiejes a y b. */
static void quad(const float *p, const float *a, const float *b,
		 const float *color, const MATRIX screen,
		 object_triangle_callback callback, void *user)
{
	VECTOR v[4], col;
	int i, k;

	for (i = 0; i < 4; i++) {
		float sa = (i == 1 || i == 2) ? 1.0f : -1.0f;
		float sb = i >= 2 ? 1.0f : -1.0f;
		for (k = 0; k < 3; k++) v[i][k] = p[k] + a[k] * sa + b[k] * sb;
		v[i][3] = 1.0f;
	}
	col[0] = color[0]; col[1] = color[1]; col[2] = color[2]; col[3] = 1.0f;
	callback(screen, &v[0], &v[1], &v[2], col, user);
	callback(screen, &v[0], &v[2], &v[3], col, user);
}

void combat_render(const combat_t *c, const camera_t *cam, const MATRIX screen,
		   object_triangle_callback callback, void *user)
{
	static const float black[3] = { 0.05f, 0.05f, 0.05f };
	static const float orange[3] = { 1.0f, 0.45f, 0.05f };
	float sy = sinf(cam->yaw), cy = cosf(cam->yaw);
	float sp = sinf(cam->pitch), cp = cosf(cam->pitch);
	float right[3] = { cy, 0.0f, -sy };
	float up[3] = { sy * sp, cp, cy * sp };
	int i, k;

	for (i = 0; i < c->hole_count; i++) {
		const hole_t *h = &c->holes[i];
		float a[3] = { 0.0f, 0.0f, 0.0f }, b[3] = { 0.0f, 0.0f, 0.0f };
		int axis = h->normal[0] != 0.0f ? 0 : (h->normal[1] != 0.0f ? 1 : 2);
		a[(axis + 1) % 3] = h->size;
		b[(axis + 2) % 3] = h->size;
		quad(h->pos, a, b, black, screen, callback, user);
	}
	for (i = 0; i < MAX_PARTICLES; i++) {
		const particle_t *p = &c->particles[i];
		float a[3], b[3];
		if (p->life <= 0.0f) continue;
		for (k = 0; k < 3; k++) {
			a[k] = right[k] * p->size;
			b[k] = up[k] * p->size;
		}
		quad(p->pos, a, b, p->color, screen, callback, user);
	}
	for (i = 0; i < MAX_ROCKETS; i++) {
		const rocket_t *r = &c->rockets[i];
		float a[3], b[3];
		if (r->life <= 0.0f) continue;
		for (k = 0; k < 3; k++) {
			a[k] = right[k] * 2.0f;
			b[k] = up[k] * 2.0f;
		}
		quad(r->pos, a, b, orange, screen, callback, user);
	}
}
