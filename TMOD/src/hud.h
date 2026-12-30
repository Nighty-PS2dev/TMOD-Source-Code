/* Utilidades compartidas del HUD y del menu de objetos. */
#ifndef TMOD_HUD_H
#define TMOD_HUD_H

#include <draw_types.h>
#include "tmod.h"
#include "weapons.h"

qword_t *hud_draw(qword_t *q, int context, float fps, const combat_t *c);
color_t hud_color(int r, int g, int b, int a);
qword_t *hud_draw_text(qword_t *q, int context, const char *text,
		       float x, float y, int scale, color_t color);

#endif /* TMOD_HUD_H */
