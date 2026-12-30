/*
 * TMOD - TM Construct
 * Mapa procedural: una zona grande, continua y con recorridos claros.
 *
 * Todo se genera con codigo. Las cajas del mapa tambien generan colisiones
 * AABB; el mesh del arma se crea con capacidad de colision cero.
 */

#include <stdlib.h>
#include <malloc.h>
#include <math.h>
#include <string.h>

#include <tamtypes.h>
#include <math3d.h>

#include "tmod.h"

/* Luz direccional (se normaliza en mesh_init). */
static VECTOR light_dir = { 0.40f, 0.90f, 0.35f, 0.0f };

/* ------------------------------------------------------------------ */
/*  Mesh                                                               */
/* ------------------------------------------------------------------ */

void mesh_init(mesh_t *m, int max_verts, int max_tris, int max_colliders)
{
	m->vert_count = 0;
	m->tri_count = 0;
	m->collider_count = 0;
	m->vert_capacity = max_verts;
	m->tri_capacity = max_tris;
	m->collider_capacity = max_colliders;

	m->verts = max_verts > 0 ?
		(VECTOR *)memalign(16, sizeof(VECTOR) * max_verts) : NULL;
	m->cols = max_verts > 0 ?
		(VECTOR *)memalign(16, sizeof(VECTOR) * max_verts) : NULL;
	m->tris = max_tris > 0 ?
		(int *)memalign(16, sizeof(int) * max_tris * 3) : NULL;
	m->colliders = max_colliders > 0 ?
		(collider_t *)memalign(16, sizeof(collider_t) * max_colliders) : NULL;

	float len = sqrtf(light_dir[0] * light_dir[0] +
			  light_dir[1] * light_dir[1] +
			  light_dir[2] * light_dir[2]);
	if (len > 0.0f) {
		light_dir[0] /= len;
		light_dir[1] /= len;
		light_dir[2] /= len;
	}
}

void mesh_free(mesh_t *m)
{
	free(m->verts);
	free(m->cols);
	free(m->tris);
	free(m->colliders);
	memset(m, 0, sizeof(*m));
}

/* Aplica la luz ambiental + difusa a un color base. */
static void shade(VECTOR base, float nx, float ny, float nz, VECTOR out)
{
	float d = nx * light_dir[0] + ny * light_dir[1] + nz * light_dir[2];
	float s;

	if (d < 0.0f) d = 0.0f;
	s = 0.58f + 0.52f * d;

	out[0] = base[0] * s;
	out[1] = base[1] * s;
	out[2] = base[2] * s;
	out[3] = 1.0f;

	if (out[0] > 1.0f) out[0] = 1.0f;
	if (out[1] > 1.0f) out[1] = 1.0f;
	if (out[2] > 1.0f) out[2] = 1.0f;
}

static int add_vert(mesh_t *m, VECTOR p, VECTOR c)
{
	int i;

	if (m->vert_count >= m->vert_capacity) return -1;
	i = m->vert_count++;

	m->verts[i][0] = p[0]; m->verts[i][1] = p[1];
	m->verts[i][2] = p[2]; m->verts[i][3] = 1.0f;

	m->cols[i][0] = c[0]; m->cols[i][1] = c[1];
	m->cols[i][2] = c[2]; m->cols[i][3] = 1.0f;

	return i;
}

static void add_tri(mesh_t *m, int i0, int i1, int i2)
{
	int t;

	if (m->tri_count >= m->tri_capacity) return;
	t = m->tri_count * 3;
	m->tris[t] = i0;
	m->tris[t + 1] = i1;
	m->tris[t + 2] = i2;
	m->tri_count++;
}

static void add_collider(mesh_t *m, float x0, float y0, float z0,
			 float x1, float y1, float z1)
{
	collider_t *c;

	if (m->collider_count >= m->collider_capacity) return;
	c = &m->colliders[m->collider_count++];
	c->x0 = x0 < x1 ? x0 : x1;
	c->x1 = x0 < x1 ? x1 : x0;
	c->y0 = y0 < y1 ? y0 : y1;
	c->y1 = y0 < y1 ? y1 : y0;
	c->z0 = z0 < z1 ? z0 : z1;
	c->z1 = z0 < z1 ? z1 : z0;
}

/* Normal de un cuadrilatero (a,b,c,d en sentido antihorario vista de frente). */
static void quad_normal(VECTOR a, VECTOR b, VECTOR d, float *nx, float *ny, float *nz)
{
	float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
	float vx = d[0] - a[0], vy = d[1] - a[1], vz = d[2] - a[2];
	float nx_, ny_, nz_, len;

	nx_ = uy * vz - uz * vy;
	ny_ = uz * vx - ux * vz;
	nz_ = ux * vy - uy * vx;

	len = sqrtf(nx_ * nx_ + ny_ * ny_ + nz_ * nz_);
	if (len > 0.0f) {
		nx_ /= len; ny_ /= len; nz_ /= len;
	}

	*nx = nx_; *ny = ny_; *nz = nz_;
}

void mesh_quad(mesh_t *m, VECTOR a, VECTOR b, VECTOR c, VECTOR d, VECTOR base)
{
	float nx, ny, nz;
	VECTOR col;
	int i0, i1, i2, i3;

	quad_normal(a, b, d, &nx, &ny, &nz);
	shade(base, nx, ny, nz, col);

	i0 = add_vert(m, a, col);
	i1 = add_vert(m, b, col);
	i2 = add_vert(m, c, col);
	i3 = add_vert(m, d, col);
	if (i0 < 0 || i1 < 0 || i2 < 0 || i3 < 0) return;

	add_tri(m, i0, i1, i2);
	add_tri(m, i0, i2, i3);
}

void mesh_tri(mesh_t *m, VECTOR a, VECTOR b, VECTOR c, VECTOR base)
{
	float nx, ny, nz, len;
	VECTOR col;
	int i0, i1, i2;

	/* normal = (b-a) x (c-a) */
	float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
	float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];

	nx = uy * vz - uz * vy;
	ny = uz * vx - ux * vz;
	nz = ux * vy - uy * vx;

	len = sqrtf(nx * nx + ny * ny + nz * nz);
	if (len > 0.0f) { nx /= len; ny /= len; nz /= len; }

	shade(base, nx, ny, nz, col);

	i0 = add_vert(m, a, col);
	i1 = add_vert(m, b, col);
	i2 = add_vert(m, c, col);
	if (i0 < 0 || i1 < 0 || i2 < 0) return;
	add_tri(m, i0, i1, i2);
}

/* Caja de (x0,y0,z0) a (x1,y1,z1). */
void mesh_box(mesh_t *m, float x0, float y0, float z0,
	      float x1, float y1, float z1, VECTOR base)
{
	/* techo (+Y) */
	mesh_quad(m, V(x0, y1, z0), V(x0, y1, z1), V(x1, y1, z1), V(x1, y1, z0), base);
	/* suelo (-Y) */
	mesh_quad(m, V(x0, y0, z0), V(x1, y0, z0), V(x1, y0, z1), V(x0, y0, z1), base);
	/* +X */
	mesh_quad(m, V(x1, y0, z0), V(x1, y1, z0), V(x1, y1, z1), V(x1, y0, z1), base);
	/* -X */
	mesh_quad(m, V(x0, y0, z0), V(x0, y0, z1), V(x0, y1, z1), V(x0, y1, z0), base);
	/* +Z */
	mesh_quad(m, V(x0, y0, z1), V(x1, y0, z1), V(x1, y1, z1), V(x0, y1, z1), base);
	/* -Z */
	mesh_quad(m, V(x0, y0, z0), V(x0, y1, z0), V(x1, y1, z0), V(x1, y0, z0), base);

	add_collider(m, x0, y0, z0, x1, y1, z1);
}

/*
 * Rampa visual (prisma triangular). La colision de rampas se agregara cuando
 * se necesite; el mapa actual usa escaleras con colision AABB.
 */
void mesh_wedge(mesh_t *m, float x0, float x1,
		float z0, float z1, float y0, float y1, VECTOR base)
{
	mesh_quad(m, V(x0, y0, z0), V(x1, y0, z0), V(x1, y1, z1), V(x0, y1, z1), base);
	mesh_quad(m, V(x0, y0, z1), V(x1, y0, z1), V(x1, y1, z1), V(x0, y1, z1), base);
	mesh_tri(m, V(x0, y0, z0), V(x0, y1, z1), V(x0, y0, z1), base);
	mesh_tri(m, V(x1, y0, z0), V(x1, y0, z1), V(x1, y1, z1), base);
}

/* ------------------------------------------------------------------ */
/*  Mapa "TM Construct"                                                */
/* ------------------------------------------------------------------ */

#define COL_GROUND_A  C(0.34f, 0.43f, 0.25f)
#define COL_GROUND_B  C(0.30f, 0.39f, 0.23f)
#define COL_PATH      C(0.53f, 0.55f, 0.51f)
#define COL_PLAZA     C(0.61f, 0.62f, 0.57f)
#define COL_CONCRETE  C(0.62f, 0.65f, 0.66f)
#define COL_METAL     C(0.43f, 0.49f, 0.53f)
#define COL_DARK      C(0.25f, 0.29f, 0.32f)
#define COL_TOWER     C(0.72f, 0.75f, 0.77f)
#define COL_WALL      C(0.48f, 0.52f, 0.54f)
#define COL_WATER     C(0.12f, 0.36f, 0.66f)
#define COL_RED       C(0.78f, 0.18f, 0.15f)
#define COL_BENCH     C(0.36f, 0.40f, 0.42f)

static void ground_quad(mesh_t *m, float x0, float z0,
			float x1, float z1, float y, VECTOR col)
{
	mesh_quad(m, V(x0, y, z0), V(x0, y, z1),
		  V(x1, y, z1), V(x1, y, z0), col);
}

void build_map(mesh_t *m)
{
	int i, j;

	/* Suelo de 1200 x 1200, dividido en seis franjas por eje. */
	for (i = 0; i < 6; i++) {
		for (j = 0; j < 6; j++) {
			float x0 = -TMOD_MAP_HALF + i * 200.0f;
			float z0 = -TMOD_MAP_HALF + j * 200.0f;
			ground_quad(m, x0, z0, x0 + 200.0f, z0 + 200.0f, 0.0f,
				    ((i + j) & 1) ? COL_GROUND_A : COL_GROUND_B);
		}
	}

	/* Recorridos continuos: avenida principal, cruce y plazas. */
	ground_quad(m, -55.0f, -560.0f, 55.0f, 560.0f, 0.08f, COL_PATH);
	ground_quad(m, -560.0f, -50.0f, 560.0f, 50.0f, 0.10f, COL_PATH);
	ground_quad(m, -150.0f, 360.0f, 150.0f, 580.0f, 0.12f, COL_PLAZA);
	ground_quad(m, -150.0f, -580.0f, 150.0f, -360.0f, 0.12f, COL_PLAZA);
	ground_quad(m, -460.0f, 150.0f, -55.0f, 250.0f, 0.11f, COL_PATH);
	ground_quad(m, 55.0f, 150.0f, 500.0f, 250.0f, 0.11f, COL_PATH);

	/* Muros perimetrales continuos, no objetos sueltos. */
	mesh_box(m, -600.0f, 0.0f, -600.0f, -580.0f, 45.0f, 600.0f, COL_WALL);
	mesh_box(m,  580.0f, 0.0f, -600.0f,  600.0f, 45.0f, 600.0f, COL_WALL);
	mesh_box(m, -600.0f, 0.0f, -600.0f,  600.0f, 45.0f, -580.0f, COL_WALL);
	mesh_box(m, -600.0f, 0.0f,  580.0f,  600.0f, 45.0f,  600.0f, COL_WALL);

	/* Dos bancos alineados en la plaza de spawn. */
	mesh_box(m, -145.0f, 0.0f, 420.0f, -105.0f, 18.0f, 460.0f, COL_BENCH);
	mesh_box(m,  105.0f, 0.0f, 420.0f,  145.0f, 18.0f, 460.0f, COL_BENCH);

	/* Zona de construccion: escaleras anchas hasta una plataforma. */
	for (i = 0; i < 8; i++) {
		float z1 = 300.0f - i * 24.0f;
		float z0 = z1 - 24.0f;
		float h = (i + 1) * 10.0f;
		mesh_box(m, -300.0f, 0.0f, z0, -160.0f, h, z1, COL_CONCRETE);
	}
	mesh_box(m, -300.0f, 72.0f, 20.0f, 180.0f, 80.0f, 108.0f, COL_METAL);

	/* Pasarela elevada que conecta construccion con la torre. */
	mesh_box(m, 120.0f, 72.0f, -360.0f, 220.0f, 80.0f, 108.0f, COL_METAL);
	mesh_box(m, -285.0f, 0.0f, 35.0f, -265.0f, 72.0f, 55.0f, COL_DARK);
	mesh_box(m,  155.0f, 0.0f, 35.0f,  175.0f, 72.0f, 55.0f, COL_DARK);
	mesh_box(m,  130.0f, 0.0f, -340.0f, 150.0f, 72.0f, -320.0f, COL_DARK);
	mesh_box(m,  195.0f, 0.0f, -340.0f, 215.0f, 72.0f, -320.0f, COL_DARK);
	mesh_box(m, -105.0f, 0.0f, 35.0f, -85.0f, 72.0f, 55.0f, COL_DARK);
	mesh_box(m,   35.0f, 0.0f, 35.0f,  55.0f, 72.0f, 55.0f, COL_DARK);
	mesh_box(m,  130.0f, 0.0f, -180.0f, 150.0f, 72.0f, -160.0f, COL_DARK);
	mesh_box(m,  195.0f, 0.0f, -180.0f, 215.0f, 72.0f, -160.0f, COL_DARK);

	/* Torre escalonada como punto de referencia del norte. */
	mesh_box(m, 220.0f, 0.0f, -420.0f, 340.0f, 80.0f, -300.0f, COL_TOWER);
	mesh_box(m, 240.0f, 80.0f, -400.0f, 320.0f, 160.0f, -320.0f, COL_TOWER);
	mesh_box(m, 260.0f, 160.0f, -380.0f, 300.0f, 240.0f, -340.0f, COL_TOWER);

	/* Estanque lateral con borde y puente integrado en el recorrido. */
	ground_quad(m, 260.0f, 120.0f, 460.0f, 300.0f, 0.25f, COL_WATER);
	mesh_box(m, 240.0f, 0.0f, 110.0f, 480.0f, 8.0f, 120.0f, COL_CONCRETE);
	mesh_box(m, 240.0f, 0.0f, 300.0f, 480.0f, 8.0f, 310.0f, COL_CONCRETE);
	mesh_box(m, 240.0f, 0.0f, 120.0f, 260.0f, 8.0f, 190.0f, COL_CONCRETE);
	mesh_box(m, 240.0f, 0.0f, 230.0f, 260.0f, 8.0f, 300.0f, COL_CONCRETE);
	mesh_box(m, 460.0f, 0.0f, 120.0f, 480.0f, 8.0f, 190.0f, COL_CONCRETE);
	mesh_box(m, 460.0f, 0.0f, 230.0f, 480.0f, 8.0f, 300.0f, COL_CONCRETE);
	mesh_box(m, 240.0f, 0.0f, 190.0f, 480.0f, 1.2f, 230.0f, COL_PATH);

	/* Puerta roja como destino de la avenida, con paso libre en el centro. */
	mesh_box(m, -90.0f, 0.0f, -540.0f, -55.0f, 70.0f, -510.0f, COL_RED);
	mesh_box(m,  55.0f, 0.0f, -540.0f,  90.0f, 70.0f, -510.0f, COL_RED);
	mesh_box(m, -90.0f, 60.0f, -540.0f,  90.0f, 76.0f, -510.0f, COL_RED);
}
