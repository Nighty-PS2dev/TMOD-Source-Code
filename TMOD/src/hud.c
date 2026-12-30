/*
 * TMOD - HUD y fuente bitmap compartida
 * Fuente 5x7 dibujada con rectangulos, sin texturas externas.
 */

#include <tamtypes.h>
#include <draw.h>

#include "hud.h"

/* Bit 4 = columna izquierda. */
static const unsigned char GLYPHS[26][7] = {
	{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, /* A */
	{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, /* B */
	{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, /* C */
	{0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}, /* D */
	{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, /* E */
	{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, /* F */
	{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, /* G */
	{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, /* H */
	{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, /* I */
	{0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, /* J */
	{0x11,0x12,0x14,0x18,0x14,0x12,0x11}, /* K */
	{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, /* L */
	{0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, /* M */
	{0x11,0x19,0x15,0x13,0x11,0x11,0x11}, /* N */
	{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, /* O */
	{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, /* P */
	{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, /* Q */
	{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, /* R */
	{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, /* S */
	{0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, /* T */
	{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, /* U */
	{0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, /* V */
	{0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, /* W */
	{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, /* X */
	{0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, /* Y */
	{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}  /* Z */
};

static const unsigned char G_0[] = {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E};
static const unsigned char G_1[] = {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E};
static const unsigned char G_2[] = {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F};
static const unsigned char G_3[] = {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E};
static const unsigned char G_4[] = {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02};
static const unsigned char G_5[] = {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E};
static const unsigned char G_6[] = {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E};
static const unsigned char G_7[] = {0x1F,0x01,0x02,0x04,0x08,0x08,0x08};
static const unsigned char G_8[] = {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E};
static const unsigned char G_9[] = {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C};
static const unsigned char G_SPACE[] = {0,0,0,0,0,0,0};
static const unsigned char G_COLON[] = {0,0x04,0x04,0,0x04,0x04,0};
static const unsigned char G_DOT[] = {0,0,0,0,0,0x06,0x06};
static const unsigned char G_DASH[] = {0,0,0,0x1F,0,0,0};
static const unsigned char G_SLASH[] = {0x01,0x01,0x02,0x04,0x08,0x10,0x10};
static const unsigned char G_PLUS[] = {0,0x04,0x04,0x1F,0x04,0x04,0};
static const unsigned char G_QUESTION[] = {0x0E,0x11,0x01,0x02,0x04,0,0x04};
static const unsigned char G_EXCLAM[] = {0x04,0x04,0x04,0x04,0x04,0,0x04};

static const unsigned char *font_glyph(char c)
{
	if (c >= 'A' && c <= 'Z') return GLYPHS[c - 'A'];
	switch (c) {
	case '0': return G_0; case '1': return G_1;
	case '2': return G_2; case '3': return G_3;
	case '4': return G_4; case '5': return G_5;
	case '6': return G_6; case '7': return G_7;
	case '8': return G_8; case '9': return G_9;
	case ':': return G_COLON; case '.': return G_DOT;
	case '-': return G_DASH; case '/': return G_SLASH;
	case '+': return G_PLUS; case '?': return G_QUESTION;
	case '!': return G_EXCLAM; default: return G_SPACE;
	}
}

color_t hud_color(int r, int g, int b, int a)
{
	color_t c;
	c.r = (u8)r; c.g = (u8)g; c.b = (u8)b; c.a = (u8)a; c.q = 1.0f;
	return c;
}

qword_t *hud_draw_text(qword_t *q, int context, const char *text,
		       float x, float y, int scale, color_t color)
{
	float cx = x;
	int s;

	if (scale <= 0) return q;
	for (s = 0; text[s]; s++) {
		const unsigned char *glyph = font_glyph(text[s]);
		int r, c;
		for (r = 0; r < 7; r++) {
			unsigned char bits = glyph[r];
			for (c = 0; c < 5; c++) {
				rect_t rc;
				if (!(bits & (0x10 >> c))) continue;
				rc.v0.x = cx + c * scale;
				rc.v0.y = y + r * scale;
				rc.v0.z = 0;
				rc.v1.x = rc.v0.x + scale;
				rc.v1.y = rc.v0.y + scale;
				rc.v1.z = 0;
				rc.color = color;
				q = draw_rect_filled(q, context, &rc);
			}
		}
		cx += 6.0f * scale;
	}
	return q;
}

static char *put_int(char *p, int v)
{
	char tmp[12];
	int n = 0;
	if (v < 0) { *p++ = '-'; v = -v; }
	if (v == 0) { *p++ = '0'; return p; }
	while (v > 0 && n < 12) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
	while (n > 0) *p++ = tmp[--n];
	return p;
}

static qword_t *fill(qword_t *q, int context, float x0, float y0,
		     float x1, float y1, color_t color)
{
	rect_t r;
	r.v0.x = x0; r.v0.y = y0; r.v0.z = 0;
	r.v1.x = x1; r.v1.y = y1; r.v1.z = 0;
	r.color = color;
	return draw_rect_filled(q, context, &r);
}

qword_t *hud_draw(qword_t *q, int context, float fps, const combat_t *c)
{
	color_t panel = hud_color(45, 45, 48, 80);
	color_t red = hud_color(170, 0, 0, 72);
	color_t gray = hud_color(185, 185, 190, 128);
	color_t orange = hud_color(255, 140, 20, 128);
	char buf[32];
	char *p;

	if (c->health <= 0) {
		draw_enable_blending();
		q = fill(q, context, 0, 0, 640, 512, red);
		draw_disable_blending();
		q = hud_draw_text(q, context, "HAS MUERTO", 230, 200, 3, gray);
		return hud_draw_text(q, context, "PULSA START PARA REAPARECER",
				     158, 256, 2, orange);
	}

	draw_enable_blending();
	q = fill(q, context, 24, 428, 214, 488, panel);
	q = fill(q, context, 426, 428, 616, 488, panel);
	draw_disable_blending();

	/* Vida abajo a la izquierda. */
	q = hud_draw_text(q, context, "VIDA", 36, 440, 1, gray);
	p = put_int(buf, c->health); *p = '\0';
	q = hud_draw_text(q, context, buf, 36, 454, 3, orange);
	q = fill(q, context, 104, 462, 202, 470, hud_color(80, 80, 84, 128));
	q = fill(q, context, 104, 462, 104 + 98.0f * c->health / PLAYER_MAX_HEALTH,
		 470, orange);

	/* Arma y balas abajo a la derecha. */
	q = hud_draw_text(q, context, weapon_name(c->current), 438, 440, 1, gray);
	if (c->current == WEAPON_GRAVITY) {
		q = hud_draw_text(q, context, "R2: AGARRAR", 438, 460, 2, orange);
	} else if (c->reload > 0.0f) {
		q = hud_draw_text(q, context, "RECARGANDO", 438, 460, 2, orange);
	} else {
		p = put_int(buf, c->ammo[c->current]);
		*p++ = '/';
		p = put_int(p, weapon_capacity(c->current));
		*p = '\0';
		q = hud_draw_text(q, context, buf, 438, 454, 3, orange);
	}

	p = buf;
	*p++ = 'F'; *p++ = 'P'; *p++ = 'S'; *p++ = ' ';
	p = put_int(p, (int)(fps + 0.5f)); *p = '\0';
	q = hud_draw_text(q, context, buf, 24, 20, 1, gray);

	/* Mira: mas cerrada al apuntar. */
	{
		float gap = c->aiming ? 2.0f : 5.0f;
		q = fill(q, context, 320 - gap - 6, 255, 320 - gap, 257, orange);
		q = fill(q, context, 320 + gap, 255, 320 + gap + 6, 257, orange);
		q = fill(q, context, 319, 256 - gap - 6, 321, 256 - gap, orange);
		q = fill(q, context, 319, 256 + gap, 321, 256 + gap + 6, orange);
	}
	return q;
}
