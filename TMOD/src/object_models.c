/*
 * TMOD - Catalogo procedural de 15 objetos
 * Modelos low-poly con detalles de color; las imgs son referencia visual.
 */

#include <math.h>
#include <tamtypes.h>
#include <math3d.h>

#include "objects.h"

#define PI 3.14159265358979323846f

static void set_v(VECTOR out, float x, float y, float z)
{
	out[0] = x; out[1] = y; out[2] = z; out[3] = 1.0f;
}

static void set_color(VECTOR out, float r, float g, float b)
{
	out[0] = r; out[1] = g; out[2] = b; out[3] = 1.0f;
}

static void obj_box(mesh_t *m, float x0, float y0, float z0,
		    float x1, float y1, float z1, VECTOR col)
{
	mesh_box(m, x0, y0, z0, x1, y1, z1, col);
}

/* Viga rectangular entre dos puntos, useful para refuerzos y cables. */
static void obj_beam(mesh_t *m, float ax, float ay, float az,
		     float bx, float by, float bz, float w, float h, VECTOR col)
{
	VECTOR a0, a1, a2, a3, b0, b1, b2, b3;
	set_v(a0, ax - w, ay - h, az); set_v(a1, ax + w, ay - h, az);
	set_v(a2, ax + w, ay + h, az); set_v(a3, ax - w, ay + h, az);
	set_v(b0, bx - w, by - h, bz); set_v(b1, bx + w, by - h, bz);
	set_v(b2, bx + w, by + h, bz); set_v(b3, bx - w, by + h, bz);
	mesh_quad(m, a0, b0, b1, a1, col);
	mesh_quad(m, a1, b1, b2, a2, col);
	mesh_quad(m, a2, b2, b3, a3, col);
	mesh_quad(m, a3, b3, b0, a0, col);
	mesh_quad(m, a0, a1, a2, a3, col);
	mesh_quad(m, b0, b3, b2, b1, col);
}

static void obj_cyl_z(mesh_t *m, float cx, float cy, float z0, float z1,
		      float radius, int segments, VECTOR col)
{
	int i;
	for (i = 0; i < segments; i++) {
		float a0 = 2.0f * PI * i / segments;
		float a1 = 2.0f * PI * (i + 1) / segments;
		VECTOR p0, p1, p2, p3, c0, c1;
		set_v(p0, cx + cosf(a0) * radius, cy + sinf(a0) * radius, z0);
		set_v(p1, cx + cosf(a1) * radius, cy + sinf(a1) * radius, z0);
		set_v(p2, cx + cosf(a1) * radius, cy + sinf(a1) * radius, z1);
		set_v(p3, cx + cosf(a0) * radius, cy + sinf(a0) * radius, z1);
		set_v(c0, cx, cy, z0); set_v(c1, cx, cy, z1);
		mesh_quad(m, p0, p1, p2, p3, col);
		mesh_tri(m, c0, p1, p0, col);
		mesh_tri(m, c1, p3, p2, col);
	}
}

static void obj_cyl_y(mesh_t *m, float cx, float cz, float y0, float y1,
		      float radius, int segments, VECTOR col)
{
	int i;
	for (i = 0; i < segments; i++) {
		float a0 = 2.0f * PI * i / segments;
		float a1 = 2.0f * PI * (i + 1) / segments;
		VECTOR p0, p1, p2, p3, c0, c1;
		set_v(p0, cx + cosf(a0) * radius, y0, cz + sinf(a0) * radius);
		set_v(p1, cx + cosf(a1) * radius, y0, cz + sinf(a1) * radius);
		set_v(p2, cx + cosf(a1) * radius, y1, cz + sinf(a1) * radius);
		set_v(p3, cx + cosf(a0) * radius, y1, cz + sinf(a0) * radius);
		set_v(c0, cx, y0, cz); set_v(c1, cx, y1, cz);
		mesh_quad(m, p0, p1, p2, p3, col);
		mesh_tri(m, c0, p1, p0, col);
		mesh_tri(m, c1, p3, p2, col);
	}
}

static void obj_cyl_x(mesh_t *m, float cy, float cz, float x0, float x1,
		      float radius, int segments, VECTOR col)
{
	int i;
	for (i = 0; i < segments; i++) {
		float a0 = 2.0f * PI * i / segments;
		float a1 = 2.0f * PI * (i + 1) / segments;
		VECTOR p0, p1, p2, p3, c0, c1;
		set_v(p0, x0, cy + cosf(a0) * radius, cz + sinf(a0) * radius);
		set_v(p1, x0, cy + cosf(a1) * radius, cz + sinf(a1) * radius);
		set_v(p2, x1, cy + cosf(a1) * radius, cz + sinf(a1) * radius);
		set_v(p3, x1, cy + cosf(a0) * radius, cz + sinf(a0) * radius);
		set_v(c0, x0, cy, cz); set_v(c1, x1, cy, cz);
		mesh_quad(m, p0, p1, p2, p3, col);
		mesh_tri(m, c0, p1, p0, col);
		mesh_tri(m, c1, p3, p2, col);
	}
}

static void set_bounds(object_type_t *type, float hx, float hy, float hz)
{
	type->bounds.x0 = -hx; type->bounds.x1 = hx;
	type->bounds.y0 = -hy; type->bounds.y1 = hy;
	type->bounds.z0 = -hz; type->bounds.z1 = hz;
}

/* Los limites se calculan desde los vertices reales, no desde una caja
 * aprox: asi la lampara, el semaforo y las consolas se apoyan bien. */
static void measure_bounds(object_type_t *type)
{
	mesh_t *m = &type->mesh;
	int i;

	if (m->vert_count <= 0) {
		set_bounds(type, 1.0f, 1.0f, 1.0f);
		return;
	}
	type->bounds.x0 = type->bounds.x1 = m->verts[0][0];
	type->bounds.y0 = type->bounds.y1 = m->verts[0][1];
	type->bounds.z0 = type->bounds.z1 = m->verts[0][2];
	for (i = 1; i < m->vert_count; i++) {
		float x = m->verts[i][0], y = m->verts[i][1], z = m->verts[i][2];
		if (x < type->bounds.x0) type->bounds.x0 = x;
		if (x > type->bounds.x1) type->bounds.x1 = x;
		if (y < type->bounds.y0) type->bounds.y0 = y;
		if (y > type->bounds.y1) type->bounds.y1 = y;
		if (z < type->bounds.z0) type->bounds.z0 = z;
		if (z > type->bounds.z1) type->bounds.z1 = z;
	}
}

static void build_rock(mesh_t *m)
{
	VECTOR v[40];
	const int segments = 8, rings = 4;
	int r, s;
	for (r = 0; r <= rings; r++) {
		float phi = PI * r / rings;
		float yy = cosf(phi) * 0.82f;
		float rad = sinf(phi);
		for (s = 0; s < segments; s++) {
			float a = 2.0f * PI * s / segments;
			float jitter = 1.0f + 0.10f * sinf((r + 1) * 2.3f + s * 1.7f);
			int k = r * segments + s;
			set_v(v[k], cosf(a) * 1.22f * rad * jitter, yy * jitter,
			      sinf(a) * 1.02f * rad * jitter);
		}
	}
	for (r = 0; r < rings; r++) {
		for (s = 0; s < segments; s++) {
			int n = (s + 1) % segments;
			int a = r * segments + s, b = r * segments + n;
			int c = (r + 1) * segments + n, d = (r + 1) * segments + s;
			VECTOR col;
			if ((r + s) & 1) set_color(col, 0.43f, 0.45f, 0.43f);
			else set_color(col, 0.30f, 0.33f, 0.32f);
			if ((r + s) % 5 == 0) set_color(col, 0.55f, 0.48f, 0.38f);
			mesh_tri(m, v[a], v[d], v[c], col);
			mesh_tri(m, v[a], v[c], v[b], col);
		}
	}
}

static void build_cardboard(mesh_t *m)
{
	VECTOR box; set_color(box, 0.67f, 0.52f, 0.32f);
	VECTOR tape; set_color(tape, 0.48f, 0.36f, 0.22f);
	obj_box(m, -1.0f, -0.75f, -1.0f, 1.0f, 0.75f, 1.0f, box);
	obj_box(m, -0.13f, 0.76f, -1.0f, 0.13f, 0.80f, 1.0f, tape);
	obj_box(m, -1.0f, -0.75f, 1.01f, 1.0f, 0.75f, 1.04f, tape);
	obj_box(m, -0.13f, -0.75f, 1.05f, 0.13f, 0.75f, 1.07f, tape);
}

static void build_wood_crate(mesh_t *m)
{
	VECTOR wood; set_color(wood, 0.48f, 0.29f, 0.13f);
	VECTOR light; set_color(light, 0.67f, 0.43f, 0.20f);
	VECTOR dark; set_color(dark, 0.30f, 0.17f, 0.08f);
	obj_box(m, -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f, wood);
	obj_box(m, -1.08f, -1.08f, 1.01f, 1.08f, -0.82f, 1.12f, light);
	obj_box(m, -1.08f, 0.82f, 1.01f, 1.08f, 1.08f, 1.12f, light);
	obj_box(m, -1.08f, -1.08f, 1.01f, -0.82f, 1.08f, 1.12f, light);
	obj_box(m, 0.82f, -1.08f, 1.01f, 1.08f, 1.08f, 1.12f, light);
	obj_beam(m, -0.82f, -0.82f, 1.14f, 0.82f, 0.82f, 1.14f, 0.11f, 0.11f, light);
	obj_beam(m, -0.82f, 0.82f, 1.15f, 0.82f, -0.82f, 1.15f, 0.11f, 0.11f, dark);
	obj_box(m, -1.0f, 1.01f, -1.0f, 1.0f, 1.08f, 1.0f, light);
}

/* Caja sobre una cara: (u,v) en el plano y d0..d1 alejandose del centro. */
static void face_box(mesh_t *m, int axis, float sign, float u0, float v0,
		     float u1, float v1, float d0, float d1, VECTOR col)
{
	float lo[3], hi[3];
	int u = (axis + 1) % 3, v = (axis + 2) % 3;

	lo[u] = u0; hi[u] = u1;
	lo[v] = v0; hi[v] = v1;
	lo[axis] = sign > 0.0f ? d0 : -d1;
	hi[axis] = sign > 0.0f ? d1 : -d0;
	obj_box(m, lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], col);
}

static void build_metal_cube(mesh_t *m)
{
	VECTOR metal; set_color(metal, 0.42f, 0.45f, 0.47f);
	VECTOR edge; set_color(edge, 0.20f, 0.23f, 0.25f);
	VECTOR rivet; set_color(rivet, 0.68f, 0.70f, 0.72f);
	obj_box(m, -0.8f, -0.8f, -0.8f, 0.8f, 0.8f, 0.8f, metal);
	/* Mismo relieve (marco y remaches) en las 6 caras. */
	for (int face = 0; face < 6; face++) {
		int axis = face / 2;
		float sign = (face & 1) ? -1.0f : 1.0f;

		face_box(m, axis, sign, -0.86f, -0.86f, 0.86f, -0.68f, 0.81f, 0.88f, edge);
		face_box(m, axis, sign, -0.86f, 0.68f, 0.86f, 0.86f, 0.81f, 0.88f, edge);
		face_box(m, axis, sign, -0.86f, -0.68f, -0.68f, 0.68f, 0.81f, 0.88f, edge);
		face_box(m, axis, sign, 0.68f, -0.68f, 0.86f, 0.68f, 0.81f, 0.88f, edge);
		for (int r = 0; r < 4; r++) {
			float u = (r & 1) ? 0.48f : -0.62f;
			float v = (r & 2) ? 0.48f : -0.62f;
			face_box(m, axis, sign, u, v, u + 0.14f, v + 0.14f,
				 0.81f, 0.94f, rivet);
		}
	}
}

static void build_tire(mesh_t *m)
{
	VECTOR rubber; set_color(rubber, 0.055f, 0.060f, 0.065f);
	VECTOR tread; set_color(tread, 0.12f, 0.13f, 0.14f);
	VECTOR rim; set_color(rim, 0.38f, 0.40f, 0.42f);
	VECTOR hub; set_color(hub, 0.12f, 0.14f, 0.16f);
	int i;
	obj_cyl_z(m, 0.0f, 0.0f, -0.34f, 0.34f, 1.0f, 16, rubber);
	obj_cyl_z(m, 0.0f, 0.0f, -0.38f, 0.38f, 0.56f, 12, rim);
	obj_cyl_z(m, 0.0f, 0.0f, -0.42f, 0.42f, 0.20f, 10, hub);
	for (i = 0; i < 12; i++) {
		float a = 2.0f * PI * i / 12.0f;
		float x = cosf(a) * 0.96f, y = sinf(a) * 0.96f;
		obj_box(m, x - 0.10f, y - 0.10f, -0.37f,
			x + 0.10f, y + 0.10f, 0.37f, tread);
	}
}

static void build_stove(mesh_t *m)
{
	VECTOR steel; set_color(steel, 0.62f, 0.65f, 0.67f);
	VECTOR dark; set_color(dark, 0.055f, 0.065f, 0.075f);
	VECTOR glass; set_color(glass, 0.025f, 0.035f, 0.045f);
	VECTOR chrome; set_color(chrome, 0.82f, 0.84f, 0.85f);
	VECTOR blue; set_color(blue, 0.15f, 0.45f, 0.75f);
	obj_box(m, -1.45f, -1.45f, -1.0f, 1.45f, 1.45f, 1.0f, steel);
	obj_box(m, -1.20f, -1.0f, 1.01f, 1.20f, 0.65f, 1.08f, glass);
	obj_box(m, -1.25f, 0.72f, 1.09f, 1.25f, 0.86f, 1.18f, chrome);
	obj_box(m, -1.35f, 1.46f, -0.95f, 1.35f, 1.58f, 0.95f, dark);
	obj_cyl_y(m, -0.72f, -0.48f, 1.58f, 1.64f, 0.30f, 12, chrome);
	obj_cyl_y(m, 0.72f, -0.48f, 1.58f, 1.64f, 0.30f, 12, chrome);
	obj_cyl_y(m, -0.72f, 0.48f, 1.58f, 1.64f, 0.30f, 12, chrome);
	obj_cyl_y(m, 0.72f, 0.48f, 1.58f, 1.64f, 0.30f, 12, chrome);
	obj_box(m, -0.35f, 0.95f, 1.10f, 0.35f, 1.25f, 1.16f, dark);
	obj_box(m, -0.25f, 1.04f, 1.17f, 0.25f, 1.16f, 1.19f, blue);
	obj_cyl_z(m, -1.0f, 1.10f, 1.10f, 1.25f, 0.16f, 10, chrome);
	obj_cyl_z(m, -0.55f, 1.10f, 1.10f, 1.25f, 0.16f, 10, chrome);
	obj_cyl_z(m, 0.55f, 1.10f, 1.10f, 1.25f, 0.16f, 10, chrome);
	obj_cyl_z(m, 1.0f, 1.10f, 1.10f, 1.25f, 0.16f, 10, chrome);
	obj_box(m, -1.45f, -1.60f, -0.8f, -1.15f, -1.45f, 0.8f, dark);
	obj_box(m, 1.15f, -1.60f, -0.8f, 1.45f, -1.45f, 0.8f, dark);
}

static void build_chest(mesh_t *m)
{
	VECTOR red; set_color(red, 0.55f, 0.25f, 0.20f);
	VECTOR gold; set_color(gold, 0.85f, 0.62f, 0.16f);
	VECTOR dark; set_color(dark, 0.25f, 0.12f, 0.08f);
	obj_box(m, -1.15f, -0.85f, -0.85f, 1.15f, 0.30f, 0.85f, red);
	obj_box(m, -1.15f, 0.30f, -0.85f, 1.15f, 0.65f, 0.85f, red);
	obj_box(m, -1.05f, 0.65f, -0.75f, 1.05f, 0.88f, 0.75f, red);
	obj_box(m, -1.20f, -0.90f, 0.86f, 1.20f, -0.72f, 0.94f, gold);
	obj_box(m, -1.20f, 0.55f, 0.86f, 1.20f, 0.72f, 0.94f, gold);
	obj_box(m, -0.90f, -0.85f, 0.87f, -0.72f, 0.88f, 0.94f, gold);
	obj_box(m, 0.72f, -0.85f, 0.87f, 0.90f, 0.88f, 0.94f, gold);
	obj_box(m, -0.25f, -0.25f, 0.95f, 0.25f, 0.25f, 1.04f, gold);
	obj_box(m, -0.08f, -0.08f, 1.05f, 0.08f, 0.08f, 1.08f, dark);
}

static void build_traffic_light(mesh_t *m)
{
	VECTOR dark; set_color(dark, 0.055f, 0.15f, 0.17f);
	VECTOR pole; set_color(pole, 0.08f, 0.20f, 0.22f);
	obj_box(m, -0.55f, -2.20f, -0.35f, 0.55f, -2.05f, 0.35f, pole);
	obj_box(m, -0.10f, -2.05f, -0.10f, 0.10f, 0.35f, 0.10f, pole);
	obj_box(m, -0.48f, 0.25f, -0.28f, 0.48f, 1.85f, 0.28f, dark);
	obj_cyl_z(m, 0.0f, 1.48f, 0.29f, 0.39f, 0.23f, 12, C(0.90f, 0.08f, 0.06f));
	obj_cyl_z(m, 0.0f, 0.95f, 0.29f, 0.39f, 0.23f, 12, C(0.95f, 0.75f, 0.05f));
	obj_cyl_z(m, 0.0f, 0.42f, 0.29f, 0.39f, 0.23f, 12, C(0.05f, 0.75f, 0.20f));
	obj_box(m, -0.60f, 1.82f, -0.35f, 0.60f, 1.95f, 0.35f, dark);
}

static void build_dynamite(mesh_t *m)
{
	VECTOR red; set_color(red, 0.85f, 0.12f, 0.055f);
	VECTOR dark; set_color(dark, 0.12f, 0.13f, 0.14f);
	VECTOR strap; set_color(strap, 0.25f, 0.27f, 0.28f);
	VECTOR screen; set_color(screen, 0.04f, 0.10f, 0.08f);
	int x, y;
	for (x = 0; x < 2; x++) for (y = 0; y < 2; y++) {
		float cx = (x ? 0.43f : -0.43f), cy = (y ? 0.38f : -0.38f);
		obj_cyl_z(m, cx, cy, -1.15f, 1.15f, 0.36f, 12, red);
	}
	obj_box(m, -1.0f, -0.85f, -0.55f, 1.0f, 0.85f, -0.40f, strap);
	obj_box(m, -1.0f, -0.85f, 0.40f, 1.0f, 0.85f, 0.55f, strap);
	obj_box(m, -0.65f, 0.72f, -0.45f, 0.65f, 1.08f, 0.45f, dark);
	obj_box(m, -0.45f, 0.82f, 0.46f, 0.45f, 1.00f, 0.50f, screen);
	obj_cyl_z(m, -0.35f, 0.90f, 0.50f, 0.58f, 0.10f, 8, C(0.9f, 0.1f, 0.05f));
	obj_beam(m, -0.4f, 1.05f, 0.0f, -0.8f, 1.55f, -0.3f, 0.035f, 0.035f, C(0.9f, 0.8f, 0.1f));
	obj_beam(m, 0.0f, 1.05f, 0.0f, 0.3f, 1.65f, -0.2f, 0.035f, 0.035f, C(0.1f, 0.8f, 0.2f));
	obj_beam(m, 0.4f, 1.05f, 0.0f, 0.8f, 1.50f, -0.3f, 0.035f, 0.035f, C(0.1f, 0.3f, 0.9f));
}

static void build_lamp(mesh_t *m)
{
	VECTOR chrome; set_color(chrome, 0.65f, 0.68f, 0.70f);
	VECTOR shade; set_color(shade, 0.90f, 0.88f, 0.78f);
	obj_cyl_y(m, 0.0f, 0.0f, -2.70f, -2.52f, 0.62f, 16, chrome);
	obj_cyl_y(m, 0.0f, 0.0f, -2.52f, 2.05f, 0.075f, 10, chrome);
	obj_cyl_y(m, 0.0f, 0.0f, 2.00f, 2.70f, 0.68f, 16, shade);
	obj_cyl_y(m, 0.0f, 0.0f, 2.68f, 2.72f, 0.68f, 16, C(0.98f, 0.95f, 0.85f));
}

/* Consolas sin mando; style: 0 Sega, 1 PlayStation, 2 PS2, 3 Dreamcast. */
static void build_console(mesh_t *m, int style)
{
	VECTOR body, dark, light, accent;
	if (style == 0) { set_color(body, 0.10f, 0.11f, 0.12f); set_color(dark, 0.035f, 0.04f, 0.05f); set_color(light, 0.28f, 0.30f, 0.32f); set_color(accent, 0.75f, 0.10f, 0.12f); }
	else if (style == 1) { set_color(body, 0.68f, 0.68f, 0.64f); set_color(dark, 0.30f, 0.31f, 0.30f); set_color(light, 0.85f, 0.85f, 0.80f); set_color(accent, 0.20f, 0.35f, 0.65f); }
	else if (style == 2) { set_color(body, 0.16f, 0.18f, 0.20f); set_color(dark, 0.055f, 0.065f, 0.075f); set_color(light, 0.32f, 0.35f, 0.38f); set_color(accent, 0.05f, 0.65f, 0.95f); }
	else { set_color(body, 0.82f, 0.82f, 0.78f); set_color(dark, 0.35f, 0.36f, 0.34f); set_color(light, 0.94f, 0.94f, 0.90f); set_color(accent, 0.75f, 0.15f, 0.25f); }

	obj_box(m, -1.30f, -0.48f, -1.15f, 1.30f, 0.48f, 1.15f, body);
	obj_cyl_y(m, 0.0f, 0.0f, 0.48f, 0.62f, 0.72f, 16, light);
	obj_box(m, -0.80f, 0.50f, -0.85f, -0.30f, 0.66f, -0.55f, dark);
	obj_box(m, 0.60f, -0.20f, 1.16f, 1.15f, 0.20f, 1.22f, dark);
	obj_box(m, -1.10f, -0.08f, 1.16f, -0.90f, 0.08f, 1.20f, accent);
	if (style == 2) {
		obj_box(m, -0.90f, 0.64f, -0.65f, -0.75f, 0.68f, 0.65f, accent);
		obj_box(m, -0.30f, 0.64f, -0.65f, -0.15f, 0.68f, 0.65f, accent);
	}
}

static void build_pc(mesh_t *m)
{
	VECTOR black; set_color(black, 0.035f, 0.045f, 0.065f);
	VECTOR frame; set_color(frame, 0.10f, 0.12f, 0.16f);
	VECTOR blue; set_color(blue, 0.05f, 0.35f, 1.00f);
	VECTOR cyan; set_color(cyan, 0.10f, 0.75f, 1.00f);
	VECTOR metal; set_color(metal, 0.28f, 0.31f, 0.35f);
	int i;
	obj_box(m, -1.15f, -2.0f, -1.15f, 1.15f, 2.0f, 1.15f, black);
	obj_box(m, -1.20f, -2.05f, 1.16f, 1.20f, 2.05f, 1.25f, frame);
	obj_box(m, 1.16f, -1.85f, -1.0f, 1.23f, 1.85f, 1.0f, frame);
	for (i = 0; i < 4; i++) {
		float y = -1.35f + i * 0.90f;
		obj_cyl_x(m, y, 0.0f, 1.24f, 1.34f, 0.36f, 12, blue);
		obj_cyl_x(m, y, 0.0f, 1.35f, 1.39f, 0.15f, 10, cyan);
	}
	obj_box(m, -0.85f, -0.65f, 1.27f, 0.85f, 0.55f, 1.38f, metal);
	obj_box(m, -0.65f, -0.40f, 1.39f, 0.65f, 0.30f, 1.43f, blue);
	obj_box(m, -1.0f, 1.65f, 1.27f, 1.0f, 1.85f, 1.36f, cyan);
}

void object_model_build(object_type_t *type, int index)
{
	mesh_t *m;
	type->name = "OBJETO";
	set_color(type->icon, 0.5f, 0.5f, 0.5f);
	set_bounds(type, 1.0f, 1.0f, 1.0f);
	mesh_init(&type->mesh, 2048, 2048, 0);
	m = &type->mesh;

	switch (index) {
	case 0:
		type->name = "ROCA"; set_color(type->icon, 0.42f, 0.43f, 0.40f);
		set_bounds(type, 1.35f, 0.95f, 1.15f); build_rock(m); break;
	case 1:
		type->name = "CAJA CARTON"; set_color(type->icon, 0.67f, 0.52f, 0.32f);
		set_bounds(type, 1.10f, 0.85f, 1.10f); build_cardboard(m); break;
	case 2:
		type->name = "CAJA MADERA"; set_color(type->icon, 0.58f, 0.36f, 0.16f);
		set_bounds(type, 1.15f, 1.15f, 1.15f); build_wood_crate(m); break;
	case 3:
		type->name = "CUBO METAL"; set_color(type->icon, 0.48f, 0.51f, 0.53f);
		set_bounds(type, 0.95f, 0.95f, 0.95f); build_metal_cube(m); break;
	case 4:
		type->name = "RUEDA"; set_color(type->icon, 0.10f, 0.11f, 0.12f);
		set_bounds(type, 1.15f, 1.15f, 0.48f); build_tire(m); break;
	case 5:
		type->name = "COCINA"; set_color(type->icon, 0.65f, 0.68f, 0.70f);
		set_bounds(type, 1.55f, 1.70f, 1.25f); build_stove(m); break;
	case 6:
		type->name = "COFRE"; set_color(type->icon, 0.65f, 0.30f, 0.20f);
		set_bounds(type, 1.25f, 1.00f, 1.05f); build_chest(m); break;
	case 7:
		type->name = "SEMAFORO"; set_color(type->icon, 0.08f, 0.25f, 0.27f);
		set_bounds(type, 0.65f, 2.20f, 0.45f); build_traffic_light(m); break;
	case 8:
		type->name = "DINAMITA"; set_color(type->icon, 0.85f, 0.15f, 0.08f);
		set_bounds(type, 1.10f, 1.70f, 1.25f); build_dynamite(m); break;
	case 9:
		type->name = "LAMPARA"; set_color(type->icon, 0.88f, 0.86f, 0.76f);
		set_bounds(type, 0.75f, 2.75f, 0.75f); build_lamp(m); break;
	case 10:
		type->name = "SEGA 16"; set_color(type->icon, 0.15f, 0.16f, 0.18f);
		set_bounds(type, 2.40f, 0.85f, 1.35f); build_console(m, 0); break;
	case 11:
		type->name = "PLAYSTATION"; set_color(type->icon, 0.68f, 0.68f, 0.64f);
		set_bounds(type, 2.40f, 0.85f, 1.35f); build_console(m, 1); break;
	case 12:
		type->name = "PS2 SLIM"; set_color(type->icon, 0.18f, 0.22f, 0.28f);
		set_bounds(type, 2.40f, 0.85f, 1.35f); build_console(m, 2); break;
	case 13:
		type->name = "DREAMCAST"; set_color(type->icon, 0.82f, 0.82f, 0.78f);
		set_bounds(type, 2.40f, 0.85f, 1.35f); build_console(m, 3); break;
	case 14:
		type->name = "PC GAMER"; set_color(type->icon, 0.08f, 0.20f, 0.65f);
		set_bounds(type, 1.45f, 2.20f, 1.50f); build_pc(m); break;
	default:
		obj_box(m, -1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f, type->icon); break;
	}

	/* Escala de juego y limites reales para collision y colocacion. */
	for (int i = 0; i < m->vert_count; i++) {
		m->verts[i][0] *= OBJECT_SCALE;
		m->verts[i][1] *= OBJECT_SCALE;
		m->verts[i][2] *= OBJECT_SCALE;
	}
	measure_bounds(type);
}
