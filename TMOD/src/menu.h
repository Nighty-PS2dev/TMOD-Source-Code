/* TMOD - Menu de objetos */
#ifndef TMOD_MENU_H
#define TMOD_MENU_H

#include "objects.h"

void menu_init(object_menu_t *menu);
/* Devuelve 1 si el menu consumio la entrada de este frame. */
int menu_update(object_menu_t *menu, object_world_t *world,
		camera_t *cam, const mesh_t *map);
qword_t *menu_draw(qword_t *q, int context, const object_menu_t *menu,
		   const object_world_t *world);

#endif /* TMOD_MENU_H */
