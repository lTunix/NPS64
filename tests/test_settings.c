#define _POSIX_C_SOURCE 200809L
#include "settings.h"
#include "i18n.h"
#include "storage.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static void write_cfg(const char *p,const char *s){assert(file_write_atomic(p,s,strlen(s)));}
int main(void){
 char root[]="/tmp/nps-settings-XXXXXX";assert(mkdtemp(root));char path[1024],dir[1024],gamepath[1024];
 snprintf(path,sizeof path,"%s/global.cfg",root);snprintf(dir,sizeof dir,"%s/games",root);
 const char *a="rom-0000000000000001",*b="rom-0000000000000002";
 Nps64AppSettings app,loaded;assert(!nps64_settings_load(path,&app));assert(app.language==0&&app.hud_mode==2&&!app.defaults.aspect&&app.defaults.filtered_vi);
 const char *legacy[]={"NPS64CFG1 2 1 7\n","NPS64CFG2 2 1 7 0\n","NPS64CFG3 2 1 7 0 2\n"};
 for(unsigned i=0;i<3;i++){write_cfg(path,legacy[i]);assert(nps64_settings_load(path,&app));assert(app.theme==2&&app.defaults.slot==7&&!app.defaults.aspect);}
 app.hud_mode=0;assert(nps64_settings_save(path,&app));assert(nps64_settings_load(path,&loaded));assert(loaded.hud_mode==0&&loaded.defaults.controller_pak==2);
 Nps64GameSettings ga,gb;assert(!nps64_game_settings_load(dir,a,&app.defaults,&ga));ga.aspect=true;ga.filtered_vi=true;ga.slot=3;ga.controller_pak=1;ga.resolution=0;
 assert(nps64_game_settings_save(dir,a,&ga));assert(!nps64_game_settings_load(dir,b,&app.defaults,&gb));assert(!gb.aspect&&gb.slot==7);
 assert(nps64_game_settings_save(dir,b,&gb));assert(nps64_game_settings_load(dir,a,&app.defaults,&ga));assert(ga.aspect&&ga.filtered_vi&&ga.slot==3&&ga.controller_pak==1&&ga.resolution==0);
 ga.aspect=NPS64_ASPECT_EXPERIMENTAL;assert(nps64_game_settings_save(dir,a,&ga));assert(nps64_game_settings_load(dir,a,&app.defaults,&ga)&&ga.aspect==NPS64_ASPECT_EXPERIMENTAL);
 ga.aspect=NPS64_ASPECT_COUNT;assert(!nps64_game_settings_save(dir,a,&ga));ga.aspect=NPS64_ASPECT_STRETCHED;
 assert(!nps64_game_settings_save(dir,"../global",&ga));assert(!nps64_game_settings_reset(dir,"../global"));
 assert(nps64_game_settings_reset(dir,a));assert(!nps64_game_settings_load(dir,a,&app.defaults,&ga));assert(!ga.aspect);assert(nps64_game_settings_load(dir,b,&app.defaults,&gb));
 const char *bad[]={"NPS64CFG4 0 3 0 1 0","NPS64CFG4 0 1 8 1 0","NPS64CFG4 0 1 0 2 0","NPS64CFG4 0 1 0 1 3","NPS64CFG4 0 1","NPS64CFG4 0 1 0 1 0 garbage","NPS64CFG4 -1 1 0 1 0"};
 for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){write_cfg(path,bad[i]);assert(!nps64_settings_load(path,&loaded));assert(loaded.hud_mode==2);}
 char huge[300];memset(huge,' ',sizeof huge);memcpy(huge,"NPS64CFG4 0 1 0 1 0",19);assert(file_write_atomic(path,huge,sizeof huge));assert(!nps64_settings_load(path,&loaded));
 const char nul[]="NPS64CFG4 0 1 0 1 0\0ignored";assert(file_write_atomic(path,nul,sizeof nul));assert(!nps64_settings_load(path,&loaded));
 snprintf(gamepath,sizeof gamepath,"%s/%s.cfg",dir,b);write_cfg(gamepath,"NPS64GAME1 2 1 0 0");assert(!nps64_game_settings_load(dir,b,&app.defaults,&gb));assert(!gb.aspect&&gb.slot==7);
 write_cfg(gamepath,"NPS64GAME1 0 1 2 1");assert(nps64_game_settings_load(dir,b,&app.defaults,&gb));assert(gb.resolution==app.defaults.resolution);
 const char *bad_res[]={"NPS64GAME2 0 1 2 1 2","NPS64GAME2 0 1 2 1 -1","NPS64GAME2 0 1 2 1","NPS64GAME2 0 1 2 1 0 trailing"};
 for(unsigned i=0;i<sizeof bad_res/sizeof *bad_res;i++){write_cfg(gamepath,bad_res[i]);assert(!nps64_game_settings_load(dir,b,&app.defaults,&gb));}
 app.defaults.resolution=0;assert(nps64_settings_save(path,&app));assert(nps64_settings_load(path,&loaded)&&loaded.defaults.resolution==0);
 write_cfg(path,"NPS64CFG5 0 2 0 1 0 2");assert(!nps64_settings_load(path,&loaded));
 write_cfg(path,"NPS64CFG5 2 1 7 0 2 0");assert(nps64_settings_load(path,&loaded)&&loaded.language==0&&loaded.theme==2&&loaded.defaults.resolution==0);
 app.language=1;assert(nps64_settings_save(path,&app));assert(nps64_settings_load(path,&loaded)&&loaded.language==1);
 for(unsigned lang=0;lang<NPS64_LANGUAGE_COUNT;lang++){app.language=lang;assert(nps64_settings_save(path,&app));assert(nps64_settings_load(path,&loaded)&&loaded.language==lang);}
 app.language=NPS64_LANGUAGE_COUNT;assert(!nps64_settings_save(path,&app));
 const char *bad_lang[]={"NPS64CFG6 0 2 0 1 0 1 6","NPS64CFG6 0 2 0 1 0 1 -1","NPS64CFG6 0 2 0 1 0 1","NPS64CFG6 0 2 0 1 0 1 1 trailing"};
 for(unsigned i=0;i<sizeof bad_lang/sizeof *bad_lang;i++){write_cfg(path,bad_lang[i]);assert(!nps64_settings_load(path,&loaded)&&loaded.language==0);}
 const char *game_versions[]={"NPS64GAME1 1 1 3 1\n","NPS64GAME2 1 1 3 1 0\n","NPS64GAME3 2 1 3 1 0\n"};
 for(unsigned i=0;i<3;i++){write_cfg(gamepath,game_versions[i]);assert(nps64_game_settings_load(dir,b,&app.defaults,&gb));assert(gb.aspect==(i==2?NPS64_ASPECT_EXPERIMENTAL:NPS64_ASPECT_STRETCHED));}
 const char *bad_aspect[]={"NPS64GAME1 2 1 0 0","NPS64GAME2 2 1 0 0 1","NPS64GAME3 3 1 0 0 1","NPS64GAME3 -1 1 0 0 1","NPS64GAME3 2 1 0 0 1 trailing"};
 for(unsigned i=0;i<sizeof bad_aspect/sizeof *bad_aspect;i++){write_cfg(gamepath,bad_aspect[i]);assert(!nps64_game_settings_load(dir,b,&app.defaults,&gb)&&gb.aspect==NPS64_ASPECT_NATIVE);}
 app.language=0;app.draw_distance=1;assert(nps64_settings_save(path,&app));assert(nps64_settings_load(path,&loaded)&&loaded.draw_distance==1);
 app.draw_distance=2;assert(!nps64_settings_save(path,&app));
 write_cfg(path,"NPS64CFG6 1 2 3 1 0 1 3");assert(nps64_settings_load(path,&loaded)&&loaded.language==3&&loaded.draw_distance==0);
 const char *bad_distance[]={"NPS64CFG7 0 2 0 1 0 1 0 2","NPS64CFG7 0 2 0 1 0 1 0","NPS64CFG7 0 2 0 1 0 1 0 1 garbage"};
 for(unsigned i=0;i<3;i++){write_cfg(path,bad_distance[i]);assert(!nps64_settings_load(path,&loaded)&&loaded.draw_distance==0);}
 unlink(gamepath);rmdir(dir);unlink(path);rmdir(root);puts("PASS settings: migration, HUD, per-ROM isolation, reset and malformed input");return 0;
}
