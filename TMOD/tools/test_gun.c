#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

/* Inclusion directa para inyectar el pad del host, como en las otras
 * suites de camara. No se enlaza camera.c nuevamente. */
#include "../src/camera.c"
#include "objects.h"

#define DT (1.0f / 60.0f)

static int failures = 0;

static void check(int condition, const char *message)
{
	if (!condition) {
		fprintf(stderr, "FAIL: %s\n", message);
		failures++;
	}
}

static void clear_world(object_world_t *world)
{
	int i;
	for (i = 0; i < OBJECT_MAX_INSTANCES; i++)
		memset(&world->instances[i], 0, sizeof(world->instances[i]));
	world->count = 0;
	world->held = -1;
	world->target = -1;
	world->target_distance = 0.0f;
	world->manipulating = 0;
	world->manipulate_index = -1;
	world->manipulate_previous_state = OBJECT_FREE;
	world->ray_active = 0;
	world->r2_lock = 0;
}

static void reset_camera(camera_t *cam)
{
	camera_init(cam);
	pad_center_axes();
	pad_data = 0;
	previous_pad_data = 0;
	cam->buttons_down = 0;
	cam->buttons_pressed = 0;
	cam->left_x = cam->left_y = 0.0f;
	cam->right_x = cam->right_y = 0.0f;
	cam->pos[0] = 0.0f;
	cam->pos[1] = TMOD_EYE_HEIGHT;
	cam->pos[2] = TMOD_SPAWN_Z;
	cam->yaw = 0.0f;
	cam->pitch = -0.55f;
	cam->vertical_velocity = 0.0f;
	cam->on_ground = 1;
}

static void aim(camera_t *cam, const VECTOR *position)
{
	float dx = position[0][0] - cam->pos[0];
	float dy = position[0][1] - cam->pos[1];
	float dz = position[0][2] - cam->pos[2];
	cam->yaw = atan2f(-dx, -dz);
	cam->pitch = atan2f(dy, sqrtf(dx * dx + dz * dz));
}

/* Reproduce el orden del loop: modo -> pad/camara -> objetos. */
static void step(object_world_t *world, camera_t *cam, mesh_t *map,
		 unsigned short down)
{
	collider_t colliders[OBJECT_MAX_INSTANCES];
	int count;

	camera_set_interaction_mode(camera_mode_for_state(
		0, 0, world->manipulating, world->held));
	pad_data = down;
	count = objects_collision_list(world, colliders, OBJECT_MAX_INSTANCES);
	camera_update_with_colliders(cam, DT, map, colliders, count);
	objects_update(world, cam, map, DT, 1);
}

static int setup_target(object_world_t *world, camera_t *cam, mesh_t *map)
{
	VECTOR position;
	int index;

	clear_world(world);
	reset_camera(cam);
	position[0] = 0.0f;
	position[1] = 5.0f;
	position[2] = 450.0f;
	position[3] = 1.0f;
	index = objects_spawn(world, 2, &position);
	if (index < 0) return -1;
	aim(cam, &world->instances[index].pos);
	step(world, cam, map, 0);
	return index;
}

static float speed(const object_instance_t *obj)
{
	return sqrtf(obj->vel[0] * obj->vel[0] +
		     obj->vel[1] * obj->vel[1] +
		     obj->vel[2] * obj->vel[2]);
}

static void test_mode_resolution(void)
{
	check(camera_mode_for_state(0, 0, 0, -1) == TMOD_INPUT_NORMAL,
	      "estado normal");
	check(camera_mode_for_state(0, 0, 0, 0) == TMOD_INPUT_HOLD,
	      "estado hold");
	check(camera_mode_for_state(0, 0, 1, 0) == TMOD_INPUT_MANIPULATE,
	      "manipulacion tiene prioridad sobre hold");
	check(camera_mode_for_state(1, 0, 1, 0) == TMOD_INPUT_MENU,
	      "menu tiene prioridad sobre manipulacion");
	check(camera_mode_for_state(1, 1, 0, -1) == TMOD_INPUT_PLACE,
	      "place durante colocacion");
}

static void test_camera_jump_modes(mesh_t *map)
{
	camera_t cam;

	/* En HOLD, X se reserva para lanzar y nunca debe producir salto. */
	reset_camera(&cam);
	camera_set_interaction_mode(TMOD_INPUT_HOLD);
	pad_data = TMOD_PAD_R2;
	camera_update(&cam, DT, map);
	pad_data = TMOD_PAD_R2 | TMOD_PAD_CROSS;
	camera_update(&cam, DT, map);
	check(cam.pos[1] <= TMOD_EYE_HEIGHT + 0.01f &&
	      cam.vertical_velocity <= 0.01f,
	      "X con R2 en HOLD no salta");

	/* El mismo boton sí salta cuando el modo es NORMAL. */
	reset_camera(&cam);
	camera_set_interaction_mode(TMOD_INPUT_NORMAL);
	pad_data = 0;
	camera_update(&cam, DT, map);
	pad_data = TMOD_PAD_CROSS;
	camera_update(&cam, DT, map);
	check(cam.pos[1] > TMOD_EYE_HEIGHT + 0.1f &&
	      cam.vertical_velocity > 0.0f,
	      "X en NORMAL conserva el salto");
}

static void test_grab_distance_and_throw(object_world_t *world,
					 camera_t *cam, mesh_t *map)
{
	int index = setup_target(world, cam, map);
	float distance;

	check(index >= 0, "creacion del objetivo");
	if (index < 0) return;
	check(world->target == index, "rayo selecciona el objeto");

	step(world, cam, map, TMOD_PAD_R2);
	check(world->held == index &&
	      world->instances[index].state == OBJECT_HELD,
	      "R2 agarra y retiene");

	distance = world->instances[index].hold_distance;
	step(world, cam, map, TMOD_PAD_R2 | TMOD_PAD_DOWN);
	check(world->instances[index].hold_distance > distance,
	      "D-pad abajo aleja el objeto");
	distance = world->instances[index].hold_distance;
	step(world, cam, map, TMOD_PAD_R2 | TMOD_PAD_UP);
	check(world->instances[index].hold_distance < distance,
	      "D-pad arriba acerca el objeto");

	/* Apuntar hacia abajo no debe borrar el impulso al tocar el suelo. */
	step(world, cam, map, TMOD_PAD_R2 | TMOD_PAD_CROSS);
	check(world->held == -1 &&
	      world->instances[index].state == OBJECT_FREE,
	      "X libera el objeto retenido");
	check(speed(&world->instances[index]) > 100.0f &&
	      fabsf(world->instances[index].angular_vel[0]) > 0.1f,
	      "X aplica impulso lineal y rotacion");
	check(cam->pos[1] <= TMOD_EYE_HEIGHT + 0.01f,
	      "lanzar con R2 no provoca salto");

	/* R2 sigue pulsado: no debe regrabar el objeto lanzado. */
	step(world, cam, map, TMOD_PAD_R2);
	check(world->held == -1, "R2 no regraba despues del lanzamiento");
	step(world, cam, map, 0);
}

static void test_release_and_simultaneous_throw(object_world_t *world,
						camera_t *cam, mesh_t *map)
{
	int index = setup_target(world, cam, map);

	check(index >= 0, "creacion para soltar");
	if (index < 0) return;
	step(world, cam, map, TMOD_PAD_R2);
	check(world->held == index, "agarre para soltar sin X");
	step(world, cam, map, 0);
	check(world->held == -1 &&
	      world->instances[index].state == OBJECT_FREE,
	      "soltar R2 sin X deja el objeto libre");

	/* X y la liberacion de R2 pueden llegar en el mismo frame. */
	index = setup_target(world, cam, map);
	check(index >= 0, "creacion para lanzamiento simultaneo");
	if (index < 0) return;
	step(world, cam, map, TMOD_PAD_R2);
	check(world->held == index, "agarre para lanzamiento simultaneo");
	step(world, cam, map, TMOD_PAD_CROSS);
	check(world->held == -1 && speed(&world->instances[index]) > 100.0f,
	      "X gana a soltar R2 sin perder el impulso");
	check(cam->pos[1] <= TMOD_EYE_HEIGHT + 0.01f,
	      "lanzamiento simultaneo no salta");
}

int main(void)
{
	object_world_t *world = (object_world_t *)malloc(sizeof(*world));
	mesh_t map;
	camera_t cam;

	if (!world) return 2;
	mesh_init(&map, 16, 16, 0);
	objects_init(world);

	test_mode_resolution();
	test_camera_jump_modes(&map);
	test_grab_distance_and_throw(world, &cam, &map);
	test_release_and_simultaneous_throw(world, &cam, &map);

	mesh_free(&map);
	free(world);
	if (failures) {
		fprintf(stderr, "gun controls tests: FAIL (%d)\n", failures);
		return 1;
	}
	puts("gun controls tests: OK");
	return 0;
}
