/*
 * TMOD - Objetos dinamicos y physics gun
 *
 * El mundo usa X horizontal, Y vertical y Z profundo. Los objetos tienen
 * un AABB local real; al rotarlos se calcula un AABB conservador que se
 * usa tanto para colisiones como para el rayo y el contorno.
 */

#include <math.h>
#include <string.h>

#include <tamtypes.h>
#include <math3d.h>

#include "objects.h"

#ifndef TMOD_HOST_TEST
#include <draw.h>
#include <draw2d.h>
#endif

#define OBJECT_GRAVITY       420.0f
#define OBJECT_MAX_FALL      300.0f
#define OBJECT_RAY_RANGE     300.0f
#define OBJECT_HOLD_MIN      22.0f
#define OBJECT_HOLD_MAX      140.0f
#define OBJECT_MOVE_SPEED    48.0f
#define OBJECT_ROT_SPEED     2.4f
#define OBJECT_HOLD_ADJUST   42.0f
#define OBJECT_HOLD_STEP     3.0f
#define OBJECT_THROW_SPEED   190.0f
#define OBJECT_THROW_LIFT    28.0f
#define OBJECT_THROW_SPIN    4.0f
#define OBJECT_SETTLE_RATE   8.0f
#define OBJECT_EPS           0.035f
#define PLAYER_RADIUS        7.0f
#define PLAYER_HEIGHT        34.0f
#define PI                   3.14159265358979323846f
#define OBJECT_HALF_PI       (PI * 0.5f)

static void set_vec(VECTOR out, float x, float y, float z, float w)
{
	out[0] = x; out[1] = y; out[2] = z; out[3] = w;
}

static void copy_vec(VECTOR out, const VECTOR in)
{
	out[0] = in[0]; out[1] = in[1]; out[2] = in[2]; out[3] = in[3];
}

static void zero_vec(VECTOR out)
{
	set_vec(out, 0.0f, 0.0f, 0.0f, 0.0f);
}

static void transform_point(const MATRIX m, const VECTOR *v, float out[4])
{
	float x = v[0][0], y = v[0][1], z = v[0][2], w = v[0][3];

	out[0] = m[0] * x + m[4] * y + m[ 8] * z + m[12] * w;
	out[1] = m[1] * x + m[5] * y + m[ 9] * z + m[13] * w;
	out[2] = m[2] * x + m[6] * y + m[10] * z + m[14] * w;
	out[3] = m[3] * x + m[7] * y + m[11] * z + m[15] * w;
}

static void camera_forward(const camera_t *cam, VECTOR out)
{
	float cp = cosf(cam->pitch);

	set_vec(out, -sinf(cam->yaw) * cp, sinf(cam->pitch),
		-cosf(cam->yaw) * cp, 0.0f);
}

static int aabb_overlap(const collider_t *a, const collider_t *b, float eps)
{
	return a->x0 < b->x1 - eps && a->x1 > b->x0 + eps &&
	       a->y0 < b->y1 - eps && a->y1 > b->y0 + eps &&
	       a->z0 < b->z1 - eps && a->z1 > b->z0 + eps;
}

/* Actualiza modelo y la caja mundial de una instancia. */
static void update_instance_transform(object_instance_t *obj,
				      const object_type_t *type)
{
	VECTOR translation, rotation, corner;
	float c[4];
	int i, axis;

	copy_vec(translation, obj->pos); translation[3] = 1.0f;
	copy_vec(rotation, obj->rot); rotation[3] = 1.0f;
	create_local_world(obj->model, translation, rotation);

	for (i = 0; i < 8; i++) {
		float x = (i & 1) ? type->bounds.x1 : type->bounds.x0;
		float y = (i & 2) ? type->bounds.y1 : type->bounds.y0;
		float z = (i & 4) ? type->bounds.z1 : type->bounds.z0;

		set_vec(corner, x, y, z, 1.0f);
		transform_point(obj->model, &corner, c);
		if (i == 0) {
			obj->world_bounds.x0 = obj->world_bounds.x1 = c[0];
			obj->world_bounds.y0 = obj->world_bounds.y1 = c[1];
			obj->world_bounds.z0 = obj->world_bounds.z1 = c[2];
		} else {
			for (axis = 0; axis < 3; axis++) {
				float *min = axis == 0 ? &obj->world_bounds.x0 :
					(axis == 1 ? &obj->world_bounds.y0 : &obj->world_bounds.z0);
				float *max = axis == 0 ? &obj->world_bounds.x1 :
					(axis == 1 ? &obj->world_bounds.y1 : &obj->world_bounds.z1);
				if (c[axis] < *min) *min = c[axis];
				if (c[axis] > *max) *max = c[axis];
			}
		}
	}
}

static float wrap_angle(float angle)
{
	while (angle > PI) angle -= 2.0f * PI;
	while (angle < -PI) angle += 2.0f * PI;
	return angle;
}

/* Si uno de los ejes locales queda vertical, una cara del objeto esta
 * horizontal. Esto permite reposar tanto de pie como de costado. */
static float face_alignment(const object_instance_t *obj)
{
	return fmaxf(fabsf(obj->model[1]),
		     fmaxf(fabsf(obj->model[5]), fabsf(obj->model[9])));
}

static float face_alignment_angles(float x, float y, float z)
{
	MATRIX m;
	VECTOR translation, rotation;

	set_vec(translation, 0.0f, 0.0f, 0.0f, 1.0f);
	set_vec(rotation, x, y, z, 1.0f);
	create_local_world(m, translation, rotation);
	return fmaxf(fabsf(m[1]), fmaxf(fabsf(m[5]), fabsf(m[9])));
}

/* Eliga una orientacion estable cercana. Primero se conserva el yaw;
 * solo si no hay una cara horizontal se rota también ese eje. */
static void choose_settle_target(object_instance_t *obj)
{
	float hx = obj->rot[0], hy = obj->rot[1], hz = obj->rot[2];
	float qx = roundf(hx / OBJECT_HALF_PI) * OBJECT_HALF_PI;
	float qy = roundf(hy / OBJECT_HALF_PI) * OBJECT_HALF_PI;
	float qz = roundf(hz / OBJECT_HALF_PI) * OBJECT_HALF_PI;
	float best_x = qx, best_y = hy, best_z = qz;
	float best_score = 100000.0f;
	int found = 0;
	int ix, iy, iz;

	/* Con yaw conservado, las nueve combinaciones cercanas bastan en
	 * la mayoria de los casos y evitan girar el objeto innecesariamente. */
	for (ix = -1; ix <= 1; ix++) {
		for (iz = -1; iz <= 1; iz++) {
			float x = qx + ix * OBJECT_HALF_PI;
			float z = qz + iz * OBJECT_HALF_PI;
			float score;
			if (face_alignment_angles(x, hy, z) < 0.999f) continue;
			score = fabsf(wrap_angle(x - hx)) +
				fabsf(wrap_angle(z - hz)) +
				0.0001f * (fabsf((float)ix) + fabsf((float)iz));
			if (score < best_score) {
				best_score = score;
				best_x = x; best_y = hy; best_z = z;
				found = 1;
			}
		}
	}

	/* Si el yaw impediria apoyar una cara, se busca entre las
	 * orientaciones cardinales cercanas. */
	if (!found) {
		best_score = 100000.0f;
		for (ix = -1; ix <= 1; ix++) {
			for (iy = -1; iy <= 1; iy++) {
				for (iz = -1; iz <= 1; iz++) {
					float x = qx + ix * OBJECT_HALF_PI;
					float y = qy + iy * OBJECT_HALF_PI;
					float z = qz + iz * OBJECT_HALF_PI;
					float score;
					if (face_alignment_angles(x, y, z) < 0.999f) continue;
					score = fabsf(wrap_angle(x - hx)) +
						fabsf(wrap_angle(z - hz)) +
						0.35f * fabsf(wrap_angle(y - hy));
					if (score < best_score) {
						best_score = score;
						best_x = x; best_y = y; best_z = z;
						found = 1;
					}
				}
			}
		}
	}

	/* Always hay una orientacion vertical sencilla como fallback. */
	if (!found) { best_x = 0.0f; best_y = hy; best_z = 0.0f; }
	set_vec(obj->settle_rot, best_x, best_y, best_z, 1.0f);
	zero_vec(obj->angular_vel);
	obj->settling = 1;
	obj->settled = 0;
}

static float object_support_height(object_world_t *world, const mesh_t *map,
				   int index);

static void update_settling(object_world_t *world, const mesh_t *map,
			    int index, float dt)
{
	object_instance_t *obj = &world->instances[index];
	float blend = fminf(1.0f, dt * OBJECT_SETTLE_RATE);
	float max_diff = 0.0f;
	float support;
	int axis;

	for (axis = 0; axis < 3; axis++) {
		float diff = wrap_angle(obj->settle_rot[axis] - obj->rot[axis]);
		obj->rot[axis] = wrap_angle(obj->rot[axis] + diff * blend);
		if (fabsf(diff) > max_diff) max_diff = fabsf(diff);
	}
	obj->rot[3] = 1.0f;
	update_instance_transform(obj, &world->types[obj->type]);

	/* La rotation cambia la caja conservadora. Se mantiene el contacto
	 * con la misma superficie para que no quede flotando de una esquina. */
	support = object_support_height(world, map, index);
	obj->pos[1] += support - obj->world_bounds.y0;
	update_instance_transform(obj, &world->types[obj->type]);
	zero_vec(obj->vel);
	obj->grounded = 1;

	if (max_diff < 0.025f) {
		copy_vec(obj->rot, obj->settle_rot);
		update_instance_transform(obj, &world->types[obj->type]);
		support = object_support_height(world, map, index);
		obj->pos[1] += support - obj->world_bounds.y0;
		update_instance_transform(obj, &world->types[obj->type]);
		zero_vec(obj->angular_vel);
		zero_vec(obj->vel);
		obj->settling = 0;
		obj->settled = 1;
		obj->grounded = 1;
	}
}

void objects_sync(object_world_t *world)
{
	int i;

	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		if (obj->active)
			update_instance_transform(obj, &world->types[obj->type]);
	}
}

void objects_init(object_world_t *world)
{
	int i;

	memset(world, 0, sizeof(*world));
	world->held = -1;
	world->target = -1;
	world->manipulate_index = -1;
	set_vec(world->ray_point, 0.0f, 0.0f, 0.0f, 1.0f);
	for (i = 0; i < OBJECT_TYPE_COUNT; i++)
		object_model_build(&world->types[i], i);
}

int objects_spawn(object_world_t *world, int type, const VECTOR *center)
{
	int i;
	object_instance_t *obj;

	if (type < 0 || type >= OBJECT_TYPE_COUNT || !center) return -1;
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		if (!world->instances[i].active) break;
	}
	if (i == OBJECT_MAX_INSTANCES) return -1;

	obj = &world->instances[i];
	memset(obj, 0, sizeof(*obj));
	obj->active = 1;
	obj->type = type;
	copy_vec(obj->pos, center[0]); obj->pos[3] = 1.0f;
	zero_vec(obj->rot); obj->rot[3] = 1.0f;
	zero_vec(obj->vel);
	zero_vec(obj->angular_vel);
	zero_vec(obj->settle_rot); obj->settle_rot[3] = 1.0f;
	obj->state = OBJECT_FREE;
	obj->grounded = 0;
	obj->settled = 0;
	obj->settling = 0;
	update_instance_transform(obj, &world->types[type]);
	world->count++;
	return i;
}

int objects_collision_list(object_world_t *world, collider_t *out, int max_out)
{
	int i, n = 0;

	objects_sync(world);
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		if (!obj->active || i == world->held) continue;
		if (out && n < max_out) out[n] = obj->world_bounds;
		n++;
	}
	return n;
}

/* ------------------------------------------------------------------ */
/*  Ray casting                                                        */
/* ------------------------------------------------------------------ */

/* Devuelve la entrada del rayo en la caja y el eje de entrada. */
static int ray_aabb(const VECTOR *origin, const VECTOR *direction,
		    const collider_t *c, float max_dist, float *hit_t,
		    int *hit_axis)
{
	float o[3] = { origin[0][0], origin[0][1], origin[0][2] };
	float d[3] = { direction[0][0], direction[0][1], direction[0][2] };
	float minv[3] = { c->x0, c->y0, c->z0 };
	float maxv[3] = { c->x1, c->y1, c->z1 };
	float tmin = 0.0f, tmax = max_dist;
	int axis = -1;
	int i;

	for (i = 0; i < 3; i++) {
		float t1, t2, tmp;

		if (fabsf(d[i]) < 0.000001f) {
			if (o[i] < minv[i] || o[i] > maxv[i]) return 0;
			continue;
		}
		t1 = (minv[i] - o[i]) / d[i];
		t2 = (maxv[i] - o[i]) / d[i];
		if (t1 > t2) { tmp = t1; t1 = t2; t2 = tmp; }
		if (t1 > tmin) { tmin = t1; axis = i; }
		if (t2 < tmax) tmax = t2;
		if (tmin > tmax) return 0;
	}
	if (tmin < 0.0f || tmin > max_dist) return 0;
	*hit_t = tmin;
	*hit_axis = axis;
	return 1;
}

static int ray_ground(const VECTOR *origin, const VECTOR *direction,
		      float max_dist, float *hit_t)
{
	float t;

	if (direction[0][1] >= -0.000001f) return 0;
	t = -origin[0][1] / direction[0][1];
	if (t < 0.0f || t > max_dist) return 0;
	*hit_t = t;
	return 1;
}

static int raycast_map(const mesh_t *map, const VECTOR *origin,
		       const VECTOR *direction, float max_dist,
		       float *best_t, int *best_axis)
{
	float best = max_dist + 1.0f;
	int best_i = -1;
	int i;

	if (map) {
		for (i = 0; i < map->collider_count; i++) {
			float t;
			int axis;
			if (ray_aabb(origin, direction, &map->colliders[i],
				     max_dist, &t, &axis) && t < best) {
				best = t; best_i = axis;
			}
		}
	}
	{
		float t;
		if (ray_ground(origin, direction, max_dist, &t) && t < best) {
			best = t; best_i = 1;
		}
	}
	if (best_i < -1 || best > max_dist) return 0;
	*best_t = best;
	*best_axis = best_i;
	return 1;
}

static int raycast_objects(object_world_t *world, const VECTOR *origin,
			   const VECTOR *direction, float max_dist,
			   float *best_t, int *best_index)
{
	float best = max_dist + 1.0f;
	int best_i = -1;
	int i;

	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		float t;
		int axis;
		if (!obj->active || i == world->held) continue;
		if (ray_aabb(origin, direction, &obj->world_bounds, max_dist,
			     &t, &axis) && axis >= 0 && t < best) {
			best = t; best_i = i;
		}
	}
	if (best_i < 0) return 0;
	*best_t = best;
	*best_index = best_i;
	return 1;
}

static void update_target(object_world_t *world, camera_t *cam,
			  const mesh_t *map)
{
	VECTOR origin, direction;
	float map_t = 0.0f, object_t = 0.0f;
	int map_axis = -1, object_index = -1;
	int have_map, have_object;
	float ray_distance = 80.0f;
	int i;

	for (i = 0; i < OBJECT_MAX_INSTANCES; i++)
		world->instances[i].highlighted = 0;
	world->target = -1;
	world->target_distance = 0.0f;

	if (world->manipulating && world->manipulate_index >= 0) {
		object_instance_t *obj = &world->instances[world->manipulate_index];
		float dx = obj->pos[0] - cam->pos[0];
		float dy = obj->pos[1] - cam->pos[1];
		float dz = obj->pos[2] - cam->pos[2];
		world->target = world->manipulate_index;
		obj->highlighted = 1;
		world->target_distance = sqrtf(dx * dx + dy * dy + dz * dz);
		copy_vec(world->ray_point, obj->pos); world->ray_point[3] = 1.0f;
		world->ray_active = 1;
		return;
	}

	/* El objeto retenido también queda highlighted: no se busca como un
	 * objetivo nuevo, pero el rayo de la gun sigue sobre él. */
	if (world->held >= 0 && world->instances[world->held].active) {
		object_instance_t *obj = &world->instances[world->held];
		float dx = obj->pos[0] - cam->pos[0];
		float dy = obj->pos[1] - cam->pos[1];
		float dz = obj->pos[2] - cam->pos[2];
		world->target = world->held;
		world->target_distance = sqrtf(dx * dx + dy * dy + dz * dz);
		obj->highlighted = 1;
		copy_vec(world->ray_point, obj->pos); world->ray_point[3] = 1.0f;
		world->ray_active = 1;
		return;
	}

	set_vec(origin, cam->pos[0], cam->pos[1], cam->pos[2], 1.0f);
	camera_forward(cam, direction);
	have_map = raycast_map(map, &origin, &direction, OBJECT_RAY_RANGE,
			       &map_t, &map_axis);
	have_object = raycast_objects(world, &origin, &direction, OBJECT_RAY_RANGE,
				      &object_t, &object_index);
	if (have_object && (!have_map || object_t < map_t - OBJECT_EPS)) {
		world->target = object_index;
		world->target_distance = object_t;
		world->instances[object_index].highlighted = 1;
		ray_distance = object_t;
	} else if (have_map) {
		ray_distance = map_t;
	}
	if (have_object && object_t < ray_distance) ray_distance = object_t;
	set_vec(world->ray_point,
		origin[0] + direction[0] * ray_distance,
		origin[1] + direction[1] * ray_distance,
		origin[2] + direction[2] * ray_distance, 1.0f);
	world->ray_active = 1;
}

/* ------------------------------------------------------------------ */
/*  Colisiones de objetos                                               */
/* ------------------------------------------------------------------ */

static int instance_hits_world(const object_world_t *world, const mesh_t *map,
			       const object_instance_t *candidate, int skip,
			       int skip_held)
{
	int i;

	if (map) {
		for (i = 0; i < map->collider_count; i++) {
			if (aabb_overlap(&candidate->world_bounds,
					 &map->colliders[i], OBJECT_EPS)) return 1;
		}
	}
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		const object_instance_t *other = &world->instances[i];
		if (!other->active || i == skip) continue;
		if (skip_held && i == world->held) continue;
		if (aabb_overlap(&candidate->world_bounds,
				 &other->world_bounds, OBJECT_EPS)) return 1;
	}
	return 0;
}

static int xz_overlap(const collider_t *a, const collider_t *b)
{
	return a->x0 < b->x1 - OBJECT_EPS && a->x1 > b->x0 + OBJECT_EPS &&
	       a->z0 < b->z1 - OBJECT_EPS && a->z1 > b->z0 + OBJECT_EPS;
}

/* Altura de la superficie mas alta que puede sostener al objeto. El centro
 * debe estar por encima de la tapa para no subirse a una pared lateral. */
static float object_support_height(object_world_t *world, const mesh_t *map,
				   int index)
{
	object_instance_t *obj = &world->instances[index];
	float support = 0.0f;
	int i;

	if (map) {
		for (i = 0; i < map->collider_count; i++) {
			const collider_t *c = &map->colliders[i];
			if (!xz_overlap(&obj->world_bounds, c)) continue;
			if (c->y1 > obj->pos[1] + OBJECT_EPS) continue;
			if (c->y1 > support) support = c->y1;
		}
	}
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *other = &world->instances[i];
		if (!other->active || i == index || i == world->held) continue;
		if (!xz_overlap(&obj->world_bounds, &other->world_bounds)) continue;
		if (other->world_bounds.y1 > obj->pos[1] + OBJECT_EPS) continue;
		if (other->world_bounds.y1 > support) support = other->world_bounds.y1;
	}
	return support;
}

static void ground_instance(object_world_t *world, const mesh_t *map,
			    int index, int physical)
{
	object_instance_t *obj = &world->instances[index];
	float support, gap;

	update_instance_transform(obj, &world->types[obj->type]);
	support = object_support_height(world, map, index);
	if (obj->world_bounds.y0 < support - OBJECT_EPS) {
		obj->pos[1] += support - obj->world_bounds.y0;
		update_instance_transform(obj, &world->types[obj->type]);
	}
	if (physical && obj->vel[1] <= 0.0f &&
	    obj->world_bounds.y0 <= support + 0.20f) {
		gap = obj->world_bounds.y0 - support;
		if (fabsf(gap) < 0.25f) {
			obj->pos[1] -= gap;
			update_instance_transform(obj, &world->types[obj->type]);
		}
		obj->vel[1] = 0.0f;
		obj->grounded = 1;
	}
}

/* Mueve un eje y frena contra el primer AABB que bloquea. */
static void move_object_axis(object_world_t *world, const mesh_t *map,
			     int index, int axis, float delta, int physical)
{
	object_instance_t *obj = &world->instances[index];
	float old_value, candidate, allowed;
	int hit = 0;
	int i;

	if (fabsf(delta) < 0.000001f) return;
	old_value = obj->pos[axis];
	candidate = old_value + delta;
	allowed = candidate;
	obj->pos[axis] = candidate;
	update_instance_transform(obj, &world->types[obj->type]);

	/* Se prueban los demás objetos con la caja candidata. */
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *other = &world->instances[i];
		const collider_t *c;
		float offset0, offset1, limit;

		if (!other->active || i == index || i == world->held) continue;
		c = &other->world_bounds;
		if (!aabb_overlap(&obj->world_bounds, c, OBJECT_EPS)) continue;
		hit = 1;
		offset0 = (axis == 0 ? obj->world_bounds.x0 :
			   (axis == 1 ? obj->world_bounds.y0 : obj->world_bounds.z0)) -
			obj->pos[axis];
		offset1 = (axis == 0 ? obj->world_bounds.x1 :
			   (axis == 1 ? obj->world_bounds.y1 : obj->world_bounds.z1)) -
			obj->pos[axis];
		if (delta > 0.0f) {
			float minv = axis == 0 ? c->x0 : (axis == 1 ? c->y0 : c->z0);
			limit = minv - offset1 - OBJECT_EPS;
			if (limit < allowed) allowed = limit;
		} else {
			float maxv = axis == 0 ? c->x1 : (axis == 1 ? c->y1 : c->z1);
			limit = maxv - offset0 + OBJECT_EPS;
			if (limit > allowed) allowed = limit;
		}
	}

	if (map) {
		for (i = 0; i < map->collider_count; i++) {
			const collider_t *c = &map->colliders[i];
			float offset0, offset1, limit;
			if (!aabb_overlap(&obj->world_bounds, c, OBJECT_EPS)) continue;
			hit = 1;
			offset0 = (axis == 0 ? obj->world_bounds.x0 :
				   (axis == 1 ? obj->world_bounds.y0 : obj->world_bounds.z0)) -
				obj->pos[axis];
			offset1 = (axis == 0 ? obj->world_bounds.x1 :
				   (axis == 1 ? obj->world_bounds.y1 : obj->world_bounds.z1)) -
				obj->pos[axis];
			if (delta > 0.0f) {
				float minv = axis == 0 ? c->x0 : (axis == 1 ? c->y0 : c->z0);
				limit = minv - offset1 - OBJECT_EPS;
				if (limit < allowed) allowed = limit;
			} else {
				float maxv = axis == 0 ? c->x1 : (axis == 1 ? c->y1 : c->z1);
				limit = maxv - offset0 + OBJECT_EPS;
				if (limit > allowed) allowed = limit;
			}
		}
	}

	if (hit) {
		obj->pos[axis] = allowed;
		update_instance_transform(obj, &world->types[obj->type]);
		/* Si la caja ya estaba solapada, no la atraviesa: vuelve al
		 * último punto válido y deja que la siguiente iteración lo resuelva. */
		if (instance_hits_world(world, map, obj, index, 1)) {
			obj->pos[axis] = old_value;
			update_instance_transform(obj, &world->types[obj->type]);
		}
		if (physical) {
			if (axis == 1) {
				if (delta < 0.0f) obj->grounded = 1;
				obj->vel[1] = 0.0f;
			} else {
				obj->vel[axis] = 0.0f;
			}
		}
	}
}

static void update_free_objects(object_world_t *world, const mesh_t *map, float dt)
{
	int i;

	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		float angular_speed;

		if (!obj->active || obj->state == OBJECT_HELD) continue;
		if (obj->state == OBJECT_SUSPENDED) {
			zero_vec(obj->vel);
			zero_vec(obj->angular_vel);
			obj->grounded = 0;
			obj->settled = 0;
			obj->settling = 0;
			continue;
		}
		if (obj->settling) {
			update_settling(world, map, i, dt);
			continue;
		}

		angular_speed = sqrtf(obj->angular_vel[0] * obj->angular_vel[0] +
			obj->angular_vel[1] * obj->angular_vel[1] +
			obj->angular_vel[2] * obj->angular_vel[2]);
		if (obj->grounded &&
		    (face_alignment(obj) < 0.995f || angular_speed > 0.20f)) {
			choose_settle_target(obj);
			zero_vec(obj->vel);
			update_settling(world, map, i, dt);
			continue;
		}

		/* Girar en el aire es sencillo con Euler; si la rotation nueva
		 * cruza una pared, se conserva la orientacion anterior. */
		if (!obj->grounded && angular_speed > 0.001f) {
			VECTOR old_rot;
			int axis;
			copy_vec(old_rot, obj->rot);
			for (axis = 0; axis < 3; axis++)
				obj->rot[axis] = wrap_angle(
					obj->rot[axis] + obj->angular_vel[axis] * dt);
			obj->rot[3] = 1.0f;
			update_instance_transform(obj, &world->types[obj->type]);
			if (instance_hits_world(world, map, obj, i, 1)) {
				copy_vec(obj->rot, old_rot);
				zero_vec(obj->angular_vel);
				update_instance_transform(obj, &world->types[obj->type]);
			}
		}

		obj->grounded = 0;
		obj->vel[1] -= OBJECT_GRAVITY * dt;
		if (obj->vel[1] < -OBJECT_MAX_FALL) obj->vel[1] = -OBJECT_MAX_FALL;
		move_object_axis(world, map, i, 0, obj->vel[0] * dt, 1);
		move_object_axis(world, map, i, 2, obj->vel[2] * dt, 1);
		move_object_axis(world, map, i, 1, obj->vel[1] * dt, 1);
		ground_instance(world, map, i, 1);
		if (obj->grounded && obj->vel[1] < 0.0f) obj->vel[1] = 0.0f;

		if (obj->grounded) {
			angular_speed = sqrtf(obj->angular_vel[0] * obj->angular_vel[0] +
				obj->angular_vel[1] * obj->angular_vel[1] +
				obj->angular_vel[2] * obj->angular_vel[2]);
			if (face_alignment(obj) < 0.995f || angular_speed > 0.20f) {
				choose_settle_target(obj);
				zero_vec(obj->vel);
			} else {
				obj->settled = 1;
				zero_vec(obj->angular_vel);
				/* Friccion simple para que no slide forever. */
				float friction = fmaxf(0.0f, 1.0f - 8.0f * dt);
				obj->vel[0] *= friction;
				obj->vel[2] *= friction;
				if (fabsf(obj->vel[0]) < 0.05f) obj->vel[0] = 0.0f;
				if (fabsf(obj->vel[2]) < 0.05f) obj->vel[2] = 0.0f;
			}
		} else {
			obj->settled = 0;
		}
	}
}

/* ------------------------------------------------------------------ */
/*  Physics gun: agarre, suspension y manipulation                     */
/* ------------------------------------------------------------------ */

static void release_held(object_world_t *world)
{
	if (world->held < 0) return;
	object_instance_t *obj = &world->instances[world->held];
	obj->state = OBJECT_FREE;
	obj->hold_distance = 0.0f;
	zero_vec(obj->vel);
	zero_vec(obj->angular_vel);
	obj->grounded = 0;
	obj->settled = 0;
	obj->settling = 0;
	world->held = -1;
}

static void grab_object(object_world_t *world)
{
	object_instance_t *obj;

	if (world->held >= 0 || world->target < 0 || world->r2_lock) return;
	obj = &world->instances[world->target];
	obj->state = OBJECT_HELD;
	obj->hold_distance = world->target_distance;
	if (obj->hold_distance < OBJECT_HOLD_MIN) obj->hold_distance = OBJECT_HOLD_MIN;
	if (obj->hold_distance > OBJECT_HOLD_MAX) obj->hold_distance = OBJECT_HOLD_MAX;
	zero_vec(obj->vel);
	zero_vec(obj->angular_vel);
	obj->grounded = 0;
	obj->settled = 0;
	obj->settling = 0;
	world->held = world->target;
}

static void end_manipulation(object_world_t *world)
{
	if (!world->manipulating) return;
	if (world->manipulate_index >= 0) {
		object_instance_t *obj = &world->instances[world->manipulate_index];
		obj->state = world->manipulate_previous_state == OBJECT_SUSPENDED ?
			OBJECT_SUSPENDED : OBJECT_FREE;
		zero_vec(obj->vel);
		zero_vec(obj->angular_vel);
		obj->settling = 0;
		obj->settled = 0;
	}
	world->manipulating = 0;
	world->manipulate_index = -1;
}

static void begin_manipulation(object_world_t *world, int index)
{
	object_instance_t *obj;

	if (index < 0 || index >= OBJECT_MAX_INSTANCES ||
	    !world->instances[index].active || world->manipulating) return;
	if (world->held >= 0 && world->held != index) release_held(world);
	obj = &world->instances[index];
	if (world->held == index) {
		world->held = -1;
		world->r2_lock = 1;
	}
	world->manipulate_previous_state = obj->state == OBJECT_SUSPENDED ?
		OBJECT_SUSPENDED : OBJECT_FREE;
	obj->state = OBJECT_SUSPENDED;
	zero_vec(obj->vel);
	zero_vec(obj->angular_vel);
	obj->settling = 0;
	obj->settled = 0;
	world->manipulating = 1;
	world->manipulate_index = index;
}

static void suspend_pressed(object_world_t *world, camera_t *cam)
{
	int index = world->held;

	if (world->manipulating) {
		index = world->manipulate_index;
		end_manipulation(world);
	}
	if (index < 0) index = world->target;
	if (index < 0 || index >= OBJECT_MAX_INSTANCES ||
	    !world->instances[index].active) return;
	if (world->held == index) {
		world->held = -1;
		world->r2_lock = (cam->buttons_down & TMOD_PAD_R2) != 0;
	}
	object_instance_t *obj = &world->instances[index];
	obj->state = obj->state == OBJECT_SUSPENDED ? OBJECT_FREE : OBJECT_SUSPENDED;
	zero_vec(obj->vel);
	zero_vec(obj->angular_vel);
	obj->grounded = 0;
	obj->settled = 0;
	obj->settling = 0;
}

static void update_held(object_world_t *world, camera_t *cam, const mesh_t *map,
			float dt)
{
	object_instance_t *obj;
	VECTOR origin, forward, old_pos;
	float distance, map_t;
	int map_axis, iteration;

	if (world->held < 0) return;
	obj = &world->instances[world->held];

	/* D-pad arriba acerca y abajo aleja, sin cambiar la orientacion. */
	if (cam->buttons_down & TMOD_PAD_UP)
		obj->hold_distance -= OBJECT_HOLD_ADJUST * dt;
	if (cam->buttons_down & TMOD_PAD_DOWN)
		obj->hold_distance += OBJECT_HOLD_ADJUST * dt;
	if (obj->hold_distance < OBJECT_HOLD_MIN) obj->hold_distance = OBJECT_HOLD_MIN;
	if (obj->hold_distance > OBJECT_HOLD_MAX) obj->hold_distance = OBJECT_HOLD_MAX;
	zero_vec(obj->angular_vel);
	obj->settling = 0;
	obj->settled = 0;

	set_vec(origin, cam->pos[0], cam->pos[1], cam->pos[2], 1.0f);
	camera_forward(cam, forward);
	copy_vec(old_pos, obj->pos);
	distance = obj->hold_distance;
	if (distance < OBJECT_HOLD_MIN) distance = OBJECT_HOLD_MIN;
	if (distance > OBJECT_HOLD_MAX) distance = OBJECT_HOLD_MAX;

	/* No dejar que el rayo atraviese una pared para sostener el objeto. */
	if (raycast_map(map, &origin, &forward, distance + 12.0f,
			&map_t, &map_axis) && map_t < distance) {
		distance = map_t - 5.0f;
		if (distance < OBJECT_HOLD_MIN) distance = OBJECT_HOLD_MIN;
	}

	for (iteration = 0; iteration < 18; iteration++) {
		set_vec(obj->pos,
			origin[0] + forward[0] * distance,
			origin[1] + forward[1] * distance,
			origin[2] + forward[2] * distance, 1.0f);
		update_instance_transform(obj, &world->types[obj->type]);
		if (obj->world_bounds.y0 < 0.0f) {
			obj->pos[1] -= obj->world_bounds.y0;
			update_instance_transform(obj, &world->types[obj->type]);
		}
		if (!instance_hits_world(world, map, obj, world->held, 1)) {
			zero_vec(obj->vel);
			obj->grounded = 0;
			return;
		}
		distance -= 2.0f;
		if (distance < OBJECT_HOLD_MIN) distance = OBJECT_HOLD_MIN;
	}

	/* Si no hay lugar valido, se queda en la ultima posicion segura. */
	copy_vec(obj->pos, old_pos);
	update_instance_transform(obj, &world->types[obj->type]);
	zero_vec(obj->vel);
}

static void throw_held(object_world_t *world, camera_t *cam)
{
	object_instance_t *obj;
	VECTOR forward;
	int index = world->held;

	if (index < 0 || index >= OBJECT_MAX_INSTANCES ||
	    !world->instances[index].active) return;
	obj = &world->instances[index];
	camera_forward(cam, forward);

	obj->state = OBJECT_FREE;
	obj->hold_distance = 0.0f;
	obj->vel[0] = forward[0] * OBJECT_THROW_SPEED + cam->velocity[0];
	obj->vel[1] = forward[1] * OBJECT_THROW_SPEED + OBJECT_THROW_LIFT +
		cam->velocity[1];
	obj->vel[2] = forward[2] * OBJECT_THROW_SPEED + cam->velocity[2];
	obj->angular_vel[0] = OBJECT_THROW_SPIN;
	obj->angular_vel[1] = 0.0f;
	obj->angular_vel[2] = -OBJECT_THROW_SPIN * 0.5f;
	obj->grounded = 0;
	obj->settled = 0;
	obj->settling = 0;
	world->held = -1;
	/* Si R2 sigue pulsado, no regrabar hasta soltarlo. */
	world->r2_lock = 1;
}

static void update_manipulation(object_world_t *world, camera_t *cam,
				const mesh_t *map, float dt)
{
	object_instance_t *obj;
	VECTOR old_rot;
	float lx = cam->left_x, ly = cam->left_y;
	float length = sqrtf(lx * lx + ly * ly);
	int index = world->manipulate_index;
	float dz = 0.0f;

	if (index < 0 || !world->instances[index].active) {
		end_manipulation(world);
		return;
	}
	obj = &world->instances[index];
	if (length > 1.0f) { lx /= length; ly /= length; }
	if (cam->buttons_down & TMOD_PAD_SQUARE) dz += 1.0f;
	if (cam->buttons_down & TMOD_PAD_CIRCLE) dz -= 1.0f;

	move_object_axis(world, map, index, 0, lx * OBJECT_MOVE_SPEED * dt, 0);
	move_object_axis(world, map, index, 1, -ly * OBJECT_MOVE_SPEED * dt, 0);
	move_object_axis(world, map, index, 2, dz * OBJECT_MOVE_SPEED * dt, 0);
	ground_instance(world, map, index, 0);

	/* Stick derecho: horizontal -> X; vertical -> Y. */
	copy_vec(old_rot, obj->rot);
	obj->rot[0] += cam->right_x * OBJECT_ROT_SPEED * dt;
	obj->rot[1] -= cam->right_y * OBJECT_ROT_SPEED * dt;
	update_instance_transform(obj, &world->types[obj->type]);
	if (instance_hits_world(world, map, obj, index, 1)) {
		copy_vec(obj->rot, old_rot);
		update_instance_transform(obj, &world->types[obj->type]);
	}
	obj->state = OBJECT_SUSPENDED;
	zero_vec(obj->vel);
}

void objects_update(object_world_t *world, camera_t *cam, const mesh_t *map,
		    float dt, int input_enabled)
{
	int throw_requested;

	if (dt <= 0.0f) dt = 1.0f / 60.0f;
	if (dt > 0.1f) dt = 0.1f;
	objects_sync(world);
	update_target(world, cam, map);

	if (!input_enabled) {
		/* En el menu no hay lanzamiento: X pertenece a la colocación. */
		world->r2_lock = 0;
		if (world->held >= 0) release_held(world);
		if (world->manipulating) end_manipulation(world);
		update_free_objects(world, map, dt);
		objects_sync(world);
		return;
	}

	if (!(cam->buttons_down & TMOD_PAD_R2)) world->r2_lock = 0;

	/* X tiene prioridad sobre R3/L2 y sobre soltar R2 en el mismo frame.
	 * El objeto sigue retenido durante la fisica de este frame para que
	 * el impulso no se borre al tocar el suelo inmediatamente. */
	throw_requested = !world->manipulating && world->held >= 0 &&
		(cam->buttons_pressed & TMOD_PAD_CROSS);

	if (!throw_requested) {
		if (cam->buttons_pressed & TMOD_PAD_R3)
			suspend_pressed(world, cam);

		if (!world->manipulating && (cam->buttons_pressed & TMOD_PAD_L2)) {
			int index = world->target >= 0 ? world->target : world->held;
			if (index >= 0) begin_manipulation(world, index);
		}
	}

	if (world->manipulating) {
		if (cam->buttons_down & TMOD_PAD_L2)
			update_manipulation(world, cam, map, dt);
		else
			end_manipulation(world);
	} else if (!throw_requested) {
		if (world->held >= 0 && !(cam->buttons_down & TMOD_PAD_R2))
			release_held(world);
		if ((cam->buttons_down & TMOD_PAD_R2) && world->held < 0 &&
		    world->target >= 0 && !world->r2_lock)
			grab_object(world);
	}

	if (world->held >= 0) update_held(world, cam, map, dt);
	update_free_objects(world, map, dt);

	/* Se aplica despues de la fisica: el objeto queda libre con el
	 * impulso completo y la colision se resuelve en el siguiente frame. */
	if (throw_requested && world->held >= 0)
		throw_held(world, cam);
	objects_sync(world);
}

/* Resolucion complementaria para pruebas host o usos externos. El juego
 * principal usa camera_update_with_colliders para prevenir el solapamiento. */
void objects_collide_player(object_world_t *world, camera_t *cam)
{
	collider_t player;
	int i;

	objects_sync(world);
	player.x0 = cam->pos[0] - PLAYER_RADIUS;
	player.x1 = cam->pos[0] + PLAYER_RADIUS;
	player.y0 = cam->pos[1] - TMOD_EYE_HEIGHT;
	player.y1 = player.y0 + PLAYER_HEIGHT;
	player.z0 = cam->pos[2] - PLAYER_RADIUS;
	player.z1 = cam->pos[2] + PLAYER_RADIUS;
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		float px, pz;
		if (!obj->active || i == world->held) continue;
		if (!aabb_overlap(&player, &obj->world_bounds, OBJECT_EPS)) continue;
		if (player.y0 >= obj->world_bounds.y1 - 14.0f &&
		    cam->vertical_velocity <= 0.0f) {
			cam->pos[1] = obj->world_bounds.y1 + TMOD_EYE_HEIGHT;
			cam->vertical_velocity = 0.0f;
			cam->on_ground = 1;
			player.y0 = cam->pos[1] - TMOD_EYE_HEIGHT;
			player.y1 = player.y0 + PLAYER_HEIGHT;
			continue;
		}
		px = cam->pos[0] < (obj->world_bounds.x0 + obj->world_bounds.x1) * 0.5f ?
			obj->world_bounds.x0 - PLAYER_RADIUS : obj->world_bounds.x1 + PLAYER_RADIUS;
		pz = cam->pos[2] < (obj->world_bounds.z0 + obj->world_bounds.z1) * 0.5f ?
			obj->world_bounds.z0 - PLAYER_RADIUS : obj->world_bounds.z1 + PLAYER_RADIUS;
		if (fabsf(px - cam->pos[0]) < fabsf(pz - cam->pos[2])) cam->pos[0] = px;
		else cam->pos[2] = pz;
		player.x0 = cam->pos[0] - PLAYER_RADIUS;
		player.x1 = cam->pos[0] + PLAYER_RADIUS;
		player.z0 = cam->pos[2] - PLAYER_RADIUS;
		player.z1 = cam->pos[2] + PLAYER_RADIUS;
	}
}

/* ------------------------------------------------------------------ */
/*  Colocacion bajo la mira                                            */
/* ------------------------------------------------------------------ */

int objects_compute_placement(object_world_t *world, object_menu_t *menu,
			      camera_t *cam, const mesh_t *map)
{
	VECTOR origin, direction;
	object_instance_t candidate;
	collider_t player;
	float best_t = OBJECT_RAY_RANGE + 1.0f;
	int best_axis = -2;
	int i;

	menu->placement_valid = 0;
	menu->placement_visible = 0;
	if (!menu->open || !menu->placing || menu->selected < 0 ||
	    menu->selected >= OBJECT_TYPE_COUNT || world->count >= OBJECT_MAX_INSTANCES)
		return 0;
	objects_sync(world);
	set_vec(origin, cam->pos[0], cam->pos[1], cam->pos[2], 1.0f);
	camera_forward(cam, direction);

	/* El hit mas cercano puede ser suelo, tapa de una caja u objeto.
	 * Si es una pared, no se coloca a traves de ella. */
	if (map) {
		for (i = 0; i < map->collider_count; i++) {
			float t;
			int axis;
			if (ray_aabb(&origin, &direction, &map->colliders[i],
				     OBJECT_RAY_RANGE, &t, &axis) && t < best_t) {
				best_t = t; best_axis = axis;
			}
		}
	}
	{
		float t;
		if (ray_ground(&origin, &direction, OBJECT_RAY_RANGE, &t) && t < best_t) {
			best_t = t; best_axis = 1;
		}
	}
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		float t;
		int axis;
		if (!obj->active || i == world->held) continue;
		if (ray_aabb(&origin, &direction, &obj->world_bounds,
			     OBJECT_RAY_RANGE, &t, &axis) && axis >= 0 && t < best_t) {
			best_t = t; best_axis = axis;
		}
	}
	if (best_axis != 1 || direction[1] >= 0.0f || best_t > OBJECT_RAY_RANGE)
		return 0;

	memset(&candidate, 0, sizeof(candidate));
	candidate.active = 1;
	candidate.type = menu->selected;
	set_vec(candidate.pos,
		origin[0] + direction[0] * best_t,
		origin[1] + direction[1] * best_t -
		world->types[menu->selected].bounds.y0,
		origin[2] + direction[2] * best_t, 1.0f);
	zero_vec(candidate.rot); candidate.rot[3] = 1.0f;
	update_instance_transform(&candidate, &world->types[menu->selected]);
	copy_vec(menu->placement_pos, candidate.pos); menu->placement_pos[3] = 1.0f;
	menu->placement_visible = 1;

	if (candidate.world_bounds.y0 < -OBJECT_EPS) return 0;
	if (instance_hits_world(world, map, &candidate, -1, 0)) return 0;
	player.x0 = cam->pos[0] - PLAYER_RADIUS;
	player.x1 = cam->pos[0] + PLAYER_RADIUS;
	player.y0 = cam->pos[1] - TMOD_EYE_HEIGHT;
	player.y1 = player.y0 + PLAYER_HEIGHT;
	player.z0 = cam->pos[2] - PLAYER_RADIUS;
	player.z1 = cam->pos[2] + PLAYER_RADIUS;
	if (aabb_overlap(&candidate.world_bounds, &player, OBJECT_EPS)) return 0;

	menu->placement_valid = 1;
	return 1;
}

/* ------------------------------------------------------------------ */
/*  Render PS2                                                         */
/* ------------------------------------------------------------------ */

#ifndef TMOD_HOST_TEST
static void render_mesh(const mesh_t *mesh, const MATRIX screen,
			object_triangle_callback callback, void *user)
{
	int i;

	if (!callback) return;
	for (i = 0; i < mesh->tri_count; i++) {
		callback(screen, &mesh->verts[mesh->tris[i * 3]],
			 &mesh->verts[mesh->tris[i * 3 + 1]],
			 &mesh->verts[mesh->tris[i * 3 + 2]],
			 mesh->cols[mesh->tris[i * 3]], user);
	}
}

static int object_in_view(const MATRIX world_view,
			  const object_instance_t *obj,
			  const object_type_t *type)
{
	VECTOR center;
	float c[4];
	float rx = fmaxf(fabsf(type->bounds.x0), fabsf(type->bounds.x1));
	float ry = fmaxf(fabsf(type->bounds.y0), fabsf(type->bounds.y1));
	float rz = fmaxf(fabsf(type->bounds.z0), fabsf(type->bounds.z1));
	float radius = sqrtf(rx * rx + ry * ry + rz * rz);

	copy_vec(center, obj->pos); center[3] = 1.0f;
	transform_point(world_view, &center, c);
	/* En espacio de camara el frente es -Z. La esfera evita descartar
	 * objetos grandes que cruzan el plano cercano. */
	if (c[2] + radius > -0.5f) return 0;
	if (c[2] - radius < -4000.0f) return 0;
	return 1;
}

void objects_render(object_world_t *world, MATRIX world_view,
		    MATRIX view_screen, object_triangle_callback callback,
		    void *user)
{
	int i;

	objects_sync(world);
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		if (!obj->active) continue;
		if (!object_in_view(world_view, obj, &world->types[obj->type])) continue;
		create_local_screen(obj->screen, obj->model, world_view, view_screen);
		render_mesh(&world->types[obj->type].mesh, obj->screen, callback, user);
	}
}

void objects_render_preview(object_world_t *world, const object_menu_t *menu,
			    MATRIX world_view, MATRIX view_screen,
			    object_triangle_callback callback, void *user)
{
	object_instance_t preview;

	if (!menu->open || !menu->placing || !menu->placement_visible) return;
	memset(&preview, 0, sizeof(preview));
	preview.active = 1;
	preview.type = menu->selected;
	copy_vec(preview.pos, menu->placement_pos); preview.pos[3] = 1.0f;
	zero_vec(preview.rot); preview.rot[3] = 1.0f;
	update_instance_transform(&preview, &world->types[preview.type]);
	if (!object_in_view(world_view, &preview, &world->types[preview.type])) return;
	create_local_screen(preview.screen, preview.model, world_view, view_screen);
	render_mesh(&world->types[preview.type].mesh, preview.screen, callback, user);
}

static int project_overlay_point(const MATRIX matrix, float x, float y, float z,
				 int width, int height, float *sx, float *sy)
{
	VECTOR p;
	float c[4];
	float ndc_z;

	set_vec(p, x, y, z, 1.0f);
	transform_point(matrix, &p, c);
	if (c[3] <= 0.001f) return 0;
	ndc_z = c[2] / c[3];
	if (ndc_z < -1.0f || ndc_z > 1.0f) return 0;
	*sx = (c[0] / c[3] * 0.5f + 0.5f) * width;
	*sy = (0.5f - c[1] / c[3] * 0.5f) * height;
	if (*sx < 0.0f) *sx = 0.0f;
	if (*sx > (float)width) *sx = (float)width;
	if (*sy < 0.0f) *sy = 0.0f;
	if (*sy > (float)height) *sy = (float)height;
	return 1;
}

static qword_t *overlay_bounds(qword_t *q, int context, const MATRIX matrix,
			       const collider_t *b, int width, int height,
			       color_t color)
{
	static const int edges[12][2] = {
		{0,1},{1,2},{2,3},{3,0}, {4,5},{5,6},{6,7},{7,4},
		{0,4},{1,5},{2,6},{3,7}
	};
	float sx[8], sy[8];
	int valid[8];
	int i;

	for (i = 0; i < 8; i++) {
		float x = (i & 1) ? b->x1 : b->x0;
		float y = (i & 2) ? b->y1 : b->y0;
		float z = (i & 4) ? b->z1 : b->z0;
		valid[i] = project_overlay_point(matrix, x, y, z, width, height,
						 &sx[i], &sy[i]);
	}
	for (i = 0; i < 12; i++) {
		line_t line;
		int a = edges[i][0], c = edges[i][1];
		if (!valid[a] || !valid[c]) continue;
		line.v0.x = sx[a]; line.v0.y = sy[a]; line.v0.z = 0;
		line.v1.x = sx[c]; line.v1.y = sy[c]; line.v1.z = 0;
		line.color = color;
		q = draw_line(q, context, &line);
	}
	return q;
}

qword_t *objects_draw_overlay(qword_t *q, int context, object_world_t *world,
			  const object_menu_t *menu, const MATRIX local_screen,
			  int screen_w, int screen_h)
{
	color_t cyan, invalid;
	int i;

	cyan.r = 45; cyan.g = 235; cyan.b = 255; cyan.a = 255; cyan.q = 1.0f;
	invalid.r = 255; invalid.g = 85; invalid.b = 75;
	invalid.a = 255; invalid.q = 1.0f;
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++) {
		object_instance_t *obj = &world->instances[i];
		if (obj->active && obj->highlighted)
			q = overlay_bounds(q, context, local_screen,
					   &obj->world_bounds, screen_w, screen_h, cyan);
	}
	if (menu->open && menu->placing && menu->placement_visible) {
		const object_type_t *type = &world->types[menu->selected];
		collider_t b;
		b.x0 = menu->placement_pos[0] + type->bounds.x0;
		b.x1 = menu->placement_pos[0] + type->bounds.x1;
		b.y0 = menu->placement_pos[1] + type->bounds.y0;
		b.y1 = menu->placement_pos[1] + type->bounds.y1;
		b.z0 = menu->placement_pos[2] + type->bounds.z0;
		b.z1 = menu->placement_pos[2] + type->bounds.z1;
		q = overlay_bounds(q, context, local_screen, &b,
				   screen_w, screen_h,
				   menu->placement_valid ? cyan : invalid);
	}
	return q;
}
#endif /* !TMOD_HOST_TEST */
