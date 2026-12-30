#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "objects.h"

static void neutral(camera_t *c) {
    c->buttons_down=0; c->buttons_pressed=0;
    c->left_x=c->left_y=c->right_x=c->right_y=0;
}
static void aim(camera_t *c, const VECTOR *p) {
    float dx=p[0][0]-c->pos[0], dy=p[0][1]-c->pos[1], dz=p[0][2]-c->pos[2];
    c->yaw=atan2f(-dx,-dz);
    c->pitch=atan2f(dy,sqrtf(dx*dx+dz*dz));
}
static int closef(float a,float b,float e){return fabsf(a-b)<e;}
int main(void) {
    object_world_t *w=malloc(sizeof(*w));
    object_menu_t menu;
    mesh_t map;
    camera_t cam;
    VECTOR p;
    int idx,i,ok=1;
    mesh_init(&map,8192,4096,64); build_map(&map);
    objects_init(w); memset(&menu,0,sizeof(menu)); camera_init(&cam); neutral(&cam);
    cam.pos[0]=0;cam.pos[1]=30;cam.pos[2]=500;cam.yaw=0;cam.pitch=-0.55f;
    menu.open=1;menu.placing=1;menu.selected=1;
    if(!objects_compute_placement(w,&menu,&cam,&map)) {puts("placement failed");return 2;}
    printf("placement: %.2f %.2f %.2f valid=%d\n",menu.placement_pos[0],menu.placement_pos[1],menu.placement_pos[2],menu.placement_valid);
    idx=objects_spawn(w,1,&menu.placement_pos); if(idx<0)return 3;
    for(i=0;i<180;i++) objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("fall: y=%.3f bottom=%.3f grounded=%d state=%d\n",w->instances[idx].pos[1],w->instances[idx].world_bounds.y0,w->instances[idx].grounded,w->instances[idx].state);
    if(!closef(w->instances[idx].world_bounds.y0,0,0.2f))ok=0;
    /* Colocar un objeto a la vista y comprobar rayo/agarre. */
    p[0]=0;p[1]=5;p[2]=450;p[3]=1;
    idx=objects_spawn(w,2,&p); if(idx<0)return 4;
    cam.pos[0]=0;cam.pos[1]=30;cam.pos[2]=500;aim(&cam,&w->instances[idx].pos);neutral(&cam);
    objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("target: %d expected=%d distance=%.2f\n",w->target,idx,w->target_distance);
    if(w->target!=idx)ok=0;
    cam.buttons_down=TMOD_PAD_R2;cam.buttons_pressed=TMOD_PAD_R2;
    objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("grab: held=%d state=%d\n",w->held,w->instances[idx].state);
    if(w->held!=idx || w->instances[idx].state!=OBJECT_HELD)ok=0;
    if(!w->instances[idx].highlighted)ok=0;
    cam.buttons_pressed=0;cam.pos[2]=490;aim(&cam,&w->instances[idx].pos);
    objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("held follow: z=%.2f\n",w->instances[idx].pos[2]);
    cam.buttons_down=0;cam.buttons_pressed=0;objects_update(w,&cam,&map,1.0f/60.0f,1);
    if(w->held>=0 || w->instances[idx].state!=OBJECT_FREE)ok=0;
    /* Apuntar de nuevo y suspender. */
    aim(&cam,&w->instances[idx].pos);objects_update(w,&cam,&map,1.0f/60.0f,1);
    cam.buttons_down=TMOD_PAD_R3;cam.buttons_pressed=TMOD_PAD_R3;objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("suspend: state=%d y=%.2f\n",w->instances[idx].state,w->instances[idx].pos[1]);
    if(w->instances[idx].state!=OBJECT_SUSPENDED)ok=0;
    float suspended_y=w->instances[idx].pos[1];cam.buttons_down=0;cam.buttons_pressed=0;
    for(i=0;i<30;i++)objects_update(w,&cam,&map,1.0f/60.0f,1);
    if(!closef(suspended_y,w->instances[idx].pos[1],0.01f))ok=0;
    /* L2: rotacion y translacion. */
    aim(&cam,&w->instances[idx].pos);objects_update(w,&cam,&map,1.0f/60.0f,1);
    cam.buttons_down=TMOD_PAD_L2;cam.buttons_pressed=TMOD_PAD_L2;objects_update(w,&cam,&map,1.0f/60.0f,1);
    if(!w->manipulating)ok=0;
    float oldx=w->instances[idx].pos[0],oldr=w->instances[idx].rot[0];
    cam.buttons_pressed=0;cam.left_x=1;cam.left_y=-1;cam.right_x=1;
    objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("manip: x %.2f->%.2f rot %.2f->%.2f\n",oldx,w->instances[idx].pos[0],oldr,w->instances[idx].rot[0]);
    if(closef(oldx,w->instances[idx].pos[0],0.001f) || closef(oldr,w->instances[idx].rot[0],0.001f))ok=0;
    cam.buttons_down=0;cam.buttons_pressed=0;cam.left_x=cam.left_y=cam.right_x=0;objects_update(w,&cam,&map,1.0f/60.0f,1);
    printf("objects tests: %s\n",ok?"OK":"FAIL");
    return ok?0:5;
}
