/* TMOD - Menu de 15 objetos (3 filas x 5 columnas). */

#include <tamtypes.h>
#include <draw.h>

#include "menu.h"
#include "hud.h"
#include "actors.h"

#define MENU_COLS 5
#define MENU_ROWS 3

static void close_menu(object_menu_t *menu)
{
	menu->open = 0;
	menu->placing = 0;
	menu->placement_valid = 0;
	menu->placement_visible = 0;
}

void menu_init(object_menu_t *menu)
{
	menu->open = 0;
	menu->selected = 0;
	menu->placing = 0;
	menu->placement_valid = 0;
	menu->placement_visible = 0;
	menu->placement_pos[0] = 0.0f;
	menu->placement_pos[1] = 0.0f;
	menu->placement_pos[2] = 0.0f;
	menu->placement_pos[3] = 1.0f;
	menu->tab = MENU_TAB_OBJECTS;
	menu->npc_model = 0;
	menu->npc_hostile = 0;
	menu->player_model = menu->player_cursor = ACTOR_DEFAULT;
	menu->actors = 0;
}

static const char *const MODEL_NAMES[ACTOR_MODEL_COUNT] = {
	"MALE01", "MALE02", "MALE03", "MALE04", "MALE05", "MALE06", "MALE07",
	"MALE08", "MALE09", "FEMALE01", "FEMALE02", "FEMALE03", "FEMALE04",
	"FEMALE06", "FEMALE07"
};
static const char *const TAB_NAMES[MENU_TAB_COUNT] = {
	"OBJETOS", "NPC", "JUGADOR"
};

/* Pestanas NPC y Jugador: lista vertical de modelos. */
static void update_models(object_menu_t *menu, camera_t *cam)
{
	unsigned short pressed = cam->buttons_pressed;
	int *sel = menu->tab == MENU_TAB_NPC ? &menu->npc_model :
					       &menu->player_cursor;

	if (pressed & TMOD_PAD_UP)
		*sel = (*sel + ACTOR_MODEL_COUNT - 1) % ACTOR_MODEL_COUNT;
	if (pressed & TMOD_PAD_DOWN)
		*sel = (*sel + 1) % ACTOR_MODEL_COUNT;
	if (menu->tab == MENU_TAB_NPC) {
		if (pressed & (TMOD_PAD_LEFT | TMOD_PAD_RIGHT))
			menu->npc_hostile = !menu->npc_hostile;
		if ((pressed & TMOD_PAD_CROSS) && menu->actors &&
		    actors_spawn(menu->actors, *sel, menu->npc_hostile, cam))
			close_menu(menu);
	} else if (pressed & TMOD_PAD_CROSS) {
		menu->player_model = *sel;
	}
}


int menu_update(object_menu_t *menu, object_world_t *world,
		camera_t *cam, const mesh_t *map)
{
	unsigned short pressed = cam->buttons_pressed;
	int row, col;

	if (!menu->open) {
		if (pressed & TMOD_PAD_TRIANGLE) {
			menu->open = 1;
			menu->placing = 0;
			menu->placement_valid = 0;
			menu->placement_visible = 0;
			return 1;
		}
		return 0;
	}

	/* Triangulo siempre cierra/cancela; Circle cancela solo la preview. */
	if (pressed & TMOD_PAD_TRIANGLE) {
		close_menu(menu);
		return 1;
	}
	if (menu->placing) {
		objects_compute_placement(world, menu, cam, map);
		if (pressed & TMOD_PAD_CIRCLE) {
			menu->placing = 0;
			menu->placement_valid = 0;
			menu->placement_visible = 0;
			return 1;
		}
		if (pressed & TMOD_PAD_CROSS) {
			if (menu->placement_valid) {
				int index = objects_spawn(world, menu->selected,
							 &menu->placement_pos);
				if (index >= 0) {
					close_menu(menu);
					return 1;
				}
			}
		}
		return 1;
	}

	if (pressed & (TMOD_PAD_L1 | TMOD_PAD_R1)) {
		menu->tab = (menu->tab + ((pressed & TMOD_PAD_R1) ? 1 :
					  MENU_TAB_COUNT - 1)) % MENU_TAB_COUNT;
		return 1;
	}
	if (menu->tab != MENU_TAB_OBJECTS) {
		update_models(menu, cam);
		return 1;
	}

	row = menu->selected / MENU_COLS;
	col = menu->selected % MENU_COLS;
	if (pressed & TMOD_PAD_UP) row = (row + MENU_ROWS - 1) % MENU_ROWS;
	if (pressed & TMOD_PAD_DOWN) row = (row + 1) % MENU_ROWS;
	if (pressed & TMOD_PAD_LEFT) col = (col + MENU_COLS - 1) % MENU_COLS;
	if (pressed & TMOD_PAD_RIGHT) col = (col + 1) % MENU_COLS;
	menu->selected = row * MENU_COLS + col;

	if (pressed & TMOD_PAD_CROSS) {
		menu->placing = 1;
		menu->placement_valid = 0;
		menu->placement_visible = 0;
		objects_compute_placement(world, menu, cam, map);
	}
	/* El menu consume la entrada incluso si no hay un cambio. */
	return 1;
}

#ifndef TMOD_HOST_TEST
static qword_t *panel_rect(qword_t *q, int context, float x0, float y0,
			   float x1, float y1, color_t color, int outline)
{
	rect_t r;
	r.v0.x = x0; r.v0.y = y0; r.v0.z = 0;
	r.v1.x = x1; r.v1.y = y1; r.v1.z = 0;
	r.color = color;
	if (outline) return draw_rect_outline(q, context, &r);
	return draw_rect_filled(q, context, &r);
}

static qword_t *draw_tabs(qword_t *q, int context, const object_menu_t *menu)
{
	color_t black = hud_color(0, 0, 0, 128);
	color_t orange = hud_color(255, 140, 20, 128);
	color_t gray = hud_color(120, 120, 120, 128);
	int i;

	for (i = 0; i < MENU_TAB_COUNT; i++) {
		float x = 30.0f + i * 150.0f;
		q = panel_rect(q, context, x, 16, x + 140, 46,
			       i == menu->tab ? orange : gray, i != menu->tab);
		q = hud_draw_text(q, context, TAB_NAMES[i], x + 12, 24, 2, black);
	}
	return hud_draw_text(q, context, "L1/R1", 500, 28, 1, gray);
}

static qword_t *draw_models(qword_t *q, int context, const object_menu_t *menu,
			    const actor_world_t *actors)
{
	color_t black = hud_color(0, 0, 0, 128);
	color_t orange = hud_color(255, 140, 20, 128);
	color_t gray = hud_color(120, 120, 120, 128);
	color_t green = hud_color(20, 130, 50, 128);
	color_t red = hud_color(200, 40, 30, 128);
	int npc = menu->tab == MENU_TAB_NPC;
	int sel = npc ? menu->npc_model : menu->player_cursor;
	int i;

	for (i = 0; i < ACTOR_MODEL_COUNT; i++) {
		float y = 62.0f + i * 26.0f;
		if (i == sel)
			q = panel_rect(q, context, 30, y, 250, y + 22, orange, 0);
		q = hud_draw_text(q, context, MODEL_NAMES[i], 40, y + 7, 1, black);
		if (!npc && i == menu->player_model)
			q = hud_draw_text(q, context, "EN USO", 180, y + 7, 1, green);
	}
	q = panel_rect(q, context, 270, 62, 610, 448, gray, 1);
	if (npc) {
		q = hud_draw_text(q, context,
			menu->npc_hostile ? "ENEMIGO" : "AMIGO", 290, 76, 2,
			menu->npc_hostile ? red : green);
		if (actors && actors_count(actors) >= NPC_MAX)
			q = hud_draw_text(q, context, "MAXIMO 6 NPC", 290, 424, 1, red);
	}
	return hud_draw_text(q, context, npc ?
		"ARRIBA/ABAJO: MODELO   IZQ/DER: BANDO   X: CREAR" :
		"ARRIBA/ABAJO: MODELO   X: ELEGIR   SELECT: VISTA",
		30, 470, 1, black);
}

qword_t *menu_draw(qword_t *q, int context, const object_menu_t *menu,
		   const object_world_t *world)
{
	color_t white = hud_color(255, 255, 255, 128);
	color_t black = hud_color(0, 0, 0, 128);
	color_t gray = hud_color(120, 120, 120, 128);
	color_t orange = hud_color(255, 140, 20, 128);
	color_t green = hud_color(20, 130, 50, 128);
	color_t red = hud_color(200, 40, 30, 128);
	int i;

	if (!menu->open) return q;

	if (menu->placing) {
		/* Panel pequeno para no tapar la preview en el mundo. */
		q = panel_rect(q, context, 20, 404, 620, 492, white, 0);
		q = panel_rect(q, context, 20, 404, 620, 408, orange, 0);
		q = hud_draw_text(q, context, world->types[menu->selected].name,
				  34, 418, 2, black);
		q = hud_draw_text(q, context,
			"X: COLOCAR   CIRCULO: CANCELAR   TRIANGULO: CERRAR",
			34, 446, 1, black);
		return hud_draw_text(q, context,
			menu->placement_valid ? "SUELO VALIDO" :
			"APUNTA A UNA SUPERFICIE HORIZONTAL",
			34, 470, 1, menu->placement_valid ? green : red);
	}

	/* El fondo blanco y la vista 3D los pone main.c. */
	q = draw_tabs(q, context, menu);
	q = panel_rect(q, context, 30, 48, 610, 51, orange, 0);
	if (menu->tab != MENU_TAB_OBJECTS)
		return draw_models(q, context, menu, menu->actors);
	for (i = 0; i < OBJECT_TYPE_COUNT; i++) {
		float x = 26.0f + (i % MENU_COLS) * 118.0f;
		float y = 62.0f + (i / MENU_COLS) * 42.0f;
		int is_selected = i == menu->selected;
		if (is_selected)
			q = panel_rect(q, context, x, y, x + 112, y + 36, orange, 0);
		q = panel_rect(q, context, x, y, x + 112, y + 36, gray, 1);
		q = hud_draw_text(q, context, world->types[i].name,
				  x + 8, y + 15, 1, black);
	}
	q = panel_rect(q, context, 120, 196, 520, 450, gray, 1);
	q = hud_draw_text(q, context, world->types[menu->selected].name,
			  132, 208, 2, black);
	q = hud_draw_text(q, context, "D-PAD: MOVER   X: ELEGIR   TRIANGULO: CERRAR",
			  30, 464, 1, black);
	return hud_draw_text(q, context, "L1/R1: PESTANA   SELECT: VISTA",
			     30, 482, 1, gray);
}
#endif /* !TMOD_HOST_TEST */
