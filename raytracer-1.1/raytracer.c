// raytracer.c
// Compile: gcc -O2 -std=c99 raytracer.c -o raytracer -lm

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "scene_parser.h"
#include "obj_loader.h"


#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ------------------ VECTOR ------------------
typedef struct { double x,y,z; } v3;
static inline v3 v(double x,double y,double z){ return (v3){x,y,z}; }
static inline v3 add(v3 a,v3 b){ return v(a.x+b.x,a.y+b.y,a.z+b.z); }
static inline v3 sub(v3 a,v3 b){ return v(a.x-b.x,a.y-b.y,a.z-b.z); }
static inline v3 mul(v3 a,double s){ return v(a.x*s,a.y*s,a.z*s); }
static inline double dot(v3 a,v3 b){ return a.x*b.x + a.y*b.y + a.z*b.z; }
static inline v3 cross(v3 a,v3 b){ return v(a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x); }
static inline v3 norm(v3 a){ double l=sqrt(dot(a,a)); return l>1e-9?v(a.x/l,a.y/l,a.z/l):v(0,0,0); }
static inline double clamp(double x,double a,double b){ return x<a?a:(x>b?b:x); }

// ------------------ STRUCTS ------------------
typedef struct { char name[64]; v3 color; double rough, ior, trans; char texfile[128]; } Material;
typedef enum {SPHERE,PLANE,BOX,TRI,CONE,HOLE} ShapeType;
typedef struct { ShapeType t; v3 p,n; double r,h; v3 min,max,a,b,c; int matid; } Obj;
typedef enum {POINT,DIR} LightType;
typedef struct { LightType t; v3 pos,dir,col; } Light;
typedef struct { int enabled; int pixel_size; int scanlines; char palette[32]; } Retro;
typedef struct { v3 o,d; } Ray;

// ------------------ GLOBALS ------------------
#define MAX_OBJ 4096
#define MAX_MAT 256
#define MAX_LIGHT 64
static Obj objs[MAX_OBJ]; static int objn=0;
static Material mats[MAX_MAT]; static int matn=0;
static Light lights[MAX_LIGHT]; static int lightn=0;
static Retro retro={0,1,0,"none"};

// ------------------ HELPERS ------------------
int add_material(Material m){ mats[matn]=m; return matn++; }
int find_mat(const char* name){ for(int i=0;i<matn;i++) if(!strcmp(name,mats[i].name)) return i; return -1; }
void add_sphere(v3 p,double r,int mat){ objs[objn++]=(Obj){SPHERE,p,{0},r,0,{0},{0},{0},{0},{0},mat}; }
void add_plane(v3 n,double d,int mat){ objs[objn++]=(Obj){PLANE,v(0,0,0),norm(n),d,0,{0},{0},{0},{0},{0},mat}; }
void add_box(v3 mn,v3 mx,int mat){ objs[objn++]=(Obj){BOX,v(0,0,0),{0},0,0,mn,mx,{0},{0},{0},mat}; }
void add_tri(v3 a,v3 b,v3 c,int mat){ objs[objn++]=(Obj){TRI,v(0,0,0),{0},0,0,{0},{0},a,b,c,mat}; }
void add_cone(v3 p,double r,double h,int mat){ objs[objn++]=(Obj){CONE,p,{0},r,h,{0},{0},{0},{0},{0},mat}; }
void add_hole_box(v3 mn,v3 mx){ objs[objn++]=(Obj){HOLE,v(0,0,0),{0},0,0,mn,mx,{0},{0},{0},-1}; }

// ------------------ INTERSECTIONS ------------------
int hit_sphere(Ray r,Obj* o,double* t,v3* n){
    v3 oc=sub(r.o,o->p); double b=dot(oc,r.d), c=dot(oc,oc)-o->r*o->r; double disc=b*b-c;
    if(disc<0) return 0; disc=sqrt(disc);
    double t0=-b-disc, t1=-b+disc; double tt=(t0>1e-4?t0:(t1>1e-4?t1:-1)); if(tt<0) return 0;
    *t=tt; *n=norm(sub(add(r.o,mul(r.d,tt)),o->p)); return 1;
}
int hit_plane(Ray r,Obj* o,double* t,v3* n){
    double denom=dot(o->n,r.d); if(fabs(denom)<1e-6) return 0;
    double tt=-(dot(o->n,r.o)+o->r)/denom; if(tt<1e-4) return 0;
    *t=tt; *n=o->n; return 1;
}
int hit_box(Ray r,Obj* o,double* t,v3* n){
    double tmin=(o->min.x-r.o.x)/r.d.x,tmax=(o->max.x-r.o.x)/r.d.x; if(tmin>tmax){double tmp=tmin;tmin=tmax;tmax=tmp;}
    double tymin=(o->min.y-r.o.y)/r.d.y,tymax=(o->max.y-r.o.y)/r.d.y; if(tymin>tymax){double tmp=tymin;tymin=tymax;tymax=tmp;}
    if((tmin>tymax)||(tymin>tmax))return 0; if(tymin>tmin)tmin=tymin; if(tymax<tmax)tmax=tymax;
    double tzmin=(o->min.z-r.o.z)/r.d.z,tzmax=(o->max.z-r.o.z)/r.d.z; if(tzmin>tzmax){double tmp=tzmin;tzmin=tzmax;tzmax=tmp;}
    if((tmin>tzmax)||(tzmin>tmax))return 0; if(tzmin>tmin)tmin=tzmin; if(tzmax<tmax)tmax=tzmax;
    double tt=(tmin>1e-4?tmin:tmax); if(tt<1e-4)return 0; *t=tt; *n=v(0,0,0); return 1;
}
int hit_tri(Ray r,Obj* o,double* t,v3* n){
    v3 e1=sub(o->b,o->a), e2=sub(o->c,o->a), p=cross(r.d,e2); double det=dot(e1,p); if(fabs(det)<1e-8)return 0;
    double inv=1/det; v3 tv=sub(r.o,o->a); double u=dot(tv,p)*inv; if(u<0||u>1) return 0;
    v3 q=cross(tv,e1); double v=dot(r.d,q)*inv; if(v<0||u+v>1) return 0;
    double tt=dot(e2,q)*inv; if(tt<1e-4) return 0; *t=tt; *n=norm(cross(e1,e2)); return 1;
}
int hit_cone(Ray r,Obj* o,double* t,v3* n){
    v3 dp=sub(r.o,o->p); double k=(o->r/o->h)*(o->r/o->h);
    double a=dot(r.d,r.d)-k*r.d.y*r.d.y;
    double b=2*(dot(r.d,dp)-k*r.d.y*dp.y);
    double c=dot(dp,dp)-k*dp.y*dp.y; double disc=b*b-4*a*c;
    if(disc<0) return 0; disc=sqrt(disc);
    double t0=(-b-disc)/(2*a), t1=(-b+disc)/(2*a); double tt=(t0>1e-4?t0:(t1>1e-4?t1:-1)); if(tt<0) return 0;
    double y=dp.y+r.d.y*tt; if(y<0||y>o->h) return 0; *t=tt; *n=norm(sub(add(r.o,mul(r.d,tt)),o->p)); return 1;
}

// ------------------ TRACE ------------------
int trace(Ray r,double* t,int* id,v3* n){
    double best=1e30; int idx=-1; v3 nn;
    for(int i=0;i<objn;i++){
        double tt; v3 ttn; int hit=0;
        if(objs[i].t==SPHERE) hit=hit_sphere(r,&objs[i],&tt,&ttn);
        else if(objs[i].t==PLANE) hit=hit_plane(r,&objs[i],&tt,&ttn);
        else if(objs[i].t==BOX) hit=hit_box(r,&objs[i],&tt,&ttn);
        else if(objs[i].t==TRI) hit=hit_tri(r,&objs[i],&tt,&ttn);
        else if(objs[i].t==CONE) hit=hit_cone(r,&objs[i],&tt,&ttn);
        else if(objs[i].t==HOLE) continue; // holes don't cast rays
        if(hit && tt<best){ best=tt; idx=i; nn=ttn; }
    }
    if(idx<0) return 0; *t=best; *id=idx; *n=nn; return 1;
}

// ------------------ CAST ------------------
v3 cast(Ray r,int depth){
    if(depth>4) return v(0,0,0);
    double t; int id; v3 n;
    if(!trace(r,&t,&id,&n)) return v(0.5,0.7,1.0); // sky
    Obj* o=&objs[id]; Material m=mats[o->matid];
    v3 hit=add(r.o,mul(r.d,t));
    v3 col=mul(m.color,0.3); // ambient
    for(int i=0;i<lightn;i++){
        v3 L=(lights[i].t==DIR)?norm(lights[i].dir):norm(sub(lights[i].pos,hit));
        Ray sh={hit,L}; double ts; int sid; v3 sn;
        if(trace(sh,&ts,&sid,&sn)&&sid!=id) continue;
        double diff=fmax(0,dot(n,L));
        v3 R=sub(mul(n,2*dot(L,n)),L); double spec=pow(fmax(0,dot(norm(sub(r.o,hit)),R)),16);
        col=add(col,mul(m.color,diff));
        col=add(col,v(spec,spec,spec));
    }
    // clamp + gamma
    col.x=clamp(col.x,0,1); col.y=clamp(col.y,0,1); col.z=clamp(col.z,0,1);
    col.x=pow(col.x,0.4545); col.y=pow(col.y,0.4545); col.z=pow(col.z,0.4545);
    return col;
}

// ------------------ SCENE PARSE ------------------
void parse_scene(const char* fname){
    FILE* f=fopen(fname,"r"); if(!f){ fprintf(stderr,"Cannot open %s\n",fname); exit(1);}
    char line[256]; while(fgets(line,sizeof(line),f)){
        if(line[0]=='#'||line[0]=='\n') continue;
        char cmd[32]; sscanf(line,"%31s",cmd);
        if(!strcmp(cmd,"material")){
            char name[64]; double r,g,b,rough,ior,trans;
            sscanf(line,"%*s %63s %lf %lf %lf %lf %lf %lf",name,&r,&g,&b,&rough,&ior,&trans);
            Material m={0}; strcpy(m.name,name); m.color=v(r,g,b); m.rough=rough; m.ior=ior; m.trans=trans;
            add_material(m);
        } else if(!strcmp(cmd,"sphere")){
            double x,y,z,rad; char mat[64]; sscanf(line,"%*s %lf %lf %lf %lf %63s",&x,&y,&z,&rad,mat);
            int mid=find_mat(mat); if(mid<0) mid=0; add_sphere(v(x,y,z),rad,mid);
        } else if(!strcmp(cmd,"plane")){
            double nx,ny,nz,d; char mat[64]; sscanf(line,"%*s %lf %lf %lf %lf %63s",&nx,&ny,&nz,&d,mat);
            int mid=find_mat(mat); if(mid<0) mid=0; add_plane(v(nx,ny,nz),d,mid);
        } else if(!strcmp(cmd,"box")){
            double x0,y0,z0,x1,y1,z1; char mat[64]; sscanf(line,"%*s %lf %lf %lf %lf %lf %lf %63s",&x0,&y0,&z0,&x1,&y1,&z1,mat);
            int mid=find_mat(mat); if(mid<0) mid=0; add_box(v(x0,y0,z0),v(x1,y1,z1),mid);
        } else if(!strcmp(cmd,"tri")){
            double ax,ay,az,bx,by,bz,cx,cy,cz; char mat[64]; sscanf(line,"%*s %lf %lf %lf %lf %lf %lf %lf %lf %lf %63s",&ax,&ay,&az,&bx,&by,&bz,&cx,&cy,&cz,mat);
            int mid=find_mat(mat); if(mid<0) mid=0; add_tri(v(ax,ay,az),v(bx,by,bz),v(cx,cy,cz),mid);
        } else if(!strcmp(cmd,"cone")){
            double x,y,z,r,h; char mat[64]; sscanf(line,"%*s %lf %lf %lf %lf %lf %63s",&x,&y,&z,&r,&h,mat);
            int mid=find_mat(mat); if(mid<0) mid=0; add_cone(v(x,y,z),r,h,mid);
        } else if(!strcmp(cmd,"hole_box")){
            double x0,y0,z0,x1,y1,z1; sscanf(line,"%*s %lf %lf %lf %lf %lf %lf",&x0,&y0,&z0,&x1,&y1,&z1);
            add_hole_box(v(x0,y0,z0),v(x1,y1,z1));
        } else if(!strcmp(cmd,"light")){
            char type[16]; double x,y,z,r,g,b;
            sscanf(line,"%*s %15s %lf %lf %lf %lf %lf %lf",type,&x,&y,&z,&r,&g,&b);
            if(!strcmp(type,"point")) lights[lightn++]=(Light){POINT,v(x,y,z),{r,g,b}};
            else if(!strcmp(type,"dir")) lights[lightn++]=(Light){DIR,{0,0,0},norm(v(x,y,z)),{r,g,b}};
        } else if(!strcmp(cmd,"retro")){
            retro.enabled=1;
            sscanf(line,"%*s pixel_size %d scanlines %d palette %31s",&retro.pixel_size,&retro.scanlines,retro.palette);
        }
    }
    fclose(f);
}

// ------------------ MAIN ------------------
int main(int argc,char** argv){
    if(argc<5){ printf("Usage: %s scene.txt output.ppm width height\n",argv[0]); return 0; }
    int W=atoi(argv[3]),H=atoi(argv[4]);
    parse_scene(argv[1]);
    FILE* f=fopen(argv[2],"wb"); if(!f){ fprintf(stderr,"Cannot open output\n"); return 1; }
    fprintf(f,"P6\n%d %d\n255\n",W,H);
    for(int j=0;j<H;j++){
        for(int i=0;i<W;i++){
            double u=(2*(i+0.5)/W-1)*tan(M_PI/6)*W/(double)H;
            double v_=(1-2*(j+0.5)/H)*tan(M_PI/6);
            Ray r={v(0,0,0),norm(v(u,v_,-1))};
            v3 col=cast(r,0);

            // retro mode: pixelation + scanlines
            if(retro.enabled){
                if(i%retro.pixel_size!=0 || j%retro.pixel_size!=0) col=mul(col,0.9);
                if(retro.scanlines && (j%2==0)) col=mul(col,0.7);
            }

            unsigned char R=(unsigned char)(clamp(col.x,0,1)*255);
            unsigned char G=(unsigned char)(clamp(col.y,0,1)*255);
            unsigned char B=(unsigned char)(clamp(col.z,0,1)*255);
            fputc(R,f); fputc(G,f); fputc(B,f);
        }
    fclose(f);
    printf("Rendered %s -> %s\n",argv[1],argv[2]);
    return 0;
}
