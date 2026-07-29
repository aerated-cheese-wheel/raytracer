// raytracer.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define MAX_OBJS 10000
#define WIDTH  400
#define HEIGHT 300

typedef struct { double x,y,z; } v3;
typedef struct { v3 orig, dir; } Ray;
typedef struct { v3 col; } Material;

typedef enum { SPHERE, PLANE, TRI } ObjType;

typedef struct {
    ObjType type;
    Material mat;
    union {
        struct { v3 c; double r; } sphere;
        struct { v3 n; double d; } plane;
        struct { v3 a,b,c; } tri;
    };
} Object;

Object objs[MAX_OBJS];
int obj_count=0;

v3 v(double x,double y,double z){v3 r={x,y,z};return r;}
v3 add(v3 a,v3 b){return v(a.x+b.x,a.y+b.y,a.z+b.z);}
v3 sub(v3 a,v3 b){return v(a.x-b.x,a.y-b.y,a.z-b.z);}
v3 mul(v3 a,double s){return v(a.x*s,a.y*s,a.z*s);}
double dot(v3 a,v3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
v3 cross(v3 a,v3 b){return v(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
v3 norm(v3 a){double l=sqrt(dot(a,a)); return l>1e-9?v(a.x/l,a.y/l,a.z/l):v(0,0,0);}

typedef struct { int hit; double t; v3 p,n; Material mat; } Hit;

int hit_sphere(Ray r,Object *o,double *t,v3 *n){
    v3 oc=sub(r.orig,o->sphere.c);
    double b=dot(oc,r.dir);
    double c=dot(oc,oc)-o->sphere.r*o->sphere.r;
    double h=b*b-c;
    if(h<0)return 0;
    h=sqrt(h);
    double t0=-b-h,t1=-b+h;
    double tt=t0>1e-4?t0:(t1>1e-4?t1:-1);
    if(tt<0)return 0;
    *t=tt; *n=norm(sub(add(r.orig,mul(r.dir,tt)),o->sphere.c));
    return 1;
}
int hit_plane(Ray r,Object *o,double *t,v3 *n){
    double denom=dot(o->plane.n,r.dir);
    if(fabs(denom)<1e-6)return 0;
    double tt=-(dot(o->plane.n,r.orig)+o->plane.d)/denom;
    if(tt<1e-4)return 0;
    *t=tt; *n=o->plane.n; return 1;
}
int hit_tri(Ray r,Object *o,double *t,v3 *n){
    v3 e1=sub(o->tri.b,o->tri.a), e2=sub(o->tri.c,o->tri.a);
    v3 p=cross(r.dir,e2); double det=dot(e1,p);
    if(fabs(det)<1e-8)return 0;
    double inv=1/det;
    v3 tv=sub(r.orig,o->tri.a);
    double u=dot(tv,p)*inv; if(u<0||u>1)return 0;
    v3 q=cross(tv,e1);
    double v_=dot(r.dir,q)*inv; if(v_<0||u+v_>1)return 0;
    double tt=dot(e2,q)*inv; if(tt<1e-4)return 0;
    *t=tt; *n=norm(cross(e1,e2)); return 1;
}

Hit trace(Ray r){
    Hit best={0};
    double closest=1e9;
    for(int i=0;i<obj_count;i++){
        Object *o=&objs[i];
        double t; v3 n;
        int ok=0;
        if(o->type==SPHERE) ok=hit_sphere(r,o,&t,&n);
        if(o->type==PLANE)  ok=hit_plane(r,o,&t,&n);
        if(o->type==TRI)    ok=hit_tri(r,o,&t,&n);
        if(ok && t<closest){
            closest=t;
            best.hit=1; best.t=t;
            best.p=add(r.orig,mul(r.dir,t));
            best.n=n; best.mat=o->mat;
        }
    }
    return best;
}

v3 shade(Hit h){
    v3 light=v(5,5,-5);
    v3 l=norm(sub(light,h.p));
    double diff=fmax(0,dot(h.n,l));
    v3 c=mul(h.mat.col,diff+0.1);
    return c;
}

v3 render(Ray r){
    Hit h=trace(r);
    if(!h.hit) return v(0.2,0.2,0.4); // background
    return shade(h);
}

void add_sphere(double x,double y,double z,double r,double cr,double cg,double cb){
    Object o; o.type=SPHERE; o.sphere.c=v(x,y,z); o.sphere.r=r; o.mat.col=v(cr,cg,cb);
    objs[obj_count++]=o;
}
void add_plane(double nx,double ny,double nz,double d,double cr,double cg,double cb){
    Object o; o.type=PLANE; o.plane.n=norm(v(nx,ny,nz)); o.plane.d=d; o.mat.col=v(cr,cg,cb);
    objs[obj_count++]=o;
}
void add_tri(v3 a,v3 b,v3 c,double cr,double cg,double cb){
    Object o; o.type=TRI; o.tri.a=a;o.tri.b=b;o.tri.c=c; o.mat.col=v(cr,cg,cb);
    objs[obj_count++]=o;
}

void load_scene(const char *fn){
    FILE *f=fopen(fn,"r");
    if(!f){perror("scene");exit(1);}
    char line[256];
    while(fgets(line,sizeof(line),f)){
        if(line[0]=='#'||strlen(line)<2) continue;
        if(strncmp(line,"sphere",6)==0){
            double x,y,z,r,cr,cg,cb;
            sscanf(line,"sphere %lf %lf %lf %lf %lf %lf %lf",&x,&y,&z,&r,&cr,&cg,&cb);
            add_sphere(x,y,z,r,cr,cg,cb);
        } else if(strncmp(line,"plane",5)==0){
            double nx,ny,nz,d,cr,cg,cb;
            sscanf(line,"plane %lf %lf %lf %lf %lf %lf %lf",&nx,&ny,&nz,&d,&cr,&cg,&cb);
            add_plane(nx,ny,nz,d,cr,cg,cb);
        }
    }
    fclose(f);
}
void load_obj(const char *fn){
    FILE *f=fopen(fn,"r");
    if(!f){perror("obj");exit(1);}
    v3 verts[10000]; int vcount=0;
    char line[256];
    while(fgets(line,sizeof(line),f)){
        if(line[0]=='v'&&line[1]==' '){
            double x,y,z; sscanf(line,"v %lf %lf %lf",&x,&y,&z);
            verts[vcount++]=v(x,y,z);
        } else if(line[0]=='f'){
            int a,b,c; sscanf(line,"f %d %d %d",&a,&b,&c);
            add_tri(verts[a-1],verts[b-1],verts[c-1],0.8,0.2,0.2);
        }
    }
    fclose(f);
}

int main(int argc,char **argv){
    if(argc<2){fprintf(stderr,"Usage: %s <scene|obj>\n",argv[0]);return 1;}
    char *fn=argv[1];
    if(strstr(fn,".scene")) load_scene(fn);
    else if(strstr(fn,".obj")) load_obj(fn);
    else {fprintf(stderr,"Unknown file type\n");return 1;}

    FILE *out=fopen("out.ppm","w");
    fprintf(out,"P3\n%d %d\n255\n",WIDTH,HEIGHT);

    v3 cam=v(0,0,0);
    for(int y=0;y<HEIGHT;y++){
        for(int x=0;x<WIDTH;x++){
            double u=(2*((x+0.5)/(double)WIDTH)-1)*WIDTH/(double)HEIGHT;
            double v_=(1-2*((y+0.5)/(double)HEIGHT));
            Ray r={cam,norm(v(u,v_,-1))};
            v3 c=render(r);
            int R=(int)(fmin(1,c.x)*255);
            int G=(int)(fmin(1,c.y)*255);
            int B=(int)(fmin(1,c.z)*255);
            fprintf(out,"%d %d %d ",R,G,B);
        }
        fprintf(out,"\n");
    }
    fclose(out);
    printf("Wrote out.ppm\n");
    return 0;
}
