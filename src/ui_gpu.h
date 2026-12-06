/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Library-only Vulkan rasterizer; the game renderer keeps its own lifetime. */
#ifndef NPS64_UI_GPU_H
#define NPS64_UI_GPU_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {float sx,sy,inv_z,u,v;} Nps64UiVertex;
#ifdef NPS64_VULKAN_UI
bool nps64_ui_begin(void);
bool nps64_ui_active(void);
bool nps64_ui_present(void);
void nps64_ui_suspend(void);
void nps64_ui_resume(void);
void nps64_ui_close(void);
void nps64_ui_rect(float,float,float,float,uint32_t,unsigned,float,uint32_t,float);
void nps64_ui_image(float,float,float,float,const uint32_t*,int,int,bool);
void nps64_ui_mask(int,int,const unsigned char*,int,int,int,unsigned,uint32_t);
void nps64_ui_stage(uint32_t,int);
void nps64_ui_quad(const void*,uint32_t,float,const uint32_t*,int,int,bool,float,float,float);
void nps64_ui_polygon(const void*,int,uint32_t,bool,float,float);
void nps64_ui_snapshot(void);
void nps64_ui_finish(float,float,float,float,float);
void nps64_ui_cover_generation(uint64_t);
#else
static inline bool nps64_ui_begin(void){return false;}
static inline bool nps64_ui_active(void){return false;}
static inline bool nps64_ui_present(void){return true;}
static inline void nps64_ui_suspend(void){}
static inline void nps64_ui_resume(void){}
static inline void nps64_ui_close(void){}
static inline void nps64_ui_rect(float a,float b,float c,float d,uint32_t e,unsigned f,float g,uint32_t h,float i){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;(void)i;}
static inline void nps64_ui_image(float a,float b,float c,float d,const uint32_t*e,int f,int g,bool h){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;}
static inline void nps64_ui_mask(int a,int b,const unsigned char*c,int d,int e,int f,unsigned g,uint32_t h){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;}
static inline void nps64_ui_stage(uint32_t a,int b){(void)a;(void)b;}
static inline void nps64_ui_quad(const void*a,uint32_t b,float c,const uint32_t*d,int e,int f,bool g,float h,float i,float j){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;(void)g;(void)h;(void)i;(void)j;}
static inline void nps64_ui_polygon(const void*a,int b,uint32_t c,bool d,float e,float f){(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;}
static inline void nps64_ui_snapshot(void){}
static inline void nps64_ui_finish(float a,float b,float c,float d,float e){(void)a;(void)b;(void)c;(void)d;(void)e;}
static inline void nps64_ui_cover_generation(uint64_t a){(void)a;}
#endif
#endif
