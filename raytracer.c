// Flexible Raytracer with Scene File & Math Shapes
// Build: gcc -O2 -std=c99 -lm -o raytracer raytracer.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <float.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct { double x,y,z; } v3;
static inline v3 v(double x,double y,double z){ return (v3){x,y,z}; }
static inline v3 add(v3 a,v3 b){ return v(a.x+b.x, a.y+b.y, a.z+b.z); }
static inline v3 sub(v3 a,v3 b){ return v(a.x-b.x, a.y-b.y, a.z-b.z); }
static inline v3 mul(v3 a,double s){ return v(a.x*s, a.y*s, a.z*s); }
static inline v3 mulc(v3 a,v3 b){ return v(a.x*b.x, a.y*b.y, a.z*b.z); }
static inline double dot(v3 a,v3 b){ return a.x*b.x + a.y*b.y + a.z*b.z; }
static inline v3 norm(v3 a){ double l = sqrt(dot(a,a)); return l>0?v(a.x/l,a.y/l,a.z/l):a; }

typedef struct { v3 origin, dir; } Ray;
typedef enum { SPHERE, PLANE } ShapeType;

typedef struct {
    ShapeType type;
    v3 pos; double radius;  // sphere
    v3 normal; double d;    // plane
    v3 color; double reflect;
} Object;

#define MAX_OBJS 256
Object objs[MAX_OBJS];
int obj_count = 0;

// Add sphere
void add_sphere(v3 c,double r,v3 col,double refl){
    objs[obj_count++] = (Object){SPHERE,c,r,v(0,0,0),0,col,refl};
}
// Add plane
void add_plane(v3 n,double d,v3 col,double refl){
    objs[obj_count++] = (Object){PLANE,v(0,0,0),0,n,d,col,refl};
}

int intersect_sphere(Ray ray,Object*o,double*t){
    v3 oc=sub(ray.origin,o->pos);
    double a=dot(ray.dir,ray.dir);
    double b=2*dot(oc,ray.dir);
    double c=dot(oc,oc)-o->radius*o->radius;
    double disc=b*b-4*a*c; if(disc<0) return 0;
    double sq=sqrt(disc);
    double t0=(-b-sq)/(2*a),t1=(-b+sq)/(2*a);
    double tt=(t0>1e-6?t0:(t1>1e-6?t1:-1));
    if(tt>0){*t=tt;return 1;}return 0;
}
int intersect_plane(Ray ray,Object*o,double*t){
    double denom=dot(o->normal,ray.dir);
    if(fabs(denom)<1e-6)return 0;
    double tt=-(dot(o->normal,ray.origin)+o->d)/denom;
    if(tt>1e-6){*t=tt;return 1;}return 0;
}

int trace(Ray ray,double*t,int*hit){
    double best=1e30;int h=-1;
    for(int i=0;i<obj_count;i++){
        double tt;int ok=0;
        if(objs[i].type==SPHERE)ok=intersect_sphere(ray,&objs[i],&tt);
        else if(objs[i].type==PLANE)ok=intersect_plane(ray,&objs[i],&tt);
        if(ok&&tt<best){best=tt;h=i;}
    }
    if(h<0)return 0;*t=best;*hit=h;return 1;
}

v3 reflect(v3 I,v3 N){return sub(I,mul(N,2*dot(I,N)));}
v3 cast(Ray ray,int depth){
    if(depth>4)return v(0,0,0);
    double t;int idx;
    if(!trace(ray,&t,&idx)){
        return v(0.7,0.9,1.0);
    }
    Object o=objs[idx];
    v3 hit=add(ray.origin,mul(ray.dir,t));
    v3 N=(o.type==SPHERE)?norm(sub(hit,o.pos)):o.normal;

    // light
    v3 light=v(5,10,-2), L=norm(sub(light,hit));
    double diff=fmax(0,dot(N,L));
    v3 col=mulc(o.color,v(0.1+0.9*diff,0.1+0.9*diff,0.1+0.9*diff));

    if(o.reflect>0){
        Ray r2={add(hit,mul(N,1e-4)),reflect(ray.dir,N)};
        v3 refl=cast(r2,depth+1);
        col=add(mul(col,1-o.reflect),mul(refl,o.reflect));
    }
    return col;
}

void save_ppm(const char*fn,int W,int H,v3*img){
    FILE*f=fopen(fn,"wb");fprintf(f,"P6\n%d %d\n255\n",W,H);
    for(int i=0;i<W*H;i++){
        unsigned char r=(unsigned char)(fmin(1,img[i].x)*255);
        unsigned char g=(unsigned char)(fmin(1,img[i].y)*255);
        unsigned char b=(unsigned char)(fmin(1,img[i].z)*255);
        fputc(r,f);fputc(g,f);fputc(b,f);
    }fclose(f);
}

void load_scene(const char*fn){
    FILE*f=fopen(fn,"r");if(!f){perror("scene");exit(1);}
    char t[16];
    while(fscanf(f,"%15s",t)==1){
        if(t[0]=='#'){fscanf(f,"%*[^\n]");continue;}
        if(strcmp(t,"sphere")==0){
            double x,y,z,r,cr,cg,cb,re;fscanf(f,"%lf%lf%lf%lf%lf%lf%lf%lf",&x,&y,&z,&r,&cr,&cg,&cb,&re);
            add_sphere(v(x,y,z),r,v(cr,cg,cb),re);
        }else if(strcmp(t,"plane")==0){
            double nx,ny,nz,d,cr,cg,cb,re;fscanf(f,"%lf%lf%lf%lf%lf%lf%lf%lf",&nx,&ny,&nz,&d,&cr,&cg,&cb,&re);
            add_plane(norm(v(nx,ny,nz)),d,v(cr,cg,cb),re);
        }
    }
    fclose(f);
}

int main(int argc,char**argv){
    if(argc<6){
        printf("Usage: %s scene.txt out.ppm width height spp\n",argv[0]);
        return 1;
    }
    const char*scene=argv[1],*out=argv[2];
    int W=atoi(argv[3]),H=atoi(argv[4]),S=atoi(argv[5]);
    load_scene(scene);

    v3*img=malloc(sizeof(v3)*W*H);
    double aspect=(double)W/H,scale=tan(M_PI/3/2);
    for(int y=0;y<H;y++){
        for(int x=0;x<W;x++){
            v3 col=v(0,0,0);
            for(int sy=0;sy<S;sy++)for(int sx=0;sx<S;sx++){
                double u=((x+(sx+0.5)/S)/(double)W*2-1)*aspect*scale;
                double vcoord=(1-(y+(sy+0.5)/S)/(double)H*2)*scale;
                Ray r={v(0,0,0),norm(v(u,vcoord,-1))};
                col=add(col,cast(r,0));
            }
            img[y*W+x]=mul(col,1.0/(S*S));
        }
    }
    save_ppm(out,W,H,img);
    free(img);
    return 0;
}
