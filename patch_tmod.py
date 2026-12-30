import os

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "TMOD", "src"))


def patch(path, pairs):
    text = open(path, encoding="utf-8", newline="").read()
    crlf = "\r\n" in text
    text = text.replace("\r\n", "\n")
    for old, new in pairs:
        assert text.count(old) == 1, (path, old)
        text = text.replace(old, new)
    if crlf:
        text = text.replace("\n", "\r\n")
    open(path, "w", encoding="utf-8", newline="").write(text)


MODE_OLD = """camera_set_interaction_mode(camera_mode_for_state(
			object_menu.open, object_menu.placing,
			objects.manipulating, objects.held));

		camera_position[0]"""

MODE_NEW = """camera_set_interaction_mode(combat.health <= 0 ? TMOD_INPUT_MENU :
			camera_mode_for_state(object_menu.open, object_menu.placing,
					      objects.manipulating, objects.held));

		camera_position[0]"""

main_pairs = [
    ("	int i;\n	collider_t",
     "	int i;\n	int menu_full;\n	float spin = 0.0f;\n	MATRIX world_screen, identity;\n	collider_t"),
    ("""		(void)menu_update(&object_menu, &objects, &cam, &map);
		objects_update(&objects, &cam, &map, dt, !object_menu.open);
""", """		if (combat.health <= 0) {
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
"""),
    (MODE_OLD, MODE_NEW),
    ("""		create_local_screen(local_screen, local_world, world_view, view_screen);
""", """		/* Apuntar acerca la vista del mundo (no la del arma). */
		{
			float zoom = combat.aiming ? 0.65f : 1.0f;
			create_view_screen(world_screen, graph_aspect_ratio(),
					   -1.25f * zoom, 1.25f * zoom,
					   -0.90f * zoom, 0.90f * zoom, 1.0f, 4000.0f);
		}
		create_local_screen(local_screen, local_world, world_view, world_screen);
		menu_full = object_menu.open && !object_menu.placing;
		matrix_unit(identity);
"""),
    ("""		q = clear_screen(q, 0, &frame);
""", """		q = clear_screen(q, 0, &frame);
		if (menu_full) {
			rect_t white;
			white.v0.x = 0.0f; white.v0.y = 0.0f; white.v0.z = 0;
			white.v1.x = SCREEN_W; white.v1.y = SCREEN_H; white.v1.z = 0;
			white.color = hud_color(245, 245, 245, 128);
			q = draw_rect_filled(q, 0, &white);
		}
"""),
    ("for (i = 0; i < map.tri_count; i++) {",
     "for (i = 0; !menu_full && i < map.tri_count; i++) {"),
    ("""		q = objects_draw_overlay(q, 0, &objects, &object_menu, local_screen,
					 frame.width, frame.height);
		q = hud_draw(q, 0, fps_smooth, &cam);
""", """		if (!menu_full && combat.health > 0 &&
		    (object_menu.open || combat.current == WEAPON_GRAVITY))
			q = objects_draw_overlay(q, 0, &objects, &object_menu,
						 local_screen, frame.width,
						 frame.height);
		if (!object_menu.open)
			q = hud_draw(q, 0, fps_smooth, &combat);
"""),
]

# El bloque de render de objetos y arma se reemplaza entero.
text = open("main.c", encoding="utf-8", newline="").read().replace("\r\n", "\n")
start = text.index("		/* Instancias y preview comparten")
end = text.index("		if (draw_n > 0) {", start)
main_pairs.append((text[start:end], """		if (!menu_full) {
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

			/* Arma en espacio de camara, con retroceso y apuntado. */
			if (combat.aiming) {
				offset[0] = -1.20f;
				offset[1] = 0.25f;
			}
			offset[2] = combat.recoil * 0.25f;
			if (combat.reload > 0.0f) offset[1] = -0.5f;
			create_local_world(place, offset, object_rotation);
			create_local_screen(held_screen, place, identity, view_screen);
			for (i = 0; combat.health > 0 && i < model->tri_count; i++) {
				const int *t = &model->tris[i * 3];
				emit_tri(held_screen, &model->verts[t[0]],
					 &model->verts[t[1]], &model->verts[t[2]],
					 model->cols[t[0]]);
			}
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

"""))
patch("main.c", main_pairs)

patch("gun.c", [("	place_gun(m);\n}", """	place_gun(m, GUN_YAW);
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
}""")])
print("OK")
