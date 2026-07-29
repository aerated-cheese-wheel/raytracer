#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "obj_loader.h"

 typedef struct {
	float x, y, z;
} Vec3;

 typedef struct {
	int v1, v2, v3;
} Face;
// i should change this later
#define MAX_VERTS 100000
#define MAX_FACES 100000

Vec3 vertices[MAX_VERTS];
Face faces[MAX_FACES];
int vcount = 0, fcount = 0;

void load_obj(const char *filename) {
	FILE *f = fopen(filename, "r");
	if (!f) { perror("Process 'openobj'"); exit(1); }
	
	char line[256];
	while(fgets(line, sizeof(line), f)) {
		if (line[0] == 'v' && line[1] == ' ') {
			sscanf(line, "v %f %f %f", &vertices[vcount].x, &vertices[vcount].y, &vertices[vcount].z);
			vcount++;
		} else if (line[0] == 'f') {
			sscanf(line, "f %d %d %d", &faces[fcount].v1, &faces[fcount].v2, &faces[fcount].v3);
		fcount++;	
		}
	}
	fclose(f);
	
	printf("OBJ loaded: %d vertices, %d faces\n", vcount, fcount);
}
