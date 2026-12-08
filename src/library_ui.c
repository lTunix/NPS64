/* Native 720p icon.jpeg-inspired UI, 3D cartridge carousel with reflections, and modals. GPL-2.0-or-later */
#include "library_ui.h"
#include "cartridge3d.h"
#include "console3d.h"
#include "nps64_logo.h"
#include "i18n.h"
#include "ui_font.h"
#include "platform.h"
#include "covers.h"
#include "cover_match.h"
#include "version.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifndef NPS64_ASSET_ROOT
#define NPS64_ASSET_ROOT "/app0"
#endif
#ifndef NPS64_UI_VERSION
#define NPS64_UI_VERSION NPS64_VERSION
#endif
static unsigned char *font;
static float carousel_pos = -1.0f;
static float idle_phase = 0.0f;
static float launch_progress = -1.0f;
static uint32_t *launch_scene;
static bool launch_scene_tried;
void library_ui_launch(float progress){
    launch_progress=progress<0?-1:fminf(1,progress);
    if(progress<0){free(launch_scene);launch_scene=NULL;launch_scene_tried=false;}
    else if(!launch_scene_tried){launch_scene_tried=true;launch_scene=malloc(SCREEN_W*SCREEN_H*sizeof(*launch_scene));}
}
static float launch_ease(float x){x=fmaxf(0,fminf(1,x));return x*x*(3-2*x);}

static void title(const char *name,char out[256]) {
    cover_title(name,out,256);
    const char *prefix="The Legend of Zelda - ";size_t n=strlen(prefix);
    if(!strncmp(out,prefix,n)){char short_title[256];snprintf(short_title,sizeof(short_title),"Zelda: %s",out+n);snprintf(out,256,"%s",short_title);}
}
static void box(int x,int y,int w,int h,uint32_t color){
    if(nps64_ui_active()){nps64_ui_rect(x,y,w,h,color,255,0,0,0);return;}
    uint32_t *p=platform_framebuffer();
    int x0=x<0?0:x, y0=y<0?0:y, x1=x+w>SCREEN_W?SCREEN_W:x+w, y1=y+h>SCREEN_H?SCREEN_H:y+h;
    for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++)p[j*SCREEN_W+i]=color;
}
static void box_alpha(int x,int y,int w,int h,uint32_t color,unsigned alpha){
    if(nps64_ui_active()){nps64_ui_rect(x,y,w,h,color,alpha,0,0,0);return;}
    uint32_t *p=platform_framebuffer();
    int x0=x<0?0:x, y0=y<0?0:y, x1=x+w>SCREEN_W?SCREEN_W:x+w, y1=y+h>SCREEN_H?SCREEN_H:y+h;
    for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++)p[j*SCREEN_W+i]=nps64_c3d_blend(p[j*SCREEN_W+i],color,alpha);
}
static void rounded_box(int x,int y,int w,int h,int r,uint32_t fill,uint32_t border,int bw){
    if(nps64_ui_active()){nps64_ui_rect(x,y,w,h,fill,255,r,border,bw);return;}
    uint32_t *p=platform_framebuffer();
    int x0=x<0?0:x, y0=y<0?0:y, x1=x+w>SCREEN_W?SCREEN_W:x+w, y1=y+h>SCREEN_H?SCREEN_H:y+h;
    float hw=w*0.5f, hh=h*0.5f, cx=x+hw, cy=y+hh, rad=(float)r;
    for(int py=y0;py<y1;py++){
        float dy=fabsf((py+0.5f)-cy)-(hh-rad);
        uint32_t *row=p+py*SCREEN_W;
        for(int px=x0;px<x1;px++){
            float dx=fabsf((px+0.5f)-cx)-(hw-rad);
            float d=hypotf(fmaxf(dx,0.0f),fmaxf(dy,0.0f))+fminf(fmaxf(dx,dy),0.0f)-rad;
            if(d>0.5f)continue;
            uint32_t col=(bw>0&&d>-((float)bw))?border:fill;
            if(d>-0.5f){
                unsigned a=(unsigned)((0.5f-d)*255.0f);
                row[px]=nps64_c3d_blend(row[px],col,a);
            }else row[px]=col;
        }
    }
}
static int text_width(const char *str,unsigned size){
    int w=0;
    for(const char *s=str;*s;){
        unsigned c=nps64_utf8_next(&s);
        w+=font?nps64_font_glyph(font,c,size)[0]:(size>1?16:8);
    }
    return w;
}
static void text(int x,int y,const char *str,unsigned size,uint32_t color,int limit) {
    if(!font){platform_text(x,y,str,color,size>1?2:1);return;}
    uint32_t *p=platform_framebuffer();int start=x;
    for(const char *s=str;*s;){
        unsigned c=nps64_utf8_next(&s);
        const unsigned char *g=nps64_font_glyph(font,c,size);
        int advance=g[0];if(x+advance>start+limit)break;
        if(nps64_ui_active()){nps64_ui_mask(x,y,g+1,48,56,48,255,color);x+=advance;continue;}
        for(int j=0;j<56;j++)for(int i=0;i<48;i++){
            unsigned a=g[1+j*48+i];if(!a||x+i<0||x+i>=SCREEN_W||y+j<0||y+j>=SCREEN_H)continue;
            uint32_t old=p[(y+j)*SCREEN_W+x+i],result=0xff000000;
            for(unsigned sh=0;sh<24;sh+=8)result|=((((color>>sh&255)*a+(old>>sh&255)*(255-a))/255)<<sh);
            p[(y+j)*SCREEN_W+x+i]=result;
        }
        x+=advance;
    }
}
static void text_centered(int cx,int y,const char *str,unsigned size,uint32_t color,int max_w){
    int w=text_width(str,size);
    if(w>max_w)w=max_w;
    text(cx-w/2,y,str,size,color,max_w);
}

/* Original N64 emblem from icon.jpeg, alpha-blended cleanly without square edges. */
static void draw_n64_emblem(int cx,int cy,int dst_size){
    if(nps64_ui_active()){nps64_ui_image(cx-dst_size/2,cy-dst_size/2,dst_size,dst_size,nps64_logo_argb,NPS64_LOGO_W,NPS64_LOGO_H,false);return;}
    uint32_t *fb=platform_framebuffer();
    int x0=cx-dst_size/2, y0=cy-dst_size/2;
    for(int j=0;j<dst_size;j++){
        int py=y0+j; if(py<0||py>=SCREEN_H)continue;
        int sy=(j*NPS64_LOGO_H)/dst_size;
        uint32_t *row=fb+py*SCREEN_W;
        for(int i=0;i<dst_size;i++){
            int px=x0+i; if(px<0||px>=SCREEN_W)continue;
            int sx=(i*NPS64_LOGO_W)/dst_size;
            uint32_t c=nps64_logo_argb[sy*NPS64_LOGO_W+sx];
            unsigned a=(c>>24)&255u;
            if(a>2u)row[px]=nps64_c3d_blend(row[px],c,a);
        }
    }
}

/* Small vector glyphs, sampled at 4x4 for smooth contours at 720p. */
typedef enum {KEY_CROSS,KEY_CIRCLE,KEY_SQUARE,KEY_TRIANGLE,KEY_LEFT,KEY_RIGHT,KEY_L1,KEY_R1,KEY_L2,KEY_R2,KEY_L3,KEY_R3,KEY_OPTIONS} ButtonIcon;
static float segment_distance(float x,float y,float ax,float ay,float bx,float by) {
    float dx=bx-ax,dy=by-ay,t=((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy);
    if(t<0)t=0;if(t>1)t=1;
    return hypotf(x-ax-t*dx,y-ay-t*dy);
}
static int button_icon(int x,int y,ButtonIcon key,uint32_t color) {
    bool shoulder=key>=KEY_L1;int width=key==KEY_OPTIONS?96:shoulder?40:26,height=26;
    if(key==KEY_CROSS)color=0xff80c8ff;
    if(key==KEY_CIRCLE)color=0xffff8d8d;
    if(key==KEY_SQUARE)color=0xffe6a0d4;
    if(key==KEY_TRIANGLE)color=0xff6ee7b7;
    static unsigned char masks[KEY_OPTIONS+1][104*26];static bool ready[KEY_OPTIONS+1];
    uint32_t *fb=platform_framebuffer();
    for(int py=0;py<height;py++)for(int px=0;px<width;px++) {
        unsigned coverage=masks[key][py*104+px];
        if(!ready[key]){coverage=0;
        for(unsigned sy=0;sy<4;sy++)for(unsigned sx=0;sx<4;sx++) {
            float u=px+(sx+.5f)/4,v=py+(sy+.5f)/4,d;
            if(shoulder) {
                float qx=fabsf(u-width*.5f)-(width*.5f-6),qy=fabsf(v-13)-7;
                d=fabsf(hypotf(fmaxf(qx,0),fmaxf(qy,0))+fminf(fmaxf(qx,qy),0)-4);
            } else if(key==KEY_CIRCLE)d=fabsf(hypotf(u-13,v-13)-9);
            else if(key==KEY_SQUARE)d=fabsf(fmaxf(fabsf(u-13),fabsf(v-13))-8);
            else if(key==KEY_TRIANGLE)d=fminf(segment_distance(u,v,13,5,5,20),fminf(segment_distance(u,v,5,20,21,20),segment_distance(u,v,21,20,13,5)));
            else if(key==KEY_CROSS)d=fminf(segment_distance(u,v,6,6,20,20),segment_distance(u,v,6,20,20,6));
            else {
                float tip=key==KEY_LEFT?5:21,tail=26-tip;
                d=fminf(segment_distance(u,v,tip,13,tail,13),fminf(segment_distance(u,v,tip,13,13,5),segment_distance(u,v,tip,13,13,21)));
            }
            if(d<1.1f)coverage++;
        }
        masks[key][py*104+px]=(unsigned char)coverage;
        }
        if(nps64_ui_active())continue;
        if(!coverage||x+px<0||x+px>=SCREEN_W||y+py<0||y+py>=SCREEN_H)continue;
        uint32_t *pixel=&fb[(y+py)*SCREEN_W+x+px],old=*pixel,result=0xff000000;
        for(unsigned shift=0;shift<24;shift+=8)result|=(((color>>shift&255)*coverage+(old>>shift&255)*(16-coverage))/16)<<shift;
        *pixel=result;
    }
    ready[key]=true;
    if(nps64_ui_active())nps64_ui_mask(x,y,masks[key],width,height,104,16,color);
    if(shoulder) {
        static const char *names[]={"L1","R1","L2","R2","L3","R3","OPTIONS"};
        text(x+10,y+1,names[key-KEY_L1],0,color,key==KEY_OPTIONS?80:30);
    }
    return width;
}
static int hint(int x,int y,ButtonIcon key,const char *label,uint32_t color) {
    x+=button_icon(x,y,key,color)+8;text(x,y+1,label,0,color,1200-x);
    return x+text_width(label,0)+24;
}

static void draw_obsidian_stage(uint32_t accent,int floor_y){
    if(nps64_ui_active()){nps64_ui_stage(accent,floor_y);box(0,0,SCREEN_W,3,accent);box_alpha(0,floor_y,SCREEN_W,1,0xff475569,110);return;}
    uint32_t *fb=platform_framebuffer();
    for(int y=0;y<SCREEN_H;y++){
        uint32_t row_col;
        if(y<floor_y){
            float t=(float)y/(float)floor_y;
            unsigned r=(unsigned)(18+t*6), g=(unsigned)(21+t*6), b=(unsigned)(25+t*8);
            row_col=0xff000000u|(r<<16)|(g<<8)|b;
        }else{
            float t=(float)(y-floor_y)/(float)(SCREEN_H-floor_y);
            unsigned r=(unsigned)(14-t*4), g=(unsigned)(17-t*5), b=(unsigned)(21-t*6);
            row_col=0xff000000u|(r<<16)|(g<<8)|b;
        }
        uint32_t *row=fb+y*SCREEN_W;
        for(int x=0;x<SCREEN_W;x++)row[x]=row_col;
    }
    /* Subtle radial ambient glow behind hero cartridge (inspired by icon.jpeg) */
    int gcx=SCREEN_W/2, gcy=265;
    for(int y=110;y<floor_y;y++){
        int dy=y-gcy;
        uint32_t *row=fb+y*SCREEN_W;
        for(int x=360;x<920;x++){
            int dx=x-gcx;
            int d2=dx*dx+dy*dy*2;
            if(d2<280*280){
                unsigned a=(unsigned)((1.0f-(float)d2/(280.0f*280.0f))*34.0f);
                row[x]=nps64_c3d_blend(row[x],accent,a);
            }
        }
    }
    box(0,0,SCREEN_W,3,accent);
    box_alpha(0,floor_y,SCREEN_W,1,0xff475569,110);
}

void library_ui_init(void){
    font=nps64_font_load(NPS64_ASSET_ROOT "/ui-font.bin");
    covers_init();
}

static void library_sidebar(bool settings,bool focus,unsigned selected,uint32_t accent) {
    draw_n64_emblem(44,54,44);
    text(74,28,"NPS64",2,0xfff3f6fb,115);text(75,64,"by lTunix",0,0xff94a5bf,115);
    const char *labels[]={nps64_tr("Biblioteca"),nps64_tr("Configuracion")};
    for(unsigned i=0;i<2;i++) {
        int y=159+(int)i*58;bool active=focus?selected==i:settings==(i==1);
        if(active){rounded_box(16,y,162,46,8,focus?0xff243447:0xff1b2634,accent,1);box(16,y+6,3,34,accent);}
        text(32,y+8,labels[i],0,active?0xffffffff:0xff94a5bf,145);
    }
    text(31,297,"NINTENDO 64",0,0xff94a5bf,150);
    char version[64];snprintf(version,sizeof version,nps64_tr("Version %s"),NPS64_UI_VERSION);
    text(31,642,version,0,0xff94a5bf,155);
}

void library_ui_settings(const char *heading,const char *subtitle,const char *const *labels,unsigned count,unsigned selected,bool focus,unsigned side,uint32_t accent,const char *message) {
    nps64_ui_begin();
    box(0,0,SCREEN_W,SCREEN_H,0xff121519);box(0,0,SCREEN_W,3,accent);box(0,0,190,SCREEN_H,0xff161b22);
    library_sidebar(true,focus,side,accent);
    text(232,33,heading,2,0xfff3f6fb,1000);text(234,88,subtitle,0,0xff94a5bf,985);
    for(unsigned i=0;i<count;i++) {
        int y=155+(int)i*(count>10?35:count>8?42:48);bool active=!focus && i==selected;
        rounded_box(232,y,1004,count>10?31:count>8?38:42,8,active?0xff1f2b3a:0xff161c24,active?accent:0xff232b36,1);
        if(active)box(232,y+5,3,count>8?28:32,accent);
        text(250,y+5,labels[i],1,active?0xffffffff:0xffd4deeb,960);
    }
    int hx=hint(234,574,KEY_CROSS,nps64_tr("Cambiar / abrir"),0xff94a5bf);
    hx+=button_icon(hx,574,KEY_LEFT,0xff94a5bf)+4;
    hx=hint(hx,574,KEY_RIGHT,nps64_tr("Ajustar"),0xff94a5bf);
    hint(hx,574,KEY_CIRCLE,nps64_tr("Volver"),0xff94a5bf);
    box(190,646,1090,74,0xff161b22);text(232,656,message,0,accent,990);
    text(232,686,nps64_tr("La biblioteca siempre ocupa 16:9; el formato del juego se guarda por separado."),0,0xff94a5bf,990);
}

static void library_header(size_t count,uint32_t accent,const char *updates){
    /* Minimalist icon.jpeg-inspired header */
    draw_n64_emblem(66,48,54);
    text(104,22,"NPS64",2,0xfff3f6fb,160);
    text(106,56,"by lTunix",0,0xff8b99ad,140);

    char pill[96];
    snprintf(pill,sizeof(pill),"v%s  |  %zu %s",NPS64_UI_VERSION,count,nps64_tr("juegos"));
    int pill_w=text_width(pill,0)+36; if(pill_w<220)pill_w=220;
    int pill_x=1240-pill_w;
    rounded_box(pill_x,26,pill_w,36,10,0xff181e27,0xff2b3646,1);
    text_centered(pill_x+pill_w/2,31,pill,0,0xffcbd5e1,pill_w-20);

    if(updates&&*updates){
        int uw=text_width(updates,0)+36; if(uw<240)uw=240;
        int ux=pill_x-uw-14;
        rounded_box(ux,26,uw,36,10,0xff1c2636,accent,1);
        text_centered(ux+uw/2,31,updates,0,accent,uw-20);
    }

}

/* Zoom the scene with nearest sampling to preserve its pixel art material.
 * Clamp the moving viewport to the scene so no empty borders are introduced. */
static void library_launch_finish(float seconds,float ui_fade){
    if(nps64_ui_active()){
        float camera=launch_ease((seconds-NPS64_LIBRARY_ZOOM_START)/1.55f),zoom=1+1.30f*camera;
        float half_w=SCREEN_W*.5f/zoom,half_h=SCREEN_H*.5f/zoom;
        float cx=SCREEN_W*.5f+(NPS64_CONSOLE_X-SCREEN_W*.5f)*camera;
        float cy=SCREEN_H*.5f+(NPS64_CONSOLE_Y-20-SCREEN_H*.5f)*camera;
        cx=fmaxf(half_w,fminf(SCREEN_W-half_w,cx));cy=fmaxf(half_h,fminf(SCREEN_H-half_h,cy));
        nps64_ui_finish(ui_fade,cx,cy,zoom,launch_ease((seconds-NPS64_LIBRARY_FADE_START)/.75f));return;
    }
    uint32_t *fb=platform_framebuffer();
    if(launch_scene&&ui_fade>0){
        unsigned alpha=(unsigned)(ui_fade*255);
        for(unsigned i=0;i<SCREEN_W*SCREEN_H;i++)fb[i]=nps64_c3d_blend(fb[i],launch_scene[i],alpha);
    }
    float camera=launch_ease((seconds-NPS64_LIBRARY_ZOOM_START)/1.55f);
    if(launch_scene&&camera>0){
        memcpy(launch_scene,fb,SCREEN_W*SCREEN_H*sizeof(*fb));
        float zoom=1+1.30f*camera,half_w=SCREEN_W*.5f/zoom,half_h=SCREEN_H*.5f/zoom;
        float cx=SCREEN_W*.5f+(NPS64_CONSOLE_X-SCREEN_W*.5f)*camera;
        float cy=SCREEN_H*.5f+(NPS64_CONSOLE_Y-20-SCREEN_H*.5f)*camera;
        cx=fmaxf(half_w,fminf(SCREEN_W-half_w,cx));cy=fmaxf(half_h,fminf(SCREEN_H-half_h,cy));
        int columns[SCREEN_W];
        for(int x=0;x<SCREEN_W;x++)columns[x]=(int)fmaxf(0,fminf(SCREEN_W-1,cx+(x+.5f-SCREEN_W*.5f)/zoom));
        for(int y=0;y<SCREEN_H;y++){
            int sy=(int)fmaxf(0,fminf(SCREEN_H-1,cy+(y+.5f-SCREEN_H*.5f)/zoom));
            const uint32_t *row=launch_scene+sy*SCREEN_W;uint32_t *dst=fb+y*SCREEN_W;
            for(int x=0;x<SCREEN_W;x++)dst[x]=row[columns[x]];
        }
    }
    float fade=launch_ease((seconds-NPS64_LIBRARY_FADE_START)/.75f);
    if(fade>0)box_alpha(0,0,SCREEN_W,SCREEN_H,0xff000000,(unsigned)(255*fade));
}

void library_ui_draw(const Game *games,size_t count,size_t selected,uint32_t accent,const char *message,const char *updates,bool sidebar_focus,unsigned sidebar_selected) {
    nps64_ui_begin();
    (void)sidebar_focus;(void)sidebar_selected;
    const int floor_y=424;
    float seconds=launch_progress<0?-1:(float)(launch_progress*NPS64_LIBRARY_LAUNCH_SECONDS);
    float ui_fade=count?launch_ease((seconds-NPS64_LIBRARY_INSERT_END)/.45f):0;
    draw_obsidian_stage(accent,floor_y);

    nps64_console_draw(platform_framebuffer(),false);


    if(count){
        if(carousel_pos<0.0f||fabsf(carousel_pos-(float)selected)>8.0f)carousel_pos=(float)selected;
        else if(launch_progress<0)carousel_pos+=((float)selected-carousel_pos)*0.24f;
        idle_phase+=0.045f;

        /* A physical stack of flat cartridges; the active one pulls forward.
         * Seven neighbors fit within the existing eight-image cover cache. */
        int center_idx=(int)selected;
        for(int off=-3;off<=3;off++){
            int idx=center_idx+off;if(idx>=0&&(size_t)idx<count)covers_request(&games[idx]);
        }
        for(int pass=0;pass<2;pass++)for(int lifted=0;lifted<2;lifted++){
            bool mirror=pass==0;
            for(int off=3;off>=-3;off--){
                int idx=center_idx+off;if(idx<0||(size_t)idx>=count)continue;
                if(launch_progress>=0&&(size_t)idx==selected)continue;
                float rel=(float)idx-carousel_pos;
                float pull=fmaxf(0,1-fabsf(rel));pull=pull*pull*(3-2*pull);
                if((pull>.02f)!=(lifted!=0))continue;
                float cx=255+rel*5+pull*310;
                float cy=300+fmaxf(-3,fminf(3,rel))*23-pull*8;
                float scale=162+pull*57;
                float yaw=-.22f+pull*.06f;
                float pitch=1.06f-pull*.88f;
                float opacity=(mirror?.20f:1)*(1-launch_ease(seconds/NPS64_LIBRARY_INSERT_END));
                if(opacity<=0)continue;
                int cw=0,ch=0;void *handle=NULL;
                const uint32_t *cover=covers_acquire(&games[idx],&cw,&ch,&handle);
#ifdef NPS64_VULKAN_UI
                nps64_ui_cover_generation(covers_generation(handle));
#endif
                nps64_c3d_draw_cartridge(platform_framebuffer(),cx,cy,scale,yaw,pitch,
                    nps64_c3d_shell_color(games[idx].name),accent,cover,cw,ch,mirror,(float)floor_y,opacity);
                nps64_ui_cover_generation(0);covers_release(handle);
            }
        }

        if(launch_progress>=0){
            float move=launch_ease(seconds/.75f);
            float insert=launch_ease((seconds-.75f)/.50f);
            /* Move above the physical slot, rotate upright, then seat it. */
            float rel=(float)selected-carousel_pos;
            float pull=launch_ease(1-fabsf(rel));
            float x0=255+rel*5+pull*310,y0=300+fmaxf(-3,fminf(3,rel))*23-pull*8,s0=162+pull*57;
            float cx=x0+(NPS64_CONSOLE_X-x0)*move;
            float cy=y0+(NPS64_CONSOLE_Y-122-y0)*move+54*insert;
            float scale=s0+(100-s0)*move;
            int cw=0,ch=0;void *handle=NULL;
            const uint32_t *cover=covers_acquire(&games[selected],&cw,&ch,&handle);
#ifdef NPS64_VULKAN_UI
            nps64_ui_cover_generation(covers_generation(handle));
#endif
            nps64_c3d_draw_cartridge(platform_framebuffer(),cx,cy,scale,(-.22f+pull*.06f)+(NPS64_CONSOLE_YAW-(-.22f+pull*.06f))*move,(1.06f-pull*.88f)+(NPS64_CONSOLE_PITCH-(1.06f-pull*.88f))*move,
                nps64_c3d_shell_color(games[selected].name),accent,cover,cw,ch,false,(float)floor_y,1);
            nps64_ui_cover_generation(0);covers_release(handle);
            if(insert>0)nps64_console_draw(platform_framebuffer(),true);
        }

        if(ui_fade>=1){library_launch_finish(seconds,0);return;}
        if(nps64_ui_active())nps64_ui_snapshot();
        else if(launch_scene&&ui_fade>0)memcpy(launch_scene,platform_framebuffer(),SCREEN_W*SCREEN_H*sizeof(*launch_scene));
        library_header(count,accent,updates);

        /* Active game title + metadata */
        char gtitle[256];title(games[selected].name,gtitle);
        text_centered(640,468,gtitle,strlen(gtitle)>28?1:2,0xfff8fafc,980);
        const char *rname=games[selected].name;
        const char *region=strstr(rname,"(USA)")||strstr(rname,"(U)")?"USA":strstr(rname,"(Japan)")||strstr(rname,"(J)")?nps64_tr("Japon"):strstr(rname,"(Europe)")||strstr(rname,"(E)")?nps64_tr("Europa"):nps64_tr("Otra region");
        char meta[128];snprintf(meta,sizeof(meta),"Nintendo 64   |   %s   |   %zu / %zu",region,selected+1,count);
        text_centered(640,516,meta,0,0xff94a3b8,600);

        /* 3 rounded color-bordered action cards directly inspired by icon.jpeg (sized from the localized text width) */
        const uint32_t card_colors[3]={0xff3b82f6,0xff22c55e,0xff64748b};
        const ButtonIcon card_icons[3]={KEY_CROSS,KEY_R2,KEY_L2};
        const char *card_labels[3]={nps64_tr("Jugar ahora"),nps64_tr("Ajustes del juego"),nps64_tr("Configuracion")};
        int card_w[3], total_w=0;
        const int gap=22;
        for(int i=0;i<3;i++){
            int icon_w=card_icons[i]>=KEY_L1?40:26;
            int w=20+icon_w+14+text_width(card_labels[i],0)+24;
            if(w<220)w=220;
            card_w[i]=w;
            total_w+=w;
        }
        total_w+=gap*2;
        int cx_card=(SCREEN_W-total_w)/2;
        for(int i=0;i<3;i++){
            int icon_w=card_icons[i]>=KEY_L1?40:26;
            rounded_box(cx_card,554,card_w[i],72,14,0xff171c23,card_colors[i],2);
            button_icon(cx_card+20,577,card_icons[i],card_colors[i]);
            text(cx_card+20+icon_w+14,578,card_labels[i],0,0xfff1f5f9,card_w[i]-icon_w-44);
            cx_card+=card_w[i]+gap;
        }
    }else{
        library_header(count,accent,updates);
        text_centered(640,220,nps64_tr("Tu proxima aventura empieza aqui"),2,0xfff3f6fb,980);
        text_centered(640,275,nps64_tr("Copia tus juegos en /data/NPS64/games"),1,0xff94a5bf,900);
        text_centered(640,316,nps64_tr("Formatos .n64, .z64 y .v64"),1,accent,900);
    }

    /* Bottom status & hints bar */
    box(0,646,SCREEN_W,74,0xff14181f);
    int hx=hint(44,653,KEY_LEFT,nps64_tr("Navegar"),0xffcbd5e1);
    hx=hint(hx,653,KEY_SQUARE,nps64_tr("Buscar ROMs"),0xffcbd5e1);
    hx=hint(hx,653,KEY_L1,"L1",0xffcbd5e1);
    hx=hint(hx,653,KEY_R1,nps64_tr("Pagina"),0xffcbd5e1);
    hint(hx,653,KEY_OPTIONS,nps64_tr("Salir"),0xffcbd5e1);
    char cov[96];covers_status(cov,sizeof(cov));
    text(44,683,message&&*message?message:cov,0,accent,1180);
    if(launch_progress>=0)library_launch_finish(seconds,ui_fade);
}

void library_ui_modal(const Nps64UpdaterInfo *info,uint32_t accent){
    if(!info)return;
    box_alpha(0,0,SCREEN_W,SCREEN_H,0xff040609,192);
    int mw=590, mh=276, mx=(SCREEN_W-mw)/2, my=(SCREEN_H-mh)/2;
    rounded_box(mx,my,mw,mh,14,0xff171d26,0xff334155,2);
    box(mx+16,my,mw-32,3,accent);

    if(info->state==NPS64_UPDATER_AVAILABLE){
        text(mx+32,my+24,nps64_tr("Actualizacion disponible"),2,0xfff8fafc,mw-64);
        char line[180];
        snprintf(line,sizeof(line),"%s %s   ->   %s %s",nps64_tr("Version actual:"),NPS64_UI_VERSION,nps64_tr("Nueva version:"),info->tag);
        text(mx+32,my+84,line,0,accent,mw-64);
        double mb=(double)info->size/(1024.0*1024.0);
        snprintf(line,sizeof(line),"%s %s (%.1f MB)",nps64_tr("Paquete:"),info->name,mb);
        text(mx+32,my+118,line,0,0xffcbd5e1,mw-64);
        text(mx+32,my+154,nps64_tr("Quieres descargar la actualizacion ahora?"),0,0xff94a3b8,mw-64);

        rounded_box(mx+32,my+204,220,46,10,0xff1e3a5f,0xff3b82f6,2);
        button_icon(mx+50,my+214,KEY_CROSS,0xffffffff);
        text(mx+88,my+214,nps64_tr("Descargar"),0,0xffffffff,150);

        rounded_box(mx+272,my+204,200,46,10,0xff1e242e,0xff64748b,2);
        button_icon(mx+290,my+214,KEY_CIRCLE,0xffffffff);
        text(mx+328,my+214,nps64_tr("Mas tarde"),0,0xffe2e8f0,130);
    }else if(info->state==NPS64_UPDATER_DOWNLOADING){
        text(mx+32,my+24,nps64_tr("Descargando actualizacion..."),2,0xfff8fafc,mw-64);
        text(mx+32,my+82,info->status,0,0xffcbd5e1,mw-64);
        rounded_box(mx+32,my+126,mw-64,24,8,0xff0f141b,0xff2b3646,1);
        int fill_w=(int)((mw-68)*(info->percent>100?100:info->percent)/100);
        if(fill_w>8)rounded_box(mx+34,my+128,fill_w,20,6,accent,accent,0);
        char pct[64];
        snprintf(pct,sizeof(pct),"%u%%  (%.1f / %.1f MB)",info->percent,(double)info->received/(1024.0*1024.0),(double)info->size/(1024.0*1024.0));
        text(mx+32,my+162,pct,0,0xff94a3b8,mw-64);

        rounded_box(mx+32,my+204,210,46,10,0xff2b1e24,0xffef4444,2);
        button_icon(mx+50,my+214,KEY_CIRCLE,0xffffffff);
        text(mx+88,my+214,nps64_tr("Cancelar"),0,0xffffffff,140);
    }else if(info->state==NPS64_UPDATER_READY){
        text(mx+32,my+24,nps64_tr("Actualizacion lista"),2,0xff4ade80,mw-64);
        text(mx+32,my+96,info->status,0,0xffe2e8f0,mw-64);
        rounded_box(mx+32,my+204,210,46,10,0xff1a3326,0xff22c55e,2);
        button_icon(mx+50,my+214,KEY_CROSS,0xffffffff);
        text(mx+88,my+214,nps64_tr("Aceptar"),0,0xffffffff,140);
    }else{
        text(mx+32,my+24,nps64_tr("No se pudo actualizar"),2,0xfff87171,mw-64);
        text(mx+32,my+96,info->status,0,0xffe2e8f0,mw-64);
        rounded_box(mx+32,my+204,210,46,10,0xff1e3a5f,0xff3b82f6,2);
        button_icon(mx+50,my+214,KEY_CROSS,0xffffffff);
        text(mx+88,my+214,nps64_tr("Reintentar"),0,0xffffffff,140);
        rounded_box(mx+262,my+204,190,46,10,0xff1e242e,0xff64748b,2);
        button_icon(mx+280,my+214,KEY_CIRCLE,0xffffffff);
        text(mx+318,my+214,nps64_tr("Cerrar"),0,0xffe2e8f0,120);
    }
}

void library_ui_shutdown(void){nps64_ui_close();library_ui_launch(-1);nps64_console_clear();covers_shutdown();free(font);font=NULL;}

void library_ui_pause(const char *const *labels,unsigned count,unsigned selected,unsigned slot,uint32_t accent,const char *message,const char *updates) {
    rounded_box(282,80,716,568,12,0xff121519,0xff2b3646,2);
    box(298,80,684,3,accent);
    text(326,103,nps64_tr("Pausa"),2,0xfff3f6fb,620);
    for(unsigned i=0;i<count;i++){
        int step=count>11?31:count>10?33:count>7?36:46;
        int box_h=count>11?28:count>10?30:count>7?33:42;
        int y=142+(int)i*step;
        int text_y=y+(box_h-22)/2;
        if(i==selected){rounded_box(318,y,644,box_h,8,0xff1f2b3a,accent,1);box(318,y+4,3,box_h-8,accent);}
        text(336,text_y,labels[i],1,i==selected?0xffffffff:0xffcbd7e7,610);
    }
    char line[128];snprintf(line,sizeof(line),nps64_tr("Ranura %u / 7"),slot);text(326,533,line,0,0xff94a5bf,150);
    button_icon(496,530,KEY_LEFT,0xff94a5bf);hint(530,530,KEY_RIGHT,nps64_tr("Cambiar ranura"),0xff94a5bf);
    int hx=hint(326,605,KEY_CROSS,nps64_tr("Elegir"),0xff94a5bf);hint(hx,605,KEY_CIRCLE,nps64_tr("Continuar"),0xff94a5bf);
    text(326,574,message,0,0xff94a5bf,630);if(updates&&*updates)text(326,552,updates,0,accent,630);
}

void library_ui_cheats(const char *game,const char *const *rows,unsigned count,unsigned selected,unsigned first,unsigned total,uint32_t accent,const char *message){
    nps64_ui_begin();
    library_ui_settings(nps64_tr("Trucos"),game,rows,count,selected,false,1,accent,message);
    char page[64];snprintf(page,sizeof page,"%u-%u / %u",total?first+1:0,total?first+count:0,total);text(1040,91,page,0,0xff94a5bf,190);
    box(190,570,1090,72,0xff121519);
    int x=hint(234,578,KEY_CROSS,nps64_tr("Activar / desactivar"),0xff94a5bf);
    x=hint(x,578,KEY_SQUARE,nps64_tr("Desactivar todos"),0xff94a5bf);hint(x,578,KEY_CIRCLE,nps64_tr("Volver"),0xff94a5bf);
    hint(234,610,KEY_L1,nps64_tr("Pagina anterior"),0xff94a5bf);hint(505,610,KEY_R1,nps64_tr("Pagina siguiente"),0xff94a5bf);
    box(190,680,1090,40,0xff161b22);text(232,686,nps64_tr("R2 en juego: boton GameShark. Algunos cambios requieren reiniciar el juego."),0,0xff94a5bf,990);
}
