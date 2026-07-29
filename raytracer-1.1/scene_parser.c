#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_OBJECTS 256

typedef enum { SPHERE, CYLINDER, PLANE, LIGHT, CAMERA, INTERSECT } ObjType;

typedef struct {
    float x,y,z;
} Vec3;

typedef struct {
    ObjType type;
    Vec3 pos;
    Vec3 normal;    // plane normal
    Vec3 color;     // material or light color
    float radius;
    float height;
    float fov;
    float reflect;
    float intensity;
    float angle;    // for intersect()
    char mat[32];   // material name
    char name[32];  // group name
} Object;

Object objects[MAX_OBJECTS];
int object_count = 0;

char *trim(char *s) {
    while (isspace(*s)) s++;
    char *end = s + strlen(s) - 1;
    while (end > s && isspace(*end)) *end-- = '\0';
    return s;
}

void parseVec3(char *str, Vec3 *v) {
    sscanf(str, "%f , %f , %f", &v->x, &v->y, &v->z);
}

void addObject(Object o) {
    if (object_count < MAX_OBJECTS) {
        objects[object_count++] = o;
    }
}

void parseScene(const char *filename) {
    FILE *f = fopen(filename, "r");
    if (!f) { perror("open scene"); exit(1); }

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char *tok = trim(line);

        if (strncmp(tok, "sphere", 6) == 0) {
            Object o = {0};
            o.type = SPHERE;
            while (fgets(line, sizeof(line), f)) {
                tok = trim(line);
                if (tok[0] == '}') break;
                if (strncmp(tok, "pos", 3) == 0) parseVec3(tok+3, &o.pos);
                if (strncmp(tok, "radius", 6) == 0) sscanf(tok+6, "%f", &o.radius);
                if (strncmp(tok, "mat", 3) == 0) sscanf(tok+3, "%s", o.mat);
                if (strncmp(tok, "reflect", 7) == 0) sscanf(tok+7, "%f", &o.reflect);
            }
            addObject(o);
        }
        else if (strncmp(tok, "cylinder", 8) == 0) {
            Object o = {0};
            o.type = CYLINDER;
            while (fgets(line, sizeof(line), f)) {
                tok = trim(line);
                if (tok[0] == '}') break;
                if (strncmp(tok, "pos", 3) == 0) parseVec3(tok+3, &o.pos);
                if (strncmp(tok, "size", 4) == 0) sscanf(tok+4, "%f , %f", &o.radius, &o.height);
                if (strncmp(tok, "mat", 3) == 0) sscanf(tok+3, "%s", o.mat);
            }
            addObject(o);
        }
        else if (strncmp(tok, "plane", 5) == 0) {
            Object o = {0};
            o.type = PLANE;
            while (fgets(line, sizeof(line), f)) {
                tok = trim(line);
                if (tok[0] == '}') break;
                if (strncmp(tok, "pos", 3) == 0) parseVec3(tok+3, &o.pos);
                if (strncmp(tok, "normal", 6) == 0) parseVec3(tok+6, &o.normal);
                if (strncmp(tok, "mat", 3) == 0) sscanf(tok+3, "%s", o.mat);
            }
            addObject(o);
        }
        else if (strncmp(tok, "light", 5) == 0) {
            Object o = {0};
            o.type = LIGHT;
            while (fgets(line, sizeof(line), f)) {
                tok = trim(line);
                if (tok[0] == '}') break;
                if (strncmp(tok, "pos", 3) == 0) parseVec3(tok+3, &o.pos);
                if (strncmp(tok, "color", 5) == 0) parseVec3(tok+5, &o.color);
                if (strncmp(tok, "intensity", 9) == 0) sscanf(tok+9, "%f", &o.intensity);
            }
            addObject(o);
        }
        else if (strncmp(tok, "camera", 6) == 0) {
            Object o = {0};
            o.type = CAMERA;
            while (fgets(line, sizeof(line), f)) {
                tok = trim(line);
                if (tok[0] == '}') break;
                if (strncmp(tok, "pos", 3) == 0) parseVec3(tok+3, &o.pos);
                if (strncmp(tok, "lookat", 6) == 0) parseVec3(tok+6, &o.normal);
                if (strncmp(tok, "fov", 3) == 0) sscanf(tok+3, "%f", &o.fov);
            }
            addObject(o);
        }
        else if (strncmp(tok, "intersect", 9) == 0) {
            Object o = {0};
            o.type = INTERSECT;
            sscanf(tok+9, "(%f):", &o.angle);
            // Next block is parsed as child object (e.g. cylinder)
            // TODO: link with hierarchy if needed
            addObject(o);
        }
    }

    fclose(f);
}

int sceneish() {
    parseScene("example.scene");
    for (int i=0; i<object_count; i++) {
        Object *o = &objects[i];
        printf("[%d] type=%d pos=(%.1f,%.1f,%.1f) mat=%s\n",
               i, o->type, o->pos.x, o->pos.y, o->pos.z, o->mat);
    }
    return 0;
}
