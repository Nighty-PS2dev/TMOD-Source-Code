#include <stdio.h>
#include <math.h>
#include "../src/camera.c"
#include "../src/map.c"

static void neutral(void)
{
	pad_center_axes();
	pad_data = 0;
	previous_pad_data = 0;
}

static int nearf(float a, float b, float e)
{
	return fabsf(a - b) < e;
}

int main(void)
{
	mesh_t world;
	camera_t cam;
	float max_feet = 0.0f;
	int i;

	mesh_init(&world, 8192, 4096, 64);
	build_map(&world);
	printf("map: %d verts, %d tris, %d colliders\n",
	       world.vert_count, world.tri_count, world.collider_count);

	camera_init(&cam);
	neutral();
	for (i = 0; i < 120; i++) camera_update(&cam, 1.0f / 60.0f, &world);
	printf("rest: x=%.2f y=%.2f z=%.2f feet=%.2f ground=%d\n",
	       cam.pos[0], cam.pos[1], cam.pos[2], feet_y(&cam), cam.on_ground);
	if (!nearf(feet_y(&cam), 0.0f, 0.01f)) return 1;

	camera_init(&cam);
	neutral();
	buttons.ljoy_v = 0;
	for (i = 0; i < 60; i++) camera_update(&cam, 1.0f / 60.0f, &world);
	printf("forward: x=%.2f y=%.2f z=%.2f\n", cam.pos[0], cam.pos[1], cam.pos[2]);
	if (cam.pos[2] >= 499.0f || cam.pos[2] < 425.0f) return 2;

	camera_init(&cam);
	neutral();
	pad_data = PAD_CROSS;
	camera_update(&cam, 1.0f / 60.0f, &world);
	pad_data = 0;
	for (i = 0; i < 120; i++) {
		camera_update(&cam, 1.0f / 60.0f, &world);
		if (feet_y(&cam) > max_feet) max_feet = feet_y(&cam);
	}
	printf("jump: max feet=%.2f final feet=%.2f ground=%d\n",
	       max_feet, feet_y(&cam), cam.on_ground);
	if (max_feet < 20.0f || !cam.on_ground) return 3;

	camera_init(&cam);
	neutral();
	cam.pos[0] = 280.0f;
	cam.pos[2] = -280.0f;
	buttons.ljoy_v = 0;
	for (i = 0; i < 120; i++) camera_update(&cam, 1.0f / 60.0f, &world);
	printf("tower collision: x=%.2f z=%.2f feet=%.2f\n",
	       cam.pos[0], cam.pos[2], feet_y(&cam));
	if (cam.pos[2] < -293.1f) return 4;

	camera_init(&cam);
	neutral();
	cam.pos[0] = -230.0f;
	cam.pos[2] = 320.0f;
	buttons.ljoy_v = 0;
	max_feet = 0.0f;
	for (i = 0; i < 210; i++) {
		camera_update(&cam, 1.0f / 60.0f, &world);
		if (feet_y(&cam) > max_feet) max_feet = feet_y(&cam);
	}
	printf("stairs: x=%.2f z=%.2f feet=%.2f max=%.2f ground=%d\n",
	       cam.pos[0], cam.pos[2], feet_y(&cam), max_feet, cam.on_ground);
	if (max_feet < 70.0f) return 5;

	mesh_free(&world);
	puts("physics tests: OK");
	return 0;
}
