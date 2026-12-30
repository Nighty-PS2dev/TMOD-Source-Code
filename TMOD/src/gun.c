/*
 * TMOD - Gravity gun viewmodel
 *
 * Modelo procedural inspirado en la referencia: cuerpo oscuro, nucleo cian
 * y garras delanteras. Se construye en local y al final se coloca en espacio
 * de camara. No tiene colision ni funcionalidad.
 */

#include <math.h>
#include <tamtypes.h>
#include <math3d.h>

#include "tmod.h"

#define GUN_SCALE  0.62f
#define GUN_X      1.25f
#define GUN_Y     -0.85f
#define GUN_Z     -2.50f
#define GUN_YAW    0.55f
#define GUN_ROLL  -0.12f
#define GUN_PI 3.14159265358979323846f

#define GUN_BLACK  C(0.035f, 0.045f, 0.050f)
#define GUN_DARK   C(0.20f, 0.23f, 0.24f)
#define GUN_MID    C(0.36f, 0.40f, 0.42f)
#define GUN_LIGHT  C(0.55f, 0.58f, 0.60f)
#define GUN_CYAN   C(0.05f, 0.85f, 0.95f)
#define GUN_GLOW   C(0.40f, 1.00f, 1.00f)

static void gun_v(VECTOR out, float x, float y, float z)
{
	out[0] = x;
	out[1] = y;
	out[2] = z;
	out[3] = 1.0f;
}

static void gun_box(mesh_t *m, float x0, float y0, float z0,
		    float x1, float y1, float z1, VECTOR col)
{
	mesh_box(m, x0, y0, z0, x1, y1, z1, col);
}

/* Viga rectangular entre dos puntos; w/h son medios espesores. */
static void gun_beam(mesh_t *m, float ax, float ay, float az,
		     float bx, float by, float bz, float w, float h, VECTOR col)
{
	VECTOR a0, a1, a2, a3, b0, b1, b2, b3;

	gun_v(a0, ax - w, ay - h, az);
	gun_v(a1, ax + w, ay - h, az);
	gun_v(a2, ax + w, ay + h, az);
	gun_v(a3, ax - w, ay + h, az);
	gun_v(b0, bx - w, by - h, bz);
	gun_v(b1, bx + w, by - h, bz);
	gun_v(b2, bx + w, by + h, bz);
	gun_v(b3, bx - w, by + h, bz);

	mesh_quad(m, a0, b0, b1, a1, col);
	mesh_quad(m, a1, b1, b2, a2, col);
	mesh_quad(m, a2, b2, b3, a3, col);
	mesh_quad(m, a3, b3, b0, a0, col);
	mesh_quad(m, a0, a1, a2, a3, col);
	mesh_quad(m, b0, b3, b2, b1, col);
}

/* Cilindro de ocho lados alineado con el eje Z del arma. */
static void gun_cylinder(mesh_t *m, float cx, float cy, float radius,
			 float z0, float z1, VECTOR col)
{
	int i;
	const int segments = 8;

	for (i = 0; i < segments; i++) {
		float a0 = (float)(2.0 * GUN_PI * i / segments);
		float a1 = (float)(2.0 * GUN_PI * (i + 1) / segments);
		float c0 = cosf(a0), s0 = sinf(a0);
		float c1 = cosf(a1), s1 = sinf(a1);
		VECTOR p0, p1, p2, p3, center0, center1;

		gun_v(p0, cx + c0 * radius, cy + s0 * radius, z0);
		gun_v(p1, cx + c1 * radius, cy + s1 * radius, z0);
		gun_v(p2, cx + c1 * radius, cy + s1 * radius, z1);
		gun_v(p3, cx + c0 * radius, cy + s0 * radius, z1);
		gun_v(center0, cx, cy, z0);
		gun_v(center1, cx, cy, z1);

		mesh_quad(m, p0, p1, p2, p3, col);
		mesh_tri(m, center0, p1, p0, col);
		mesh_tri(m, center1, p3, p2, col);
	}
}

/* Escala, giro leve y colocacion en la mano derecha de la camara. */
static void place_gun(mesh_t *m, float yaw)
{
	float cy = cosf(yaw), sy = sinf(yaw);
	float cr = cosf(GUN_ROLL), sr = sinf(GUN_ROLL);
	int i;

	for (i = 0; i < m->vert_count; i++) {
		float x = m->verts[i][0] * GUN_SCALE;
		float y = m->verts[i][1] * GUN_SCALE;
		float z = m->verts[i][2] * GUN_SCALE;
		float x1 = cy * x + sy * z;
		float z1 = -sy * x + cy * z;
		float x2 = cr * x1 - sr * y;
		float y2 = sr * x1 + cr * y;

		m->verts[i][0] = x2 + GUN_X;
		m->verts[i][1] = y2 + GUN_Y;
		m->verts[i][2] = z1 + GUN_Z;
	}
}

void build_gun(mesh_t *m)
{
	/* Cuerpo principal y culata. */
	gun_box(m, -0.42f, -0.28f, -0.95f, 0.42f, 0.28f, 0.85f, GUN_DARK);
	gun_box(m, -0.34f,  0.28f, -0.80f, 0.34f, 0.48f, 0.65f, GUN_MID);
	gun_box(m, -0.30f, -0.58f, -0.20f, 0.30f, -0.28f, 0.60f, GUN_DARK);
	gun_box(m, -0.20f, -0.88f, -0.05f, 0.20f, -0.55f, 0.35f, GUN_BLACK);
	gun_box(m, -0.36f, -0.20f,  0.55f, 0.36f, 0.20f, 0.95f, GUN_LIGHT);
	gun_box(m, -0.18f,  0.48f,  0.10f, 0.18f, 0.65f, 0.55f, GUN_BLACK);

	/* Nucleo energetico expuesto y anillos oscuros. */
	gun_cylinder(m, 0.0f, 0.0f, 0.30f, -1.85f, -0.45f, GUN_CYAN);
	gun_cylinder(m, 0.0f, 0.0f, 0.36f, -1.35f, -1.20f, GUN_DARK);
	gun_cylinder(m, 0.0f, 0.0f, 0.36f, -0.60f, -0.45f, GUN_DARK);
	gun_cylinder(m, 0.0f, 0.0f, 0.34f, -1.90f, -1.82f, GUN_CYAN);
	gun_cylinder(m, 0.0f, 0.0f, 0.17f, -1.98f, -1.88f, GUN_GLOW);

	/* Carcasa abierta alrededor del nucleo. */
	gun_box(m, -0.42f, -0.34f, -1.15f, -0.28f, 0.34f, -0.75f, GUN_MID);
	gun_box(m,  0.28f, -0.34f, -1.15f,  0.42f, 0.34f, -0.75f, GUN_MID);
	gun_box(m, -0.28f,  0.28f, -1.15f,  0.28f, 0.42f, -0.75f, GUN_MID);
	gun_box(m, -0.28f, -0.42f, -1.15f,  0.28f, -0.28f, -0.75f, GUN_MID);
	gun_box(m, -0.45f, -0.08f, -1.10f, -0.34f, 0.08f, -0.80f, GUN_CYAN);
	gun_box(m,  0.34f, -0.08f, -1.10f,  0.45f, 0.08f, -0.80f, GUN_CYAN);

	/* Cuatro garras largas que se abren hacia delante. */
	gun_beam(m, -0.30f,  0.28f, -1.00f, -0.85f,  0.72f, -2.45f, 0.085f, 0.085f, GUN_DARK);
	gun_beam(m,  0.30f,  0.28f, -1.00f,  0.85f,  0.72f, -2.45f, 0.085f, 0.085f, GUN_DARK);
	gun_beam(m, -0.30f, -0.28f, -1.00f, -0.85f, -0.72f, -2.45f, 0.085f, 0.085f, GUN_DARK);
	gun_beam(m,  0.30f, -0.28f, -1.00f,  0.85f, -0.72f, -2.45f, 0.085f, 0.085f, GUN_DARK);

	/* Punta cian de las garras. */
	gun_beam(m, -0.85f,  0.72f, -2.45f, -0.94f,  0.79f, -2.68f, 0.055f, 0.055f, GUN_GLOW);
	gun_beam(m,  0.85f,  0.72f, -2.45f,  0.94f,  0.79f, -2.68f, 0.055f, 0.055f, GUN_GLOW);
	gun_beam(m, -0.85f, -0.72f, -2.45f, -0.94f, -0.79f, -2.68f, 0.055f, 0.055f, GUN_GLOW);
	gun_beam(m,  0.85f, -0.72f, -2.45f,  0.94f, -0.79f, -2.68f, 0.055f, 0.055f, GUN_GLOW);

	place_gun(m, GUN_YAW);
}

/* Modelos en mano: 1 pistola, 2 escopeta, 3 rifle, 4 lanzamisiles. */
void build_weapon(mesh_t *m, int type)
{
	VECTOR dark = { 0.16f, 0.16f, 0.17f, 1.0f };
	VECTOR gray = { 0.42f, 0.43f, 0.45f, 1.0f };
	VECTOR orange = { 1.0f, 0.52f, 0.06f, 1.0f };

	/* Empunadura comun. */
	gun_box(m, -0.18f, -0.90f,  0.10f, 0.18f, -0.20f, 0.55f, dark);
	switch (type) {
	case 1:
		gun_box(m, -0.22f, -0.20f, -0.90f, 0.22f, 0.22f, 0.65f, gray);
		gun_box(m, -0.05f,  0.22f, -0.85f, 0.05f, 0.34f, -0.72f, orange);
		gun_cylinder(m, 0.0f, 0.02f, 0.10f, -1.05f, -0.90f, dark);
		break;
	case 2:
		gun_box(m, -0.28f, -0.25f, -0.40f, 0.28f, 0.22f, 0.90f, gray);
		gun_cylinder(m, 0.0f, 0.08f, 0.14f, -2.00f, -0.40f, dark);
		gun_cylinder(m, 0.0f, -0.18f, 0.11f, -1.70f, -0.40f, gray);
		gun_box(m, -0.22f, -0.34f, -1.35f, 0.22f, -0.06f, -0.75f, orange);
		break;
	case 3:
		gun_box(m, -0.24f, -0.24f, -0.80f, 0.24f, 0.24f, 0.90f, gray);
		gun_cylinder(m, 0.0f, 0.02f, 0.09f, -1.95f, -0.80f, dark);
		gun_box(m, -0.14f, -0.85f, -0.55f, 0.14f, -0.24f, -0.20f, orange);
		gun_box(m, -0.10f,  0.24f, -0.30f, 0.10f, 0.46f, 0.30f, dark);
		break;
	default:
		gun_cylinder(m, 0.0f, 0.15f, 0.42f, -1.80f, 0.90f, gray);
		gun_cylinder(m, 0.0f, 0.15f, 0.48f, -1.95f, -1.75f, orange);
		gun_cylinder(m, 0.0f, 0.15f, 0.48f, 0.70f, 0.95f, dark);
		gun_box(m, -0.12f,  0.55f, -0.50f, 0.12f, 0.80f, 0.10f, dark);
		break;
	}
	place_gun(m, 0.12f);
}
