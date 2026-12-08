#include "library_ui.h"
#include "covers.h"
#include "platform.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t fb[SCREEN_W*SCREEN_H],saved[SCREEN_W*SCREEN_H],normal[SCREEN_W*SCREEN_H];
uint32_t *platform_framebuffer(void){return fb;}
void platform_text(int x,int y,const char *s,uint32_t c,int scale){(void)x;(void)y;(void)s;(void)c;(void)scale;}
void covers_init(void){}void covers_shutdown(void){}void covers_request(const Game *g){(void)g;}
const uint32_t *covers_acquire(const Game *g,int *w,int *h,void **handle){(void)g;*w=*h=0;*handle=NULL;return NULL;}
void covers_release(void *handle){(void)handle;}
void covers_status(char *text,size_t cap){snprintf(text,cap,"Ready");}
static Game games[1]={{0}};
static void draw(float seconds){
    library_ui_launch(seconds<0?-1:(float)(seconds/NPS64_LIBRARY_LAUNCH_SECONDS));
    library_ui_draw(games,1,0,0xff48dac1,"Select a game","",false,0);
}
int main(void){
    snprintf(games[0].name,sizeof games[0].name,"Super Mario 64 (USA).n64");library_ui_init();
    draw(-1);memcpy(normal,fb,sizeof fb);
    draw(0);draw(.5f);draw(1);draw(1.5f);
    assert(NPS64_LIBRARY_ZOOM_START==NPS64_LIBRARY_INSERT_END);
    draw(1.8f);memcpy(saved,fb,sizeof fb);draw(2);assert(memcmp(saved,fb,sizeof fb));
    /* The camera continues immediately after insertion, before the black fade. */
    draw(2);assert(memcmp(saved,fb,sizeof fb));unsigned visible=0;
    for(unsigned i=0;i<SCREEN_W*SCREEN_H;i++)if(fb[i]!=0xff000000u)visible++;
    assert(visible>SCREEN_W*SCREEN_H/2);
    draw(2.5f);draw((float)NPS64_LIBRARY_LAUNCH_SECONDS);
    for(unsigned i=0;i<SCREEN_W*SCREEN_H;i++)assert(fb[i]==0xff000000u);
    draw(-1);assert(!memcmp(normal,fb,sizeof fb));
    /* Repeated launches release and reconstruct their temporary camera image. */
    for(unsigned j=0;j<3;j++){draw(0);draw(2);draw(2.6f);draw(-1);}
    library_ui_shutdown();
    puts("PASS launch: no inserted hold, continuous camera approach, visible zoom, final black, cancellation restores library, repeated launch cleanup");
}
