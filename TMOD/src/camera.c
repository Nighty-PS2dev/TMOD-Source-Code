/*
 * TMOD - Camara y controlador en primera persona
 *
 * Controles:
 *   Analogico izquierdo  -> moverse relativo a la camara
 *   Analogico derecho    -> mirar
 *   X (cross)            -> saltar
 *   Circulo              -> correr
 *   Start                -> reiniciar al spawn
 *
 * No hay vuelo libre: la altura se resuelve con gravedad y colisiones.
 */

#include <tamtypes.h>
#include <math.h>
#include <math3d.h>

#ifndef TMOD_HOST_TEST
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <libpad.h>
#else
/* Tipos minimos para probar la fisica en el host. */
struct padButtonStatus {
	unsigned char ok;
	unsigned char mode;
	unsigned short btns;
	unsigned char rjoy_h;
	unsigned char rjoy_v;
	unsigned char ljoy_h;
	unsigned char ljoy_v;
};
#define PAD_START  0x0008
#define PAD_SQUARE 0x8000
#define PAD_CROSS  0x4000
#endif

#include "tmod.h"

#ifndef TMOD_HOST_TEST
static char pad_buf[256] __attribute__((aligned(64)));
#endif
static struct padButtonStatus buttons;

static unsigned short pad_data = 0;
static unsigned short previous_pad_data = 0;
static int pad_ok = 0;
static int pad_configured = 0;
static int interaction_mode = TMOD_INPUT_NORMAL;

#define PLAYER_RADIUS   7.0f
#define PLAYER_HEIGHT  34.0f
#define STEP_HEIGHT    14.0f
#define GRAVITY       420.0f
#define JUMP_SPEED    190.0f
#define WALK_SPEED     70.0f
#define RUN_SPEED     140.0f
#define LOOK_YAW        2.8f
#define LOOK_PITCH      2.2f
#define AXIS_DEADZONE   0.12f
#define MAP_LIMIT       (TMOD_MAP_HALF - 27.0f)

static float feet_y(const camera_t *cam)
{
	return cam->pos[1] - TMOD_EYE_HEIGHT;
}

static void set_feet_y(camera_t *cam, float feet)
{
	cam->pos[1] = feet + TMOD_EYE_HEIGHT;
}

static void reset_player(camera_t *cam)
{
	cam->pos[0] = TMOD_SPAWN_X;
	cam->pos[1] = TMOD_EYE_HEIGHT;
	cam->pos[2] = TMOD_SPAWN_Z;
	cam->pos[3] = 1.0f;
	cam->yaw = 0.0f;
	cam->pitch = 0.0f;
	cam->vertical_velocity = 0.0f;
	cam->on_ground = 1;
	cam->velocity[0] = 0.0f;
	cam->velocity[1] = 0.0f;
	cam->velocity[2] = 0.0f;
	cam->velocity[3] = 0.0f;
}

static void pad_center_axes(void)
{
	buttons.ljoy_h = 128;
	buttons.ljoy_v = 128;
	buttons.rjoy_h = 128;
	buttons.rjoy_v = 128;
}

#ifndef TMOD_HOST_TEST
static void configure_pad(void)
{
	int modes = padInfoMode(0, 0, PAD_MODETABLE, -1);
	int dualshock = 0;
	int i;

	for (i = 0; i < modes; i++) {
		if (padInfoMode(0, 0, PAD_MODETABLE, i) == PAD_TYPE_DUALSHOCK)
			dualshock = 1;
	}
	if (dualshock)
		padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
	pad_configured = 1;
}

static int read_pad(void)
{
	int state;

	if (!pad_ok) return 0;
	state = padGetState(0, 0);
	if (state != PAD_STATE_STABLE && state != PAD_STATE_FINDCTP1)
		return 0;

	if (state == PAD_STATE_STABLE && !pad_configured) configure_pad();
	if (padRead(0, 0, &buttons) == 0) return 0;

	pad_data = (unsigned short)(0xffff ^ buttons.btns);
	return 1;
}
#endif

void camera_init(camera_t *cam)
{
	reset_player(cam);
	previous_pad_data = 0;
	pad_data = 0;
	pad_ok = 0;
	pad_configured = 0;
	interaction_mode = TMOD_INPUT_NORMAL;
	cam->buttons_down = 0;
	cam->buttons_pressed = 0;
	cam->left_x = cam->left_y = 0.0f;
	cam->right_x = cam->right_y = 0.0f;
	pad_center_axes();

#ifndef TMOD_HOST_TEST
	sceSifInitRpc(0);
	if (SifLoadModule("rom0:XSIO2MAN", 0, NULL) < 0)
		SifLoadModule("rom0:SIO2MAN", 0, NULL);
	if (SifLoadModule("rom0:XPADMAN", 0, NULL) < 0)
		SifLoadModule("rom0:PADMAN", 0, NULL);

	padInit(0);
	if (padPortOpen(0, 0, pad_buf) != 0) pad_ok = 1;
#endif
}

void camera_respawn(camera_t *cam)
{
	reset_player(cam);
}

void camera_set_controls_enabled(int enabled)
{
	interaction_mode = enabled ? TMOD_INPUT_NORMAL : TMOD_INPUT_MENU;
}

void camera_set_interaction_mode(int mode)
{
	if (mode < TMOD_INPUT_NORMAL || mode > TMOD_INPUT_HOLD)
		mode = TMOD_INPUT_NORMAL;
	interaction_mode = mode;
}

int camera_mode_for_state(int menu_open, int placing, int manipulating,
			  int held)
{
	if (menu_open) return placing ? TMOD_INPUT_PLACE : TMOD_INPUT_MENU;
	if (manipulating) return TMOD_INPUT_MANIPULATE;
	if (held >= 0) return TMOD_INPUT_HOLD;
	return TMOD_INPUT_NORMAL;
}

static float axis_value(unsigned char value)
{
	float v = ((float)value - 128.0f) / 127.0f;

	if (v > 1.0f) v = 1.0f;
	if (v < -1.0f) v = -1.0f;
	if (fabsf(v) < AXIS_DEADZONE) return 0.0f;
	return v;
}

/* ¿La caja bloquea horizontalmente el cuerpo en esta altura? */
static int vertical_blocks(const collider_t *c, float feet)
{
	return c->y1 > feet + STEP_HEIGHT && c->y0 < feet + PLAYER_HEIGHT;
}

static int xz_overlap(const collider_t *c, float x, float z, float radius)
{
	return x + radius > c->x0 && x - radius < c->x1 &&
	       z + radius > c->z0 && z - radius < c->z1;
}

/* Mueve un eje y detiene el cuerpo contra las cajas verticales. */
static void move_axis(camera_t *cam, const mesh_t *world, float delta, int axis)
{
	float old_value, next_value, feet;
	int i;

	if (delta == 0.0f) return;
	old_value = axis == 0 ? cam->pos[0] : cam->pos[2];
	next_value = old_value + delta;
	feet = feet_y(cam);

	if (!world) {
		if (axis == 0) cam->pos[0] = next_value;
		else cam->pos[2] = next_value;
		return;
	}

	for (i = 0; i < world->collider_count; i++) {
		const collider_t *c = &world->colliders[i];

		if (!vertical_blocks(c, feet)) continue;
		if (axis == 0) {
			if (!xz_overlap(c, next_value, cam->pos[2], PLAYER_RADIUS))
				continue;
			if (delta > 0.0f) {
				if (next_value > c->x0 - PLAYER_RADIUS)
					next_value = c->x0 - PLAYER_RADIUS;
			} else {
				if (next_value < c->x1 + PLAYER_RADIUS)
					next_value = c->x1 + PLAYER_RADIUS;
			}
		} else {
			if (!xz_overlap(c, cam->pos[0], next_value, PLAYER_RADIUS))
				continue;
			if (delta > 0.0f) {
				if (next_value > c->z0 - PLAYER_RADIUS)
					next_value = c->z0 - PLAYER_RADIUS;
			} else {
				if (next_value < c->z1 + PLAYER_RADIUS)
					next_value = c->z1 + PLAYER_RADIUS;
			}
		}
	}

	if (axis == 0) cam->pos[0] = next_value;
	else cam->pos[2] = next_value;
}

static void move_horizontal(camera_t *cam, const mesh_t *world,
			    float dx, float dz)
{
	float distance = fmaxf(fabsf(dx), fabsf(dz));
	int steps = (int)ceilf(distance / 4.0f);
	int i;

	if (steps < 1) steps = 1;
	if (steps > 16) steps = 16;
	for (i = 0; i < steps; i++) {
		move_axis(cam, world, dx / steps, 0);
		move_axis(cam, world, dz / steps, 2);
	}
}

/* Altura de apoyo: suelo o tapa de una caja que se puede pisar. */
static float support_height(const mesh_t *world, float x, float z,
			    float old_feet, float new_feet)
{
	float support = 0.0f;
	int i;

	if (!world) return support;
	for (i = 0; i < world->collider_count; i++) {
		const collider_t *c = &world->colliders[i];
		float top = c->y1;

		if (x < c->x0 || x > c->x1 || z < c->z0 || z > c->z1)
			continue;
		if (top <= support) continue;
		if (top <= old_feet + STEP_HEIGHT && top >= new_feet - 0.05f)
			support = top;
	}
	return support;
}

/* Si salta debajo de una losa, detiene la cabeza contra su cara inferior. */
static float ceiling_height(const mesh_t *world, float x, float z,
			    float old_feet, float new_feet)
{
	float ceiling = 100000.0f;
	int i;

	if (!world) return ceiling;
	for (i = 0; i < world->collider_count; i++) {
		const collider_t *c = &world->colliders[i];
		float old_head = old_feet + PLAYER_HEIGHT;
		float new_head = new_feet + PLAYER_HEIGHT;

		if (x < c->x0 || x > c->x1 || z < c->z0 || z > c->z1)
			continue;
		if (c->y0 >= old_head - 0.1f && c->y0 < new_head && c->y0 < ceiling)
			ceiling = c->y0;
	}
	return ceiling;
}

static void update_vertical(camera_t *cam, const mesh_t *world,
			    int jump_pressed, float dt)
{
	float old_feet = feet_y(cam);
	float new_feet;

	if (jump_pressed && cam->on_ground) {
		cam->vertical_velocity = JUMP_SPEED;
		cam->on_ground = 0;
	}

	cam->vertical_velocity -= GRAVITY * dt;
	new_feet = old_feet + cam->vertical_velocity * dt;

	if (cam->vertical_velocity > 0.0f) {
		float ceiling = ceiling_height(world, cam->pos[0], cam->pos[2],
					       old_feet, new_feet);
		if (ceiling < 100000.0f) {
			new_feet = ceiling - PLAYER_HEIGHT - 0.01f;
			cam->vertical_velocity = 0.0f;
		}
	}

	if (cam->vertical_velocity <= 0.0f) {
		float support = support_height(world, cam->pos[0], cam->pos[2],
					       old_feet, new_feet);
		if (new_feet <= support) {
			new_feet = support;
			cam->vertical_velocity = 0.0f;
			cam->on_ground = 1;
		} else {
			cam->on_ground = 0;
		}
	} else {
		cam->on_ground = 0;
	}

	if (new_feet < -20.0f) {
		reset_player(cam);
		return;
	}
	set_feet_y(cam, new_feet);
}

static void camera_update_impl(camera_t *cam, float dt, const mesh_t *world)
{
	unsigned short pressed;
	unsigned short control_buttons;
	float lh, lv, rh, rv;
	float fwd, str, speed, sy, cy;
	float dx, dz, length;
	int read_ok = 0;

#ifndef TMOD_HOST_TEST
	read_ok = read_pad();
#else
	/* El test host inyecta buttons/pad_data directamente. */
	read_ok = 1;
#endif
	if (!read_ok) {
		pad_data = 0;
#ifndef TMOD_HOST_TEST
		pad_center_axes();
#endif
	}
	pressed = (unsigned short)(pad_data & (unsigned short)~previous_pad_data);
	previous_pad_data = pad_data;
	cam->buttons_down = pad_data;
	cam->buttons_pressed = pressed;

	if (interaction_mode == TMOD_INPUT_NORMAL && (pressed & TMOD_PAD_START))
		reset_player(cam);

	lh = axis_value(buttons.ljoy_h);
	lv = axis_value(buttons.ljoy_v);
	rh = axis_value(buttons.rjoy_h);
	rv = axis_value(buttons.rjoy_v);
	/* Los valores crudos quedan disponibles para menu y objetos. */
	cam->left_x = lh;
	cam->left_y = lv;
	cam->right_x = rh;
	cam->right_y = rv;

	/* MENU y MANIPULATE reservan los sticks. PLACE solo permite mirar:
	 * asi X no salta y el jugador puede apuntar la preview al suelo. */
	if (interaction_mode == TMOD_INPUT_MENU ||
	    interaction_mode == TMOD_INPUT_MANIPULATE) {
		lh = lv = rh = rv = 0.0f;
	} else if (interaction_mode == TMOD_INPUT_PLACE) {
		lh = lv = 0.0f;
	}

	if (interaction_mode == TMOD_INPUT_NORMAL ||
	    interaction_mode == TMOD_INPUT_PLACE ||
	    interaction_mode == TMOD_INPUT_HOLD) {
		cam->yaw -= rh * LOOK_YAW * dt;
		cam->pitch -= rv * LOOK_PITCH * dt;
		if (cam->yaw > 3.14159265f) cam->yaw -= 6.2831853f;
		if (cam->yaw < -3.14159265f) cam->yaw += 6.2831853f;
		if (cam->pitch > 1.45f) cam->pitch = 1.45f;
		if (cam->pitch < -1.45f) cam->pitch = -1.45f;
	}

	/* Normaliza diagonal para que no sea mas rapido. */
	length = sqrtf(lh * lh + lv * lv);
	if (length > 1.0f) { lh /= length; lv /= length; }
	fwd = -lv;
	str = lh;
	control_buttons = (interaction_mode == TMOD_INPUT_NORMAL ||
			   interaction_mode == TMOD_INPUT_HOLD) ? pad_data : 0;
	speed = (control_buttons & TMOD_PAD_CIRCLE) ? RUN_SPEED : WALK_SPEED;
	sy = sinf(cam->yaw);
	cy = cosf(cam->yaw);
	dx = (-sy * fwd + cy * str) * speed * dt;
	dz = (-cy * fwd - sy * str) * speed * dt;

	move_horizontal(cam, world, dx, dz);

	if (cam->pos[0] < -MAP_LIMIT) cam->pos[0] = -MAP_LIMIT;
	if (cam->pos[0] >  MAP_LIMIT) cam->pos[0] =  MAP_LIMIT;
	if (cam->pos[2] < -MAP_LIMIT) cam->pos[2] = -MAP_LIMIT;
	if (cam->pos[2] >  MAP_LIMIT) cam->pos[2] =  MAP_LIMIT;

	update_vertical(cam, world,
			interaction_mode == TMOD_INPUT_NORMAL &&
			!(pad_data & TMOD_PAD_R2) &&
			(pressed & TMOD_PAD_CROSS) != 0, dt);

	/* Impulso aproximado para sumar a un lanzamiento. Se usa el
	 * movimiento horizontal intentado y la velocidad vertical real. */
	if (dt > 0.0f) {
		cam->velocity[0] = dx / dt;
		cam->velocity[2] = dz / dt;
	}
	cam->velocity[1] = cam->vertical_velocity;
	cam->velocity[3] = 0.0f;
}

void camera_update(camera_t *cam, float dt, const mesh_t *world)
{
	camera_update_impl(cam, dt, world);
}

void camera_update_with_colliders(camera_t *cam, float dt, const mesh_t *world,
				  const collider_t *extra, int extra_count)
{
	collider_t combined[256];
	mesh_t view = { 0 };
	int map_count = 0;
	int i;

	if (extra_count <= 0) {
		camera_update_impl(cam, dt, world);
		return;
	}
	if (world) {
		view = *world;
		map_count = world->collider_count;
		if (map_count > 256) map_count = 256;
	}
	view.colliders = combined;
	view.collider_count = 0;
	for (i = 0; i < map_count; i++)
		combined[view.collider_count++] = world->colliders[i];
	for (i = 0; i < extra_count && view.collider_count < 256; i++)
		combined[view.collider_count++] = extra[i];
	camera_update_impl(cam, dt, &view);
}
