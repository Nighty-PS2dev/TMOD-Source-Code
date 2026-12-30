#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "../src/camera.c"
#include "objects.h"

static void clear_objects(object_world_t *w) {
    int i; for(i=0;i<OBJECT_MAX_INSTANCES;i++) w->instances[i].active=0;
    w->count=0;w->held=-1;w->target=-1;w->manipulating=0;w->manipulate_index=-1;
}
static void neutral(camera_t *c) {
    pad_center_axes();pad_data=0;previous_pad_data=0;
    c->buttons_down=0;c->buttons_pressed=0;c->left_x=c->left_y=c->right_x=c->right_y=0;
}
static void put(VECTOR p,float x,float y,float z){p[0]=x;p[1]=y;p[2]=z;p[3]=1;}
static int nearf(float a,float b,float e){return fabsf(a-b)<e;}
int main(void) {
    object_world_t *w=malloc(sizeof(*w)); mesh_t map; camera_t cam;
    collider_t extra[OBJECT_MAX_INSTANCES]; VECTOR p; int i,n,idx,ok=1;
    mesh_init(&map,8192,4096,64);build_map(&map);objects_init(w);camera_init(&cam);neutral(&cam);
    /* Un objeto alto y suspendido bloquea horizontalmente. */
    clear_objects(w);put(p,0,9,450);idx=objects_spawn(w,5,&p);
    w->instances[idx].state=OBJECT_SUSPENDED;objects_sync(w);
    cam.pos[0]=0;cam.pos[1]=30;cam.pos[2]=500;cam.vertical_velocity=0;cam.on_ground=1;buttons.ljoy_v=0;
    for(i=0;i<120;i++){n=objects_collision_list(w,extra,32);camera_update_with_colliders(&cam,1.0f/60.0f,&map,extra,n);}
    printf("player block: z=%.2f feet=%.2f\n",cam.pos[2],cam.pos[1]-30);
    if(cam.pos[2]<w->instances[idx].world_bounds.z1+PLAYER_RADIUS-0.3f)ok=0;
    /* El mismo objeto es una plataforma cuando el jugador cae encima. */
    camera_init(&cam);neutral(&cam);cam.pos[0]=0;cam.pos[2]=450;cam.pos[1]=52.5;cam.on_ground=0;
    for(i=0;i<120;i++){n=objects_collision_list(w,extra,32);camera_update_with_colliders(&cam,1.0f/60.0f,&map,extra,n);}
    printf("player support: feet=%.2f ground=%d top=%.2f\n",cam.pos[1]-30,cam.on_ground,w->instances[idx].world_bounds.y1);
    if(!nearf(cam.pos[1]-30,w->instances[idx].world_bounds.y1,0.2f)||!cam.on_ground)ok=0;
    /* Una caja libre cae sobre un banco del mapa. */
    clear_objects(w);camera_init(&cam);neutral(&cam);put(p,125,50,440);idx=objects_spawn(w,2,&p);
    for(i=0;i<240;i++)objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("map support: bottom=%.2f grounded=%d\n",w->instances[idx].world_bounds.y0,w->instances[idx].grounded);
    if(!nearf(w->instances[idx].world_bounds.y0,18.0f,0.3f))ok=0;
    /* Dos cajas libres no deben atravesarse al apilarse. */
    clear_objects(w);put(p,0,50,400);int a=objects_spawn(w,2,&p);put(p,0,80,400);int b=objects_spawn(w,2,&p);
    for(i=0;i<300;i++)objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("stack: a bottom=%.2f top=%.2f; b bottom=%.2f top=%.2f\n",w->instances[a].world_bounds.y0,w->instances[a].world_bounds.y1,w->instances[b].world_bounds.y0,w->instances[b].world_bounds.y1);
    if(w->instances[b].world_bounds.y0<w->instances[a].world_bounds.y1-0.4f||w->instances[b].world_bounds.y0<1.0f)ok=0;
    printf("dynamic tests: %s\n",ok?"OK":"FAIL");return ok?0:6;
}
