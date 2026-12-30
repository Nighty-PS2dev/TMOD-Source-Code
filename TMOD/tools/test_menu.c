#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "../src/camera.c"
#include "menu.h"

static void neutral(camera_t *c){pad_center_axes();pad_data=0;previous_pad_data=0;c->buttons_down=0;c->buttons_pressed=0;c->left_x=c->left_y=c->right_x=c->right_y=0;}
static void press(camera_t *c,unsigned short b){c->buttons_pressed=b;c->buttons_down=b;}
static void release(camera_t *c){c->buttons_pressed=0;c->buttons_down=0;}
int main(void){
 object_world_t *w=malloc(sizeof(*w));object_menu_t m;mesh_t map;camera_t c;int ok=1;
 mesh_init(&map,8192,4096,64);build_map(&map);objects_init(w);camera_init(&c);neutral(&c);menu_init(&m);
 c.pos[0]=0;c.pos[1]=30;c.pos[2]=500;c.yaw=0;c.pitch=-0.55f;
 press(&c,TMOD_PAD_TRIANGLE);menu_update(&m,w,&c,&map);release(&c);
 if(!m.open||m.selected!=0)ok=0;
 press(&c,TMOD_PAD_RIGHT);menu_update(&m,w,&c,&map);release(&c);if(m.selected!=1)ok=0;
 press(&c,TMOD_PAD_DOWN);menu_update(&m,w,&c,&map);release(&c);if(m.selected!=6)ok=0;
 press(&c,TMOD_PAD_LEFT);menu_update(&m,w,&c,&map);release(&c);if(m.selected!=5)ok=0;
 press(&c,TMOD_PAD_UP);menu_update(&m,w,&c,&map);release(&c);if(m.selected!=0)ok=0;
 press(&c,TMOD_PAD_RIGHT);menu_update(&m,w,&c,&map);release(&c);
 press(&c,TMOD_PAD_CROSS);menu_update(&m,w,&c,&map);release(&c);
 printf("menu select: open=%d placing=%d selected=%d valid=%d\n",m.open,m.placing,m.selected,m.placement_valid);
 if(!m.open||!m.placing||m.selected!=1||!m.placement_valid)ok=0;
 press(&c,TMOD_PAD_CROSS);menu_update(&m,w,&c,&map);release(&c);
 printf("menu spawn: open=%d count=%d\n",m.open,w->count);
 if(m.open||w->count!=1)ok=0;
 press(&c,TMOD_PAD_TRIANGLE);menu_update(&m,w,&c,&map);release(&c);
 press(&c,TMOD_PAD_CROSS);menu_update(&m,w,&c,&map);release(&c);
 press(&c,TMOD_PAD_CIRCLE);menu_update(&m,w,&c,&map);release(&c);
 if(!m.open||m.placing)ok=0;
 press(&c,TMOD_PAD_TRIANGLE);menu_update(&m,w,&c,&map);release(&c);if(m.open)ok=0;
 /* Una ghost cercana al jugador se ve, pero no se puede colocar. */
 m.open=1;m.placing=1;m.selected=1;c.pitch=-1.45f;
 objects_compute_placement(w,&m,&c,&map);
 if(!m.placement_visible||m.placement_valid)ok=0;
 printf("menu tests: %s\n",ok?"OK":"FAIL");return ok?0:7;
}
