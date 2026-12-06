#define _POSIX_C_SOURCE 200809L
#include "library_ui.h"
#include "ui_gpu.h"
#include "i18n.h"
#include "covers.h"
#include "platform.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
static uint32_t fb[SCREEN_W*SCREEN_H],cover[256*256];
static unsigned generation=1;
#ifdef NPS64_VULKAN_UI
static void *scanout[3];static bool registered;static unsigned expected_index;
bool platform_gpu_scanout_register(void *const buffers[3]){
 if(getenv("UI_COPY_PATH"))return false;
 assert(!registered);for(unsigned i=0;i<3;i++){assert(buffers[i]);scanout[i]=buffers[i];}
 assert(scanout[0]!=scanout[1]&&scanout[1]!=scanout[2]);registered=true;expected_index=0;return true;
}
bool platform_gpu_scanout_acquire(void *pixels){assert(registered&&pixels==scanout[expected_index]);return true;}
bool platform_gpu_scanout_select(void *pixels){assert(registered&&pixels==scanout[expected_index]);memcpy(fb,pixels,sizeof fb);expected_index=(expected_index+1)%3;return true;}
bool platform_gpu_scanout_unregister(void){assert(registered);registered=false;return true;}
#endif
uint32_t *platform_framebuffer(void){return fb;}
void platform_text(int x,int y,const char *s,uint32_t c,int z){(void)x;(void)y;(void)s;(void)c;(void)z;}
double platform_time(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
void covers_init(void){}void covers_shutdown(void){}void covers_request(const Game *g){(void)g;}
const uint32_t *covers_acquire(const Game *g,int *w,int *h,void **handle){(void)g;*w=*h=256;*handle=cover;return cover;}
uint64_t covers_generation(void *handle){(void)handle;return generation;}
void covers_release(void *p){(void)p;}
void covers_status(char *s,size_t n){snprintf(s,n,"Ready");}
static void present(void){
#ifdef NPS64_VULKAN_UI
 assert(nps64_ui_active());
#endif
 assert(nps64_ui_present());
}
static void capture(const char *name){
 char path[256];
#ifdef NPS64_VULKAN_UI
 const char *mode="gpu";
#else
 const char *mode="cpu";
#endif
 snprintf(path,sizeof path,"build/ui-vulkan/%s-%s.ppm",mode,name);FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P6\n1280 720\n255\n");
 for(unsigned i=0;i<SCREEN_W*SCREEN_H;i++){unsigned char rgb[]={fb[i]>>16,fb[i]>>8,fb[i]};fwrite(rgb,1,3,f);}fclose(f);
}
static Game games[7];
static void draw(unsigned selected){library_ui_draw(games,7,selected,0xff48dac1,nps64_tr("Idioma cambiado"),"",false,0);}
int main(void){
 for(unsigned y=0;y<256;y++)for(unsigned x=0;x<256;x++)cover[y*256+x]=0xff000000|((x^y)<<16)|(x<<8)|y;
 for(unsigned i=0;i<7;i++)snprintf(games[i].name,sizeof games[i].name,"Super Mario 64 (USA) %u.n64",i);
 library_ui_init();
 if(getenv("UI_EXPECT_FALLBACK")){
  draw(3);assert(!nps64_ui_active());assert(nps64_ui_present());
  draw(3);assert(!nps64_ui_active());library_ui_shutdown();
  puts("PASS UI: unavailable Vulkan loader safely retains CPU library");return 0;
 }
 library_ui_draw(games,0,0,0xff48dac1,nps64_tr("Bienvenido. Copia tus ROMs en /data/NPS64/games"),"",false,0);present();capture("empty-library");
 draw(3);present();capture("library");
 // A recycled cover address must upload the new generation.
 for(unsigned i=0;i<256*256;i++)cover[i]^=0x00ffff00;generation++;draw(3);present();capture("cover-replaced");
 for(unsigned lang=0;lang<NPS64_LANGUAGE_COUNT;lang++){
  nps64_language_set(lang);const char *labels[]={nps64_tr("Informacion en juego: FPS y detalles"),nps64_tr("Tema: %u / 3"),nps64_tr("Actualizar caratulas"),nps64_language_name(lang),nps64_tr("Volver a biblioteca")};
  library_ui_settings(nps64_tr("Configuracion"),nps64_tr("Valores generales; el aspecto se guarda por juego"),labels,5,3,false,1,0xff48dac1,nps64_tr("Idioma cambiado"));present();
  char name[80];snprintf(name,sizeof name,"language-%u",lang);capture(name);
 }
 nps64_language_set(0);draw(3);Nps64UpdaterInfo info={.state=NPS64_UPDATER_AVAILABLE,.size=40000000};strcpy(info.tag,"v0.76.0");strcpy(info.name,"NPS64.pkg");library_ui_modal(&info,0xff48dac1);present();capture("modal");
 const float seconds[]={0,.5f,1,1.5f,2,2.5f,2.8f};
 for(unsigned i=0;i<sizeof seconds/sizeof *seconds;i++){
  library_ui_launch(seconds[i]/NPS64_LIBRARY_LAUNCH_SECONDS);draw(3);present();char name[80];snprintf(name,sizeof name,"launch-%u",i);capture(name);
 }
 for(unsigned i=0;i<SCREEN_W*SCREEN_H;i++)assert(fb[i]==0xff000000);
 library_ui_launch(-1);
 double times[60];for(unsigned i=0;i<60;i++){double start=platform_time();draw((i/15)%7);present();times[i]=1000*(platform_time()-start);}
 double sum=0,peak=0;for(unsigned i=0;i<60;i++){sum+=times[i];if(times[i]>peak)peak=times[i];}
 printf("UI_BENCH frames=60 mean_ms=%.3f max_ms=%.3f\n",sum/60,peak);
 // Suspend releases the device before ROM boot; CPU menus remain available.
 nps64_ui_suspend();assert(!nps64_ui_begin());draw(3);assert(!nps64_ui_active());
 nps64_ui_resume();draw(3);present();capture("resumed");library_ui_shutdown();
 puts("PASS UI: empty/library, three output buffers, cover replacement, six languages, modal, launch zoom/fade/black, suspend/resume");return 0;
}
