/*
 * TMOD - TM Construct
 * ===================
 * Mapa procedural explorable con el joystick y medidor de FPS.
 *
 * El pipeline propio recorta el frustum antes de proyectar. Esto evita
 * que la geometria detras de la camara (o muy cerca de ella) produzca
 * coordenadas GS invalidas. La conversion final usa coordenadas GS
 * absolutas: XYOFFSET = 2048 y el origen de pantalla = (2048, 2048).
 */

#include <kernel.h>
#include <stdlib.h>
#include <malloc.h>
#include <math.h>

#include <tamtypes.h>
#include <math3d.h>
#include <packet.h>
#include <dma_tags.h>
#include <gif_tags.h>
#include <gs_psm.h>
#include <dma.h>
#include <graph.h>
#include <draw.h>
#include <draw3d.h>
#include <draw_tests.h>
#include <timer.h>

#include "tmod.h"
#include "objects.h"
#include "menu.h"
#include "weapons.h"
#include "hud.h"

#define SCREEN_W       640
#define SCREEN_H       512
#define GS_ORIGIN      2048.0f
#define MAX_MESH_VERTS 8192
#define MAX_MESH_TRIS  4096
#define MAX_COLLIDERS  64
#define MAX_DRAW_VERTS 30000	/* múltiplo de 3: triángulos completos */
#define MAX_CLIP_VERTS 16
#define PACKET_QWORDS  65535	/* QWC_MAX del DMA; reserva para HUD/menu */

#define SKY_R 166		/* cielo #a7c4d6 */
#define SKY_G 196
#define SKY_B 214

static mesh_t map;
static mesh_t gun;
static camera_t cam;
static object_world_t objects;
static object_menu_t object_menu;
static combat_t combat;
static mesh_t weapon_models[WEAPON_COUNT];
static actor_world_t actors;
static int third_person;

#define THIRD_DISTANCE 60.0f
#define THIRD_HEIGHT   10.0f

/* Camara detras del jugador, acercandola si hay una pared en medio. */
static void third_person_camera(VECTOR out, const camera_t *c, const mesh_t *m)
{
	float cp = cosf(c->pitch), sp = sinf(c->pitch);
	float back[3] = { sinf(c->yaw) * cp, -sp, cosf(c->yaw) * cp };
	int step, i, k;

	for (step = 1; step <= 20; step++) {
		float t = step / 20.0f;
		float p[3];

		for (k = 0; k < 3; k++)
			p[k] = c->pos[k] + back[k] * THIRD_DISTANCE * t;
		p[1] += THIRD_HEIGHT * t;
		if (p[1] < 3.0f) p[1] = 3.0f;
		for (i = 0; i < m->collider_count; i++) {
			const collider_t *b = &m->colliders[i];
			if (p[0] > b->x0 - 2.0f && p[0] < b->x1 + 2.0f &&
			    p[1] > b->y0 - 2.0f && p[1] < b->y1 + 2.0f &&
			    p[2] > b->z0 - 2.0f && p[2] < b->z1 + 2.0f)
				return;
		}
		for (k = 0; k < 3; k++) out[k] = p[k];
	}
}

static MATRIX local_world;
static MATRIX world_view;
static MATRIX view_screen;
static MATRIX local_screen;

/* Vertices projected to NDC; [3] keeps w for perspective-correct Q. */
static VECTOR *draw_v;
static VECTOR *draw_c;
static int draw_n;
static int draw_limit = MAX_DRAW_VERTS;

static xyz_t *xyz;
static color_t *rgbq;
static float fps_smooth = 60.0f;

/* Transform a world vertex by a ps2sdk MATRIX. */
static inline void txf(const MATRIX m, const VECTOR *v, float *o)
{
	float x = v[0][0];
	float y = v[0][1];
	float z = v[0][2];
	float w = v[0][3];

	o[0] = m[0] * x + m[4] * y + m[ 8] * z + m[12] * w;
	o[1] = m[1] * x + m[5] * y + m[ 9] * z + m[13] * w;
	o[2] = m[2] * x + m[6] * y + m[10] * z + m[14] * w;
	o[3] = m[3] * x + m[7] * y + m[11] * z + m[15] * w;
}

/*
 * Planes in homogeneous clip space: a*x+b*y+c*z+d*w+e >= 0.
 * The last two planes are the near and far planes of create_view_screen.
 */
static const float clip_planes[7][5] = {
	{ 0.0f,  0.0f,  0.0f, 1.0f, -0.0001f },	/* w > 0 */
	{ 1.0f,  0.0f,  0.0f, 1.0f,  0.0f    },	/* left */
	{-1.0f,  0.0f,  0.0f, 1.0f,  0.0f    },	/* right */
	{ 0.0f,  1.0f,  0.0f, 1.0f,  0.0f    },	/* bottom */
	{ 0.0f, -1.0f,  0.0f, 1.0f,  0.0f    },	/* top */
	{ 0.0f,  0.0f, -1.0f, 1.0f,  0.0f    },	/* near */
	{ 0.0f,  0.0f,  1.0f, 1.0f,  0.0f    }	/* far */
};

static int clip_plane(const float in[][4], int n, float out[][4],
		      const float *plane)
{
	int m = 0;

	for (int i = 0; i < n; i++) {
		const float *p0 = in[i];
		const float *p1 = in[(i + 1) % n];
		float d0 = plane[0] * p0[0] + plane[1] * p0[1] +
			   plane[2] * p0[2] + plane[3] * p0[3] + plane[4];
		float d1 = plane[0] * p1[0] + plane[1] * p1[1] +
			   plane[2] * p1[2] + plane[3] * p1[3] + plane[4];
		int in0 = d0 >= 0.0f;
		int in1 = d1 >= 0.0f;

		if (in0) {
			for (int k = 0; k < 4; k++) out[m][k] = p0[k];
			m++;
		}

		if (in0 != in1) {
			float t = d0 / (d0 - d1);

			for (int k = 0; k < 4; k++)
				out[m][k] = p0[k] + t * (p1[k] - p0[k]);
			m++;
		}
	}

	return m;
}

static void add_draw_vert(const float *c, VECTOR col)
{
	if (draw_n >= draw_limit) return;

	draw_v[draw_n][0] = c[0] / c[3];
	draw_v[draw_n][1] = c[1] / c[3];
	draw_v[draw_n][2] = c[2] / c[3];
	draw_v[draw_n][3] = c[3];

	draw_c[draw_n][0] = col[0];
	draw_c[draw_n][1] = col[1];
	draw_c[draw_n][2] = col[2];
	draw_c[draw_n][3] = 1.0f;
	draw_n++;
}

/* Clip one triangle against the complete view frustum, then emit a fan. */
/* Si los tres vertices estan fuera del mismo plano, el triangulo entero
 * esta fuera del frustum y no necesita clipping. */
static int triangle_outside(const float c0[4], const float c1[4], const float c2[4])
{
	const float *v[3] = { c0, c1, c2 };

	for (int p = 0; p < 7; p++) {
		int all_out = 1;
		for (int i = 0; i < 3; i++) {
			float d = clip_planes[p][0] * v[i][0] +
				  clip_planes[p][1] * v[i][1] +
				  clip_planes[p][2] * v[i][2] +
				  clip_planes[p][3] * v[i][3] + clip_planes[p][4];
			if (d >= 0.0f) {
				all_out = 0;
				break;
			}
		}
		if (all_out) return 1;
	}
	return 0;
}

static void emit_tri(const MATRIX m, const VECTOR *v0, const VECTOR *v1,
		     const VECTOR *v2, VECTOR col)
{
	float c0[4], c1[4], c2[4];
	float poly[2][MAX_CLIP_VERTS][4];
	int cur = 0;
	int n = 3;

	txf(m, v0, c0);
	txf(m, v1, c1);
	txf(m, v2, c2);
	if (triangle_outside(c0, c1, c2)) return;

	for (int k = 0; k < 4; k++) {
		poly[0][0][k] = c0[k];
		poly[0][1][k] = c1[k];
		poly[0][2][k] = c2[k];
	}

	for (int p = 0; p < 7; p++) {
		int next = cur ^ 1;
		int count = clip_plane(poly[cur], n, poly[next], clip_planes[p]);

		if (count < 3) return;
		n = count;
		cur = next;
	}

	for (int i = 1; i + 1 < n; i++) {
		if (draw_n > draw_limit - 3) return;
		add_draw_vert(poly[cur][0], col);
		add_draw_vert(poly[cur][i], col);
		add_draw_vert(poly[cur][i + 1], col);
	}
}

/* Adaptador entre el renderizador de objetos y el clipping propio. */
static void object_triangle_adapter(const MATRIX screen, const VECTOR *a,
		const VECTOR *b, const VECTOR *c, VECTOR col, void *user)
{
	(void)user;
	emit_tri(screen, a, b, c, col);
}

/*
 * Convert NDC to GS 12.4 coordinates. With XYOFFSET=2048, screen (0,0)
 * is primitive (2048,2048). This avoids the old SDK helper's coordinate
 * wrapping and maps NDC exactly to the 640x512 framebuffer.
 */
static void convert_xyz(xyz_t *output, int count, const VECTOR *vertices,
			int width, int height)
{
	for (int i = 0; i < count; i++) {
		const float *v = vertices[i];
		float sx = (v[0] * 0.5f + 0.5f) * (float)width;
		float sy = (0.5f - v[1] * 0.5f) * (float)height;
		float z = (v[2] + 1.0f) * 2147483648.0f;
		int ix, iy;

		if (sx < 0.0f) sx = 0.0f;
		if (sx > (float)width) sx = (float)width;
		if (sy < 0.0f) sy = 0.0f;
		if (sy > (float)height) sy = (float)height;
		if (z < 0.0f) z = 0.0f;
		/* Largest float below 2^32: avoids an overflowing u32 cast. */
		if (z > 4294967040.0f) z = 4294967040.0f;

		ix = (int)((GS_ORIGIN + sx) * 16.0f);
		iy = (int)((GS_ORIGIN + sy) * 16.0f);
		output[i].x = (u16)ix;
		output[i].y = (u16)iy;
		output[i].z = (u32)z;
	}
}

/* Untextured GS primitives use vertex RGB directly (0..255). */
static void convert_rgbq(color_t *output, int count, const VECTOR *vertices,
			 const VECTOR *colours)
{
	for (int i = 0; i < count; i++) {
		float q = vertices[i][3] != 0.0f ? 1.0f / vertices[i][3] : 1.0f;
		int r = (int)(colours[i][0] * 255.0f);
		int g = (int)(colours[i][1] * 255.0f);
		int b = (int)(colours[i][2] * 255.0f);

		if (r > 255) r = 255;
		if (g > 255) g = 255;
		if (b > 255) b = 255;
		if (r < 0) r = 0;
		if (g < 0) g = 0;
		if (b < 0) b = 0;

		output[i].r = (u8)r;
		output[i].g = (u8)g;
		output[i].b = (u8)b;
		output[i].a = 0x80;
		output[i].q = q;
	}
}

static void init_gs(framebuffer_t *frame, zbuffer_t *z)
{
	frame->width = SCREEN_W;
	frame->height = SCREEN_H;
	frame->mask = 0;
	frame->psm = GS_PSM_32;
	frame->address = graph_vram_allocate(frame->width, frame->height,
					     frame->psm, GRAPH_ALIGN_PAGE);

	z->enable = DRAW_ENABLE;
	z->mask = 0;
	z->method = ZTEST_METHOD_GREATER_EQUAL;
	z->zsm = GS_ZBUF_32;
	z->address = graph_vram_allocate(frame->width, frame->height,
					 z->zsm, GRAPH_ALIGN_PAGE);

	graph_initialize(frame->address, frame->width, frame->height,
			 frame->psm, 0, 0);
}

static void init_drawing_environment(framebuffer_t *frame, zbuffer_t *z)
{
	/* setup_environment + xyoffset + finish need more than 16 qwords. */
	packet_t *packet = packet_init(32, PACKET_NORMAL);
	qword_t *q = packet->data;

	q = draw_setup_environment(q, 0, frame, z);
	q = draw_primitive_xyoffset(q, 0, GS_ORIGIN, GS_ORIGIN);
	q = draw_finish(q);

	dma_channel_send_normal(DMA_CHANNEL_GIF, packet->data,
				q - packet->data, 0, 0);
	dma_wait_fast();
	packet_free(packet);
}

/* A single full-screen sprite is enough for the sky clear. */
static qword_t *clear_screen(qword_t *q, int context,
			     const framebuffer_t *frame)
{
	rect_t clear;

	clear.v0.x = 0.0f;
	clear.v0.y = 0.0f;
	clear.v0.z = 0;
	clear.v1.x = (float)frame->width - 0.9375f;
	clear.v1.y = (float)frame->height - 0.9375f;
	clear.v1.z = 0;
	clear.color.r = SKY_R;
	clear.color.g = SKY_G;
	clear.color.b = SKY_B;
	clear.color.a = 0x80;
	clear.color.q = 1.0f;

	return draw_rect_filled(q, context, &clear);
}

int main(int argc, char *argv[])
{
	framebuffer_t frame;
	zbuffer_t z;
	packet_t *packets[2];
	packet_t *current;
	prim_t prim;
	color_t base;
	VECTOR object_position = { 0.0f, 0.0f, 0.0f, 1.0f };
	VECTOR object_rotation = { 0.0f, 0.0f, 0.0f, 1.0f };
	VECTOR camera_position;
	VECTOR camera_rotation;
	u64 t_prev;
	int context = 0;
	int i;
	int menu_full;
	float spin = 0.0f;
	MATRIX world_screen, identity;
	collider_t dynamic_colliders[OBJECT_MAX_INSTANCES + NPC_MAX];
	int dynamic_count, player_count;
	float walk_phase = 0.0f;

	(void)argc;
	(void)argv;

	dma_channel_initialize(DMA_CHANNEL_GIF, NULL, 0);
	dma_channel_fast_waits(DMA_CHANNEL_GIF);
	init_gs(&frame, &z);
	init_drawing_environment(&frame, &z);

	mesh_init(&map, MAX_MESH_VERTS, MAX_MESH_TRIS, MAX_COLLIDERS);
	build_map(&map);
	mesh_init(&gun, 4096, 2048, 0);
	build_gun(&gun);
	camera_init(&cam);
	objects_init(&objects);
	menu_init(&object_menu);
	combat_init(&combat);
	actors_init(&actors);
	object_menu.actors = &actors;
	combat.actors = &actors;
	for (i = 1; i < WEAPON_COUNT; i++) {
		mesh_init(&weapon_models[i], 1024, 512, 0);
		build_weapon(&weapon_models[i], i);
	}

	draw_v = (VECTOR *)memalign(16, sizeof(VECTOR) * MAX_DRAW_VERTS);
	draw_c = (VECTOR *)memalign(16, sizeof(VECTOR) * MAX_DRAW_VERTS);
	xyz = (xyz_t *)memalign(16, sizeof(xyz_t) * MAX_DRAW_VERTS);
	rgbq = (color_t *)memalign(16, sizeof(color_t) * MAX_DRAW_VERTS);

	packets[0] = packet_init(PACKET_QWORDS, PACKET_NORMAL);
	packets[1] = packet_init(PACKET_QWORDS, PACKET_NORMAL);

	prim.type = PRIM_TRIANGLE;
	prim.shading = PRIM_SHADE_GOURAUD;
	prim.mapping = DRAW_DISABLE;
	prim.fogging = DRAW_DISABLE;
	prim.blending = DRAW_DISABLE;
	prim.antialiasing = DRAW_ENABLE;
	prim.mapping_type = PRIM_MAP_ST;
	prim.colorfix = PRIM_UNFIXED;

	base.r = 0x80;
	base.g = 0x80;
	base.b = 0x80;
	base.a = 0x80;
	base.q = 1.0f;

	create_view_screen(view_screen, graph_aspect_ratio(),
			   -1.25f, 1.25f, -0.90f, 0.90f, 1.0f, 4000.0f);

	t_prev = GetTimerSystemTime();

	for (;;) {
		qword_t *q;
		qword_t *dmatag;
		float dt;
		float fps;
		u64 t_now = GetTimerSystemTime();

		dt = (float)(t_now - t_prev) / 147456000.0f;
		if (dt <= 0.0f) dt = 1.0f / 60.0f;
		if (dt > 0.1f) dt = 0.1f;
		t_prev = t_now;
		fps = 1.0f / dt;
		fps_smooth = fps_smooth * 0.90f + fps * 0.10f;

		/* Actualiza el modo antes de leer el pad para que X no salte
		 * en el mismo frame en que se suelta o lanza un objeto. */
		camera_set_interaction_mode(combat.health <= 0 ? TMOD_INPUT_MENU :
			camera_mode_for_state(object_menu.open, object_menu.placing,
					      objects.manipulating, objects.held));

		dynamic_count = objects_collision_list(&objects, dynamic_colliders,
						       OBJECT_MAX_INSTANCES);
		player_count = dynamic_count;
		for (i = 0; i < NPC_MAX; i++)
			if (actors.npc[i].active && actors.npc[i].health > 0)
				actor_bounds(&actors.npc[i],
					     &dynamic_colliders[player_count++]);
		camera_update_with_colliders(&cam, dt, &map,
					     dynamic_colliders, player_count);
		if (cam.buttons_pressed & TMOD_PAD_SELECT)
			third_person = !third_person;
		if (combat.health <= 0) {
			object_menu.open = object_menu.placing = 0;
			if (cam.buttons_pressed & TMOD_PAD_START) {
				camera_respawn(&cam);
				combat_respawn(&combat);
			}
		} else {
			(void)menu_update(&object_menu, &objects, &cam, &map);
			combat_push_objects(&objects, &cam);
		}
		combat_update(&combat, &cam, &map, &objects, dt,
			      !object_menu.open && combat.health > 0);
		/* La gravity gun solo responde cuando esta equipada. */
		objects_update(&objects, &cam, &map, dt, !object_menu.open &&
			       combat.health > 0 && combat.current == WEAPON_GRAVITY);

		/* Los NPC se detienen mientras el menu cubre la pantalla. */
		if (!object_menu.open || object_menu.placing)
			actors_update(&actors, &cam, &combat.health, &map,
				      dynamic_colliders, dynamic_count, dt);

		/* El modo se aplica en el siguiente frame: el pad de este frame
		 * ya fue leido por camera_update_with_colliders. */
		camera_set_interaction_mode(combat.health <= 0 ? TMOD_INPUT_MENU :
			camera_mode_for_state(object_menu.open, object_menu.placing,
					      objects.manipulating, objects.held));

		camera_position[0] = cam.pos[0];
		camera_position[1] = cam.pos[1];
		camera_position[2] = cam.pos[2];
		camera_position[3] = 1.0f;
		if (third_person)
			third_person_camera(camera_position, &cam, &map);
		camera_rotation[0] = cam.pitch;
		camera_rotation[1] = cam.yaw;
		camera_rotation[2] = 0.0f;
		camera_rotation[3] = 1.0f;

		create_local_world(local_world, object_position, object_rotation);
		create_world_view(world_view, camera_position, camera_rotation);
		/* Apuntar acerca la vista del mundo (no la del arma). */
		{
			float zoom = combat.aiming ? 0.65f : 1.0f;
			create_view_screen(world_screen, graph_aspect_ratio(),
					   -1.25f * zoom, 1.25f * zoom,
					   -0.90f * zoom, 0.90f * zoom, 1.0f, 4000.0f);
		}
		create_local_screen(local_screen, local_world, world_view, world_screen);
		menu_full = object_menu.open && !object_menu.placing;
		matrix_unit(identity);

		current = packets[context];
		dmatag = current->data;
		q = dmatag + 1;

		q = draw_disable_tests(q, 0, &z);
		q = clear_screen(q, 0, &frame);
		if (menu_full) {
			rect_t white;
			white.v0.x = 0.0f; white.v0.y = 0.0f; white.v0.z = 0;
			white.v1.x = SCREEN_W; white.v1.y = SCREEN_H; white.v1.z = 0;
			white.color = hud_color(245, 245, 245, 128);
			q = draw_rect_filled(q, 0, &white);
		}
		q = draw_enable_tests(q, 0, &z);

		/* Con el menu abierto se reserva espacio para sus rectangulos. */
		draw_limit = object_menu.open ? 20000 : MAX_DRAW_VERTS;
		draw_n = 0;
		for (i = 0; !menu_full && i < map.tri_count; i++) {
			emit_tri(local_screen, &map.verts[map.tris[i * 3]],
				 &map.verts[map.tris[i * 3 + 1]],
				 &map.verts[map.tris[i * 3 + 2]], map.cols[map.tris[i * 3]]);
		}

		if (!menu_full) {
			const mesh_t *model = combat.current == WEAPON_GRAVITY ?
				&gun : &weapon_models[combat.current];
			VECTOR offset = { 0.0f, 0.0f, 0.0f, 1.0f };
			MATRIX place, held_screen;

			/* Instancias y preview comparten el clipping del mapa. */
			objects_render(&objects, world_view, world_screen,
				       object_triangle_adapter, NULL);
			objects_render_preview(&objects, &object_menu, world_view,
					       world_screen, object_triangle_adapter, NULL);
			/* local_world es la identidad: local_screen es mundo->pantalla. */
			combat_render(&combat, &cam, local_screen,
				      object_triangle_adapter, NULL);
			actors_render(&actors, local_screen,
				      object_triangle_adapter, NULL);
			if (third_person) {
				float feet[3] = { cam.pos[0],
					cam.pos[1] - TMOD_EYE_HEIGHT, cam.pos[2] };
				float speed = sqrtf(cam.velocity[0] * cam.velocity[0] +
						    cam.velocity[2] * cam.velocity[2]);
				if (speed > 1.0f) walk_phase += dt * speed * 0.14f;
				actor_draw(local_screen, feet, cam.yaw,
					   object_menu.player_model, walk_phase,
					   speed > 1.0f ? 1.0f : 0.0f, 0.0f,
					   combat.health > 0 ? 0.0f : 1.5f,
					   combat.current != WEAPON_GRAVITY,
					   object_triangle_adapter, NULL);
			}

			/* Arma en espacio de camara, con retroceso y apuntado. */
			if (combat.aiming) {
				offset[0] = -1.20f;
				offset[1] = 0.25f;
			}
			offset[2] = combat.recoil * 0.25f;
			if (combat.reload > 0.0f) offset[1] = -0.5f;
			create_local_world(place, offset, object_rotation);
			create_local_screen(held_screen, place, identity, view_screen);
			for (i = 0; combat.health > 0 && !third_person &&
				    i < model->tri_count; i++) {
				const int *t = &model->tris[i * 3];
				emit_tri(held_screen, &model->verts[t[0]],
					 &model->verts[t[1]], &model->verts[t[2]],
					 model->cols[t[0]]);
			}
		} else if (object_menu.tab != MENU_TAB_OBJECTS) {
			/* Modelo girando y caminando en el recuadro derecho. */
			float feet[3] = { 0.0f, 0.0f, 0.0f };
			VECTOR pos = { 0.0f, -17.0f, -42.0f, 1.0f };
			VECTOR rot = { 0.0f, 0.0f, 0.0f, 1.0f };
			MATRIX place, preview;

			spin += dt * 1.2f;
			if (spin > 6.2831853f) spin -= 6.2831853f;
			walk_phase += dt * 7.0f;
			create_local_world(place, pos, rot);
			create_local_screen(preview, place, identity, view_screen);
			for (i = 0; i < 4; i++)
				preview[i * 4] += 0.375f * preview[i * 4 + 3];
			actor_draw(preview, feet, spin,
				   object_menu.tab == MENU_TAB_NPC ?
				   object_menu.npc_model : object_menu.player_cursor,
				   walk_phase, 1.0f, 0.0f, 0.0f, 0,
				   object_triangle_adapter, NULL);
		} else {
			/* Vista 3D giratoria del objeto seleccionado. */
			const object_type_t *type = &objects.types[object_menu.selected];
			const collider_t *b = &type->bounds;
			VECTOR pos = { 0.0f, 0.0f, 0.0f, 1.0f };
			VECTOR rot = { 0.35f, 0.0f, 0.0f, 1.0f };
			MATRIX place, preview;

			spin += dt * 1.2f;
			if (spin > 6.2831853f) spin -= 6.2831853f;
			rot[1] = spin;
			pos[2] = -2.8f * sqrtf(b->x1 * b->x1 + b->y1 * b->y1 +
					       b->z1 * b->z1);
			create_local_world(place, pos, rot);
			create_local_screen(preview, place, identity, view_screen);
			/* Baja la imagen al recuadro inferior del menu. */
			for (i = 0; i < 4; i++)
				preview[i * 4 + 1] += -0.36f * preview[i * 4 + 3];
			for (i = 0; i < type->mesh.tri_count; i++) {
				const int *t = &type->mesh.tris[i * 3];
				emit_tri(preview, &type->mesh.verts[t[0]],
					 &type->mesh.verts[t[1]],
					 &type->mesh.verts[t[2]], type->mesh.cols[t[0]]);
			}
		}

		if (draw_n > 0) {
			convert_xyz(xyz, draw_n, draw_v, frame.width, frame.height);
			convert_rgbq(rgbq, draw_n, draw_v, draw_c);

			q = draw_prim_start(q, 0, &prim, &base);
			for (i = 0; i < draw_n; i++) {
				q->dw[0] = rgbq[i].rgbaq;
				q->dw[1] = xyz[i].xyz;
				q++;
			}
			q = draw_prim_end(q, 2, DRAW_RGBAQ_REGLIST);
		}

		q = draw_disable_tests(q, 0, &z);
		if (!menu_full && combat.health > 0 &&
		    (object_menu.open || combat.current == WEAPON_GRAVITY))
			q = objects_draw_overlay(q, 0, &objects, &object_menu,
						 local_screen, frame.width,
						 frame.height);
		if (!object_menu.open)
			q = hud_draw(q, 0, fps_smooth, &combat);
		q = menu_draw(q, 0, &object_menu, &objects);
		q = draw_finish(q);

		DMATAG_END(dmatag, (q - current->data) - 1, 0, 0, 0);
		dma_wait_fast();
		dma_channel_send_chain(DMA_CHANNEL_GIF, current->data,
				       q - current->data, 0, 0);

		context ^= 1;
		draw_wait_finish();
		graph_wait_vsync();
	}

	return 0;
}
