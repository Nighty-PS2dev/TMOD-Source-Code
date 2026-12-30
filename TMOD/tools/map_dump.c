/*
 * Utilidades host exclusivamente para tools/preview.py.
 * No se compilan ni se enlazan en TMOD.elf.
 */
#include <stdio.h>
#include <string.h>
#include "tmod.h"

int main(int argc, char **argv)
{
	mesh_t m;
	int gun = argc > 1 && strcmp(argv[1], "gun") == 0;

	if (gun) {
		mesh_init(&m, 4096, 2048, 0);
		build_gun(&m);
	} else {
		mesh_init(&m, 8192, 4096, 64);
		build_map(&m);
	}

	printf("%d %d\n", m.vert_count, m.tri_count);
	for (int i = 0; i < m.vert_count; i++) {
		printf("V %d %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n", i,
		       m.verts[i][0], m.verts[i][1], m.verts[i][2], m.verts[i][3],
		       m.cols[i][0], m.cols[i][1], m.cols[i][2]);
	}
	for (int i = 0; i < m.tri_count * 3; i++)
		printf("I %d\n", m.tris[i]);

	mesh_free(&m);
	return 0;
}
