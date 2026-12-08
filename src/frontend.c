#ifdef NPS64_CORE_NEXT
#include "next_options.h"
#ifdef NPS64_NEXT_GEOMETRY_FAST
#include <stdint.h>
extern void nps64_next_geometry_take(uint64_t *,uint64_t *);
#endif
extern unsigned nps64_next_rdp_policy(void);
#endif
#ifdef NPS64_FRAME_CAPTURE_TEST
#include "frame_capture.h"
#endif
#include "rom_render_policy.h"
/* NPS64 PS4 frontend. SPDX-License-Identifier: GPL-2.0-or-later */
#include "platform.h"
#include "ui_gpu.h"
#include "storage.h"
#include "i18n.h"
#include "save_cache.h"
#include "settings.h"
#include "cheats.h"
#include "widescreen.h"
extern int nps64_widescreen_enable(int) __attribute__((weak));
extern int nps64_parallel_resolution(unsigned) __attribute__((weak));
#ifdef NPS64_NEXT_HLE
extern int nps64_next_hle_selected(void);
extern void nps64_next_rsp_perf_take(double *,double *,unsigned *,unsigned *);
#endif
#include "log.h"
#include "gpu.h"
#ifdef NPS64_GPU_GAME_TEST
#include "gpu_crashlog.h"
#include "gpu_recipes.h"
#endif
#include "cpu_game_profile.h"
#include "frame_pacing.h"
#include "frame_stats.h"
#include "cadence_stats.h"
#include "version.h"
#include <errno.h>
#ifdef NPS64_HD_UI
#include "library_ui.h"
#include "covers.h"
#endif
#ifdef NPS64_UPDATES
#include "updater.h"
#define PAUSE_BASE_CHOICES 11
#else
#define PAUSE_BASE_CHOICES 10
#endif
#define PAUSE_CHOICES (PAUSE_BASE_CHOICES+1)
#ifdef NPS64_HLE_GAME
#include "hle_game_geometry.h"
#include "hle_game_material.h"
extern void nps64_gpu_static_init(void);
static bool hle_preview,hle_preview_used,hle_preview_displayed;
static bool hle_continuous,hle_frame_ready,hle_renderer_failed;
static HleRenderer *hle_renderer;
static unsigned long long hle_gpu_frames,hle_cpu_fallbacks,hle_repeated_frames,hle_incomplete_frames;
bool nps64_hle_is_live(void){return hle_continuous;}
bool nps64_hle_sequence_active;
static unsigned char hle_pixels[256*256*4];
#endif
#include <libretro.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>

#ifndef DATA_ROOT
#define DATA_ROOT "/data/NPS64"
#endif
#if defined(NPS64_CORE_NEXT) && !defined(NPS64_PUBLIC_RELEASE)
static const char games_dir[]=DATA_ROOT "/games", saves_dir[]=DATA_ROOT "/next-test-saves", system_dir[]=DATA_ROOT "/system";
#define CONFIG_PATH DATA_ROOT "/next-test-settings.cfg"
#define DIAGNOSTICS_PATH DATA_ROOT "/next-test-diagnostics.cfg"
#elif defined(NPS64_GPU_GAME_TEST) && !defined(NPS64_PUBLIC_RELEASE)
static const char games_dir[]=DATA_ROOT "/games", saves_dir[]=DATA_ROOT "/vulkan-test-saves", system_dir[]=DATA_ROOT "/system";
#define CONFIG_PATH DATA_ROOT "/vulkan-test-settings.cfg"
#define DIAGNOSTICS_PATH DATA_ROOT "/vulkan-test-diagnostics.cfg"
#else
static const char games_dir[]=DATA_ROOT "/games", saves_dir[]=DATA_ROOT "/saves", system_dir[]=DATA_ROOT "/system";
#define CONFIG_PATH DATA_ROOT "/settings.cfg"
#define DIAGNOSTICS_PATH DATA_ROOT "/diagnostics.cfg"
#endif
#if defined(NPS64_CORE_NEXT) && !defined(NPS64_PUBLIC_RELEASE)
#define GAME_SETTINGS_DIR DATA_ROOT "/next-test-game-settings"
#elif defined(NPS64_GPU_GAME_TEST) && !defined(NPS64_PUBLIC_RELEASE)
#define GAME_SETTINGS_DIR DATA_ROOT "/vulkan-test-game-settings"
#else
#define GAME_SETTINGS_DIR DATA_ROOT "/game-settings"
#endif
#ifndef NPS64_CHEAT_DATABASE
#define NPS64_CHEAT_DATABASE "/app0/cheats.db"
#endif
#if defined(NPS64_CORE_NEXT) && !defined(NPS64_PUBLIC_RELEASE)
#define CHEAT_SELECTION_DIR DATA_ROOT "/next-test-cheats"
#elif defined(NPS64_GPU_GAME_TEST) && !defined(NPS64_PUBLIC_RELEASE)
#define CHEAT_SELECTION_DIR DATA_ROOT "/vulkan-test-cheats"
#else
#define CHEAT_SELECTION_DIR DATA_ROOT "/cheats"
#endif
static Nps64Cheats game_cheats;
static bool cheat_screen,cheat_database_ok;
static unsigned cheat_selected;
extern void nps64_cheat_button(int) __attribute__((weak));
static Nps64AppSettings preferences;
static Nps64GameSettings editing_game;
static unsigned settings_page,settings_row,sidebar_selected;
static bool sidebar_focus;
static Game games[512],current;
static size_t game_count,selected;
static Input pads[4];
static bool running,paused,quit_requested,options_dirty,core_shutdown;
#ifdef NPS64_HD_UI
static bool launch_pending;
static bool launch_sound_played;
static double launch_started;
#define LIBRARY_LAUNCH_SECONDS NPS64_LIBRARY_LAUNCH_SECONDS
#endif
#if defined(NPS64_GPU_GAME_TEST) && !defined(NPS64_PUBLIC_RELEASE)
#ifndef NPS64_GAME_TEST_SECONDS
#define NPS64_GAME_TEST_SECONDS 0.0
#endif
static double game_test_started;
static double game_test_wall_limit=NPS64_GAME_TEST_SECONDS;
static bool game_test_limit_reached;
#endif
static unsigned slot,pause_selected,theme;
static bool widescreen;
static unsigned aspect_mode;
static bool distance_supported;
static int distance_status;
extern void nps64_draw_distance_set(int,int) __attribute__((weak));
extern int nps64_draw_distance_update(void) __attribute__((weak));
static const Nps64WideProfile *wide_profile,*editing_wide_profile;
static unsigned controller_pak; /* 0 Rumble Pak, 1 Memory Pak, 2 none. */
static bool input_test;
#ifdef NPS64_CPU_RDP_PGO
static unsigned diagnostic_workers=6;
#else
static unsigned diagnostic_workers=4;
#endif
static bool diagnostic_hle=true;
static bool filtered_vi=true;
static unsigned resolution_mode=1,resolution_next=1;
static bool resolution_video_pending;
static bool use_jit,use_gpu,native_rgba;
#ifdef NPS64_GPU_PRESENT_TEST
static bool gpu_prepared,gpu_fresh,gpu_wide,gpu_filtered;
#endif
static unsigned requested_gpu=1;
static unsigned requested_cpu=1; /* 0 cached interpreter, 1 checked Ari64 JIT */
extern int nps64_core_jit_supported(void);
extern unsigned nps64_core_workers(void);
extern void nps64_parallel_perf_take(double *,double *,double *,unsigned *) __attribute__((weak));
extern void nps64_hle_cpu_perf_take(double *,unsigned *) __attribute__((weak));
extern void nps64_hle_detail_take(double *,double *,unsigned *,unsigned *) __attribute__((weak));
extern unsigned nps64_parallel_primitive_capacity(void) __attribute__((weak));
#include "thread_roles.h"
/* The platform clock is calibrated TSC on PS4; avoid kernel calls per sample. */
uint64_t nps64_hle_profile_clock_ns(void){return (uint64_t)(platform_time()*1e9);}
extern unsigned nps64_hle_stream_fallback_take(void) __attribute__((weak));
extern void nps64_parallel_stage_log(void) __attribute__((weak));
extern void nps64_parallel_set_safe_tiles(unsigned) __attribute__((weak));
extern void nps64_parallel_flush_log(void) __attribute__((weak));
extern void nps64_parallel_active_rows_log(void) __attribute__((weak));
extern void nps64_parallel_batch_tuning_log(void) __attribute__((weak));
extern void nps64_core_perf_take(double *,double *);
extern void nps64_core_game_profile(unsigned) __attribute__((weak));
double nps64_profile_time(void) { return platform_time(); }
static uint64_t core_frames;
static bool first_video;
static bool visible_video;
#ifdef NPS64_GPU_GAME_TEST
static bool crash_capture_ready;
#endif
static double ui_fps,perf_poll_ms,perf_core_ms,perf_draw_ms,perf_flip_ms;
static double perf_rdp_ms,perf_vi_ms,perf_gpu_ms;
static bool ram_writes_allowed=true;
static Nps64SaveCache sram_cache;
static bool sram_wrote;
static enum retro_pixel_format pixel_format=RETRO_PIXEL_FORMAT_0RGB1555;
static struct retro_system_av_info av;
static char message[160]="Bienvenido. Copia tus ROMs en /data/NPS64/games";
static unsigned char *native_frame;
static const unsigned char *native_borrowed;
static const unsigned char *native_video_pixels(void){return native_borrowed?native_borrowed:native_frame;}
static size_t native_capacity;
static unsigned native_width,native_height;
static enum retro_pixel_format native_format;
static uint64_t video_frames;
static double game_fps,video_fps;
static double last_autosave;
static struct { char key[128],value[128]; } options[256];
static size_t option_count;
static const uint32_t accent[]={0xff48dac1,0xffa18aff,0xff62b4ff};
static void menu_draw(void);

#ifdef NPS64_UPDATES
static bool update_status_selected=true, update_modal_requested=false;
static void request_updates(void){update_status_selected=true;update_modal_requested=true;nps64_updater_request();}
static bool update_modal_visible(Nps64UpdaterInfo *out){
    Nps64UpdaterInfo info;nps64_updater_info(&info);
    if(out)*out=info;
    if(info.state==NPS64_UPDATER_AVAILABLE && !info.dismissed)return true;
    if(info.state==NPS64_UPDATER_DOWNLOADING)return true;
    if(update_modal_requested && (info.state==NPS64_UPDATER_READY || info.state==NPS64_UPDATER_ERROR))return true;
    return false;
}
static bool update_modal_handle(unsigned pressed){
    Nps64UpdaterInfo info;
    if(!update_modal_visible(&info))return false;
    if(pressed&BTN_CONFIRM){
        if(info.state==NPS64_UPDATER_AVAILABLE){update_modal_requested=true;nps64_updater_confirm();}
        else if(info.state==NPS64_UPDATER_ERROR){update_modal_requested=true;nps64_updater_request();}
        else if(info.state==NPS64_UPDATER_READY){update_modal_requested=false;nps64_updater_dismiss();}
    }else if(pressed&BTN_BACK){
        if(info.state==NPS64_UPDATER_DOWNLOADING){update_modal_requested=false;nps64_updater_cancel();}
        else{update_modal_requested=false;nps64_updater_dismiss();}
    }
    return true;
}
#endif
static void notify(const char *text) {
#ifdef NPS64_UPDATES
    update_status_selected=false;
#endif
    snprintf(message,sizeof(message),"%s",text);nps64_log("%s\n",text);
}
/* A background update result cannot overwrite a later local action. Only
 * startup or an explicit update request selects that status channel again. */
static const char *current_message(char *update,size_t capacity){
#ifdef NPS64_UPDATES
    if(update_status_selected){nps64_updater_status(update,capacity,NULL);if(capacity&&*update)return update;}
#else
    (void)update;(void)capacity;
#endif
    return message;
}
static void core_log(enum retro_log_level level,const char *fmt,...) {
    va_list args; va_start(args,fmt); nps64_log("[core:%d] ",level); nps64_vlog(fmt,args); va_end(args);
}
#ifdef NPS64_AUDIO_HQ_TEST
extern int resample_hq_enabled(void);
extern const int16_t *resample_hq_taps(uint32_t,uint32_t);
extern const int16_t *resample_hq_taps_capped(uint32_t,uint32_t,int);
static void audio_quality_prepare(void) {
    double started=platform_time();
    bool enabled=resample_hq_enabled()!=0;
    bool ready=enabled && resample_hq_taps_capped(0x10000,0,16) && resample_hq_taps(0x10000,0);
    nps64_log("[audio-quality] enhanced_hle=%u taps=%u banks_ready=%u prepare_ms=%.3f source=%s output=sinc32\n",resample_hq_enabled()!=0,enabled?32u:0u,ready,(platform_time()-started)*1000,enabled?"voice_sinc":"microcode");
}
#endif
static const char *override(const char *key) {
#ifdef NPS64_CORE_NEXT
    /* Next has a separate option namespace and a different dynarec value. */
    if(!strcmp(key,"mupen64plus-rdp-plugin"))return "parallel";
    if(!strcmp(key,"mupen64plus-rsp-plugin")) {
#ifdef NPS64_NEXT_HLE
        return "hle";
#else
        return "parallel";
#endif
    }
    if(!strcmp(key,"mupen64plus-cpucore"))return use_jit?"dynamic_recompiler":"cached_interpreter";
    if(!strcmp(key,"mupen64plus-parallel-rdp-upscaling"))return resolution_mode?"2x":"1x";
    if(!strncmp(key,"mupen64plus-",12)) {
        char mapped[160];
        int length=snprintf(mapped,sizeof(mapped),"parallel-n64-%s",key+12);
        if(length>0 && (size_t)length<sizeof(mapped))return nps64_next_option_value(key,override(mapped));
        return NULL;
    }
#endif
#ifdef NPS64_AUDIO_CLEAN_TEST
    if(!strcmp(key,"parallel-n64-enhanced-hle-audio"))return "disabled";
#elif defined(NPS64_AUDIO_HQ_TEST)
    if(!strcmp(key,"parallel-n64-enhanced-hle-audio"))return diagnostic_hle?"enabled":"disabled";
    if(!strcmp(key,"parallel-n64-enhanced-hle-audio-quality"))return "32";
#endif
    if(!strcmp(key,"parallel-n64-cpucore")) return use_jit?"dynamic_recompiler_ari64":"cached_interpreter";
    if(!strcmp(key,"parallel-n64-parallel-rdp-synchronous")) return "enabled";
    if(!strcmp(key,"parallel-n64-gfxplugin")) return use_gpu?"parallel":"angrylion";
    if(!strcmp(key,"parallel-n64-rspplugin")) return diagnostic_hle?"hle":"cxd4";
    if(!strcmp(key,"parallel-n64-angrylion-multithread"))  {static char workers[4];if(!diagnostic_workers)return "off";snprintf(workers,sizeof(workers),"%u",diagnostic_workers);return workers;}
    if(!strcmp(key,"parallel-n64-angrylion-vioverlay")) return filtered_vi?"Filtered":"Unfiltered";
    if(!strcmp(key,"parallel-n64-parallel-rdp-vi-aa") || !strcmp(key,"parallel-n64-parallel-rdp-vi-bilinear")) return filtered_vi?"enabled":"disabled";
#ifdef NPS64_INTERNAL_2X_TEST
    if(!strcmp(key,"parallel-n64-upscaling"))return use_gpu && resolution_mode?"2x":"1x";
    if(!strcmp(key,"parallel-n64-parallel-rdp-native-texture-lod"))return "enabled";
    if(!strcmp(key,"parallel-n64-parallel-rdp-native-tex-rect"))return "enabled";
    if(!strcmp(key,"parallel-n64-parallel-rdp-downscaling"))return "disable";
#else
    if(!strcmp(key,"parallel-n64-upscaling")) return "1x";
#endif
    if(!strncmp(key,"parallel-n64-pak",16) && key[16]>='1' && key[16]<='4' && !key[17])
        return controller_pak==0?"rumble":controller_pak==1?"memory":"none";
    return NULL;
}
static bool rumble_state(unsigned port,enum retro_rumble_effect effect,uint16_t strength) {
    return platform_rumble(port,(unsigned)effect,strength);
}
static bool environment(unsigned cmd,void *data) {
    if(nps64_gpu_environment(cmd,data)) return true;
    switch(cmd) {
    case RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE:
        if(!data) return false;
        ((struct retro_rumble_interface*)data)->set_rumble_state=rumble_state;
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned*)data=0; return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
        const struct retro_variable *v=data; option_count=0;
        for(;v->key && option_count<256;v++) {
            const char *start=strstr(v->value,"; "); if(!start) continue; start+=2;
            size_t len=strcspn(start,"|"); if(len>=128) len=127;
            snprintf(options[option_count].key,128,"%s",v->key);
            memcpy(options[option_count].value,start,len); options[option_count].value[len]=0; option_count++;
        }
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v=data; v->value=override(v->key); if(v->value) return true;
        for(size_t i=0;i<option_count;i++) if(!strcmp(v->key,options[i].key)) { v->value=options[i].value; return true; }
        return false;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool*)data=options_dirty; options_dirty=false; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char**)data=system_dir; return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char**)data=saves_dir; return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback*)data)->log=core_log; return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        if(*(enum retro_pixel_format*)data>RETRO_PIXEL_FORMAT_RGB565) return false;
        pixel_format=*(enum retro_pixel_format*)data; return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: av=*(struct retro_system_av_info*)data; return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY: av.geometry=*(struct retro_game_geometry*)data; return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool*)data=true; return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE: notify(((struct retro_message*)data)->msg); return true;
    case RETRO_ENVIRONMENT_SHUTDOWN: core_shutdown=true; return true;
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME: return true;
    default: return false;
    }
}
static void input_poll(void) { /* Main loop polls once; stable across core callbacks. */ }
static int16_t input_state(unsigned port,unsigned device,unsigned index,unsigned id) {
    if(port>=4 || !pads[port].connected) return 0;
    if(device==RETRO_DEVICE_JOYPAD && id<16) return !!(pads[port].joy&(1u<<id));
    if(device==RETRO_DEVICE_ANALOG && index<2 && id<2) {
        Input *p=&pads[port]; return index==0 ? (id==0?p->lx:p->ly) : (id==0?p->rx:p->ry);
    }
    return 0;
}
static void video_refresh(const void *data,unsigned width,unsigned height,size_t pitch) {
    /* Libretro NULL means duplicate: keep the last frame and its GPU state. */
    if(!data)return;
    if(resolution_video_pending&&width&&height){nps64_log("[resolution-live] video=%ux%u factor=%u\n",width,height,resolution_mode?2u:1u);resolution_video_pending=false;}
    bool hardware=data==RETRO_HW_FRAME_BUFFER_VALID;
#ifdef NPS64_GPU_BORROW_TEST
    if(hardware){native_borrowed=NULL;native_width=native_height=0;}
#endif
#ifdef NPS64_GPU_PRESENT_TEST
    if(hardware){
        int result=nps64_gpu_present(width,height,widescreen,filtered_vi);
        gpu_prepared=result==1;gpu_fresh=result==1;gpu_wide=widescreen;gpu_filtered=filtered_vi;
        if(result<0){core_shutdown=true;notify(nps64_tr("Error Vulkan. Consulta nps64.log"));return;}
        if(result==1){native_width=width;native_height=height;video_frames++;if(!first_video){first_video=true;nps64_log("[load] first_video %ux%u storage=gpu-composited\n",width,height);}return;}
    }else gpu_prepared=false;
#endif
    if(hardware) {
        if(!nps64_gpu_readback(&data,width,height)) {
            if(nps64_gpu_failed()) {core_shutdown=true;notify(nps64_tr("Error Vulkan. Consulta nps64.log"));}
            return;
        }
        pitch=(size_t)width*4;
    }
    if(!data || !width || !height || width>4096 || height>4096) return;
    size_t bytes=hardware || pixel_format==RETRO_PIXEL_FORMAT_XRGB8888?4:2;
    size_t row_bytes=width*bytes,needed=row_bytes*height;
    if(pitch<row_bytes) return;
#ifdef NPS64_GPU_BORROW_TEST
    if(hardware) {
        /* The readback fence has completed. This mapped staging buffer is
         * reused only by the next callback on this same emulation thread.
         * Retain its pixels through draw/pause; never free driver storage. */
        native_borrowed=data;
    } else
#endif
    {
        if(needed>native_capacity) {
            void *p=realloc(native_frame,needed);
            if(!p) {core_shutdown=true;notify(nps64_tr("Memoria insuficiente para video"));return;}
            native_frame=p;native_capacity=needed;
        }
        double snapshot_start=hardware?platform_time():0;
        if(pitch==row_bytes)memcpy(native_frame,data,needed);
        else for(unsigned y=0;y<height;y++)memcpy(native_frame+y*row_bytes,(const unsigned char*)data+y*pitch,row_bytes);
        if(hardware)nps64_gpu_perf_snapshot(platform_time()-snapshot_start);
        native_borrowed=NULL;
    }
    native_width=width;native_height=height;native_format=hardware?RETRO_PIXEL_FORMAT_XRGB8888:pixel_format;native_rgba=hardware;video_frames++;
    if(!first_video) {
        nps64_log("[load] first_video %ux%u pitch=%zu format=%d storage=%s\n",width,height,pitch,pixel_format,native_borrowed?"borrowed-vulkan":"owned-copy");
        first_video=true;
    }
}
#ifdef NPS64_HLE_GAME
void nps64_hle_cpu_video(const void *data,unsigned width,unsigned height,size_t pitch){video_refresh(data,width,height,pitch);}
#endif
#include "software_scaler.h"
#ifdef NPS64_IMAGE_SMOOTH_TEST
#include "bilinear_scaler.h"
#endif
static void game_video_draw(void) {
#ifdef NPS64_GPU_PRESENT_TEST
    if(gpu_prepared){
        if(gpu_fresh&&gpu_wide==widescreen&&gpu_filtered==filtered_vi){gpu_fresh=false;goto composed;}
        int result=nps64_gpu_present(native_width,native_height,widescreen,filtered_vi);
        if(result!=1){core_shutdown=true;return;}gpu_fresh=false;gpu_wide=widescreen;gpu_filtered=filtered_vi;
composed:
        if(!visible_video){const uint32_t *pixels=platform_framebuffer();for(unsigned i=0;i<SCREEN_W*SCREEN_H;i+=64)if(pixels[i]&0x00ffffff){visible_video=true;nps64_log("[load] first_visible_video frame=%llu\n",(unsigned long long)core_frames);break;}}
        return;
    }
#endif
    uint32_t *out=platform_framebuffer();
    if(!native_width || !native_height) {memset(out,0,SCREEN_W*SCREEN_H*4);return;}
    unsigned width=native_width,height=native_height;
    size_t bytes=native_format==RETRO_PIXEL_FORMAT_XRGB8888?4:2,pitch=width*bytes;
    const void *data=native_video_pixels();
    double ratio=widescreen?16.0/9.0:4.0/3.0;
    unsigned dw=(unsigned)(SCREEN_H*ratio),dh=SCREEN_H;
    if(dw>SCREEN_W) { dw=SCREEN_W; dh=(unsigned)(SCREEN_W/ratio); }
    unsigned left=(SCREEN_W-dw)/2,top=(SCREEN_H-dh)/2;
    /* One division per destination column, instead of one per output pixel. */
    static unsigned xmap[SCREEN_W],map_width,map_dw;
    if(map_width!=width || map_dw!=dw) {
        for(unsigned x=0;x<dw;x++) xmap[x]=x*width/dw;
        map_width=width;map_dw=dw;
    }
    /* Clear borders only; the scaler overwrites the complete game rectangle. */
    if(top) memset(out,0,top*SCREEN_W*4);
    if(top+dh<SCREEN_H) memset(out+(top+dh)*SCREEN_W,0,(SCREEN_H-top-dh)*SCREEN_W*4);
    int vector_scaler=1;
#ifndef __ORBIS__
    if(getenv("NPS64_CPU_SCALAR"))vector_scaler=0;
#endif
    bool smoothed=false;
#ifdef NPS64_IMAGE_SMOOTH_TEST
    if(filtered_vi && bytes==4) {
        static Nps64BilinearScaler smooth;
        for(unsigned y=0;y<dh;y++) {
            uint32_t *row=out+(y+top)*SCREEN_W;
            for(unsigned x=0;x<left;x++)row[x]=0xff000000;
            for(unsigned x=left+dw;x<SCREEN_W;x++)row[x]=0xff000000;
        }
        smoothed=nps64_scale_bilinear32(&smooth,out+top*SCREEN_W+left,SCREEN_W,data,pitch,width,height,dw,dh,native_rgba)!=0;
    }
#endif
    unsigned previous_sy=~0u;
    for(unsigned y=0;!smoothed && y<dh;y++) {
        unsigned sy=y*height/dh;
        uint32_t *dst=out+(y+top)*SCREEN_W+left;
        if(left) {
            for(unsigned x=0;x<left;x++) out[(y+top)*SCREEN_W+x]=0xff000000;
            for(unsigned x=left+dw;x<SCREEN_W;x++) out[(y+top)*SCREEN_W+x]=0xff000000;
        }
        if(sy==previous_sy) {memcpy(dst,dst-SCREEN_W,dw*4);continue;}
        previous_sy=sy;
        const unsigned char *row=(const unsigned char*)data+(size_t)sy*pitch;
        if(bytes==4&&vector_scaler&&nps64_scale_row32(dst,row,width,dw,native_rgba))continue;
        for(unsigned x=0;x<dw;x++) {
            unsigned sx=xmap[x]; uint32_t c;
            if(bytes==4) { memcpy(&c,row+sx*4,4); if(native_rgba)c=(c&0xff00ff00)|((c&255)<<16)|((c>>16)&255); c|=0xff000000; }
            else {
                uint16_t p; memcpy(&p,row+sx*2,2);
                unsigned r=(p>>(native_format==RETRO_PIXEL_FORMAT_RGB565?11:10))&31;
                unsigned g=(p>>5)&(native_format==RETRO_PIXEL_FORMAT_RGB565?63:31),b=p&31;
                c=0xff000000|((r*255/31)<<16)|((g*255/(native_format==RETRO_PIXEL_FORMAT_RGB565?63:31))<<8)|(b*255/31);
            }
            dst[x]=c;
        }
    }
#ifndef __ORBIS__
    if(getenv("NPS64_CPU_FRAME_HASHES")){
        uint64_t hash=1469598103934665603ull;
        for(size_t i=0;i<SCREEN_W*SCREEN_H;i++){hash^=out[i];hash*=1099511628211ull;}
        nps64_log("[cpu-image] frame=%llu value=%016llx\n",(unsigned long long)core_frames,(unsigned long long)hash);
    }
#endif
    if(!visible_video) {
        for(size_t i=0;i<SCREEN_W*SCREEN_H;i+=64) if(out[i]&0x00ffffff) {
            visible_video=true;nps64_log("[load] first_visible_video frame=%llu\n",(unsigned long long)core_frames);break;
        }
    }
}
#ifdef NPS64_HLE_GAME
static void hle_preview_draw(unsigned frame) {
    uint32_t *fb=platform_framebuffer();memset(fb,0,SCREEN_W*SCREEN_H*4);
    for(unsigned y=0;y<512;y++)for(unsigned x=0;x<512;x++) {
        unsigned p=((y/2)*256+x/2)*4;
        fb[(y+104)*SCREEN_W+x+384]=0xff000000u|((uint32_t)hle_pixels[p]<<16)|((uint32_t)hle_pixels[p+1]<<8)|hle_pixels[p+2];
    }
    platform_text(32,30,"NPS64 00.46 - Geometria real en Vulkan",0xffffffff,2);
    char text[120];
    if(nps64_hle_sequence_active)snprintf(text,sizeof(text),"Secuencia Vulkan: frame %u/64. Circulo: terminar.",frame+1);
    else snprintf(text,sizeof(text),"Ultimo frame Vulkan. Circulo: volver a la pausa.");
    platform_text(32,70,text,0xffffffff,1);
    platform_text(32,660,"Prueba de movimiento y materiales; no mide rendimiento del juego.",0xffffffff,1);
}
static double hle_sequence_started;
static uint32_t hle_scaled[960*720];
static bool hle_scaled_dirty;
typedef struct {unsigned address,width,height,pixel_bytes;bool valid;unsigned char pixels[256*256*4];} HleScanout;
static HleScanout hle_scanouts[3];
static unsigned hle_scanout_next;
#ifndef __ORBIS__
/* Keep diagnostics attached to the VI-selected buffer, not the next draw target. */
static struct {HleSceneFrame scene;HleVertex vertices[30000];HleMaterial materials[10000];unsigned char depth[10000],atlas[512*512*4];unsigned long long frame;} hle_capture_scanouts[3];
static unsigned hle_display_cache;
#endif
static HleViState hle_display_vi;
static unsigned hle_display_width,hle_display_height,hle_display_offset;
static bool hle_select_scanout(void){
    const HleViState *vi=nps64_hle_vi_state();
    for(unsigned i=0;i<3;i++){
        HleScanout *b=&hle_scanouts[i];
        if(!b->valid||vi->origin<b->address||vi->origin-b->address>=b->width*b->height*b->pixel_bytes)continue;
        hle_display_vi=*vi;hle_display_width=b->width;hle_display_height=b->height;
#ifndef __ORBIS__
        hle_display_cache=i;
#endif
        hle_display_offset=(vi->origin-b->address)/b->pixel_bytes;
        memcpy(hle_pixels,b->pixels,sizeof(hle_pixels));hle_scaled_dirty=true;return true;
    }
    return false;
}

static void hle_game_draw(void) {
    uint32_t *fb=platform_framebuffer();
    /* Convert each source row once; repeated VI frames reuse the scaled image. */
    if(hle_scaled_dirty){
        int xmap[960],ymap[720];
        const HleViState *vi=&hle_display_vi;
        for(unsigned x=0;x<960;x++){
            xmap[x]=(int)(x*256/960);
            if(vi->width&&hle_display_width){
                float vx=x*(float)vi->width/960;
                float tx=(vx-vi->left)*vi->x_step/1024.f+vi->x_start/1024.f+hle_display_offset%hle_display_width;
                xmap[x]=vx<vi->left+8||vx>=vi->left+vi->active_width-7||tx<0||tx>=hle_display_width?-1:(int)(tx*256/hle_display_width);
            }
        }
        for(unsigned y=0;y<720;y++){
            ymap[y]=(int)(y*256/720);
            if(vi->height&&hle_display_height){
                float vy=y*(float)vi->height/720;
                float ty=(vy-vi->top)*vi->y_step/1024.f+vi->y_start/1024.f+hle_display_offset/hle_display_width;
                ymap[y]=vy<vi->top||vy>=vi->top+vi->active_height||ty<0||ty>=hle_display_height?-1:(int)(ty*256/hle_display_height);
            }
        }
        int previous=-2;
        for(unsigned y=0;y<720;y++){
            int sy=ymap[y];uint32_t *row=hle_scaled+y*960;
            if(sy==previous)memcpy(row,row-960,960*4);
            else for(unsigned x=0;x<960;x++){
                if(sy<0||xmap[x]<0){row[x]=0xff000000;continue;}
                unsigned p=((unsigned)sy*256+(unsigned)xmap[x])*4;
                row[x]=0xff000000u|((uint32_t)hle_pixels[p]<<16)|((uint32_t)hle_pixels[p+1]<<8)|hle_pixels[p+2];
            }
            previous=sy;
        }
        hle_scaled_dirty=false;
    }
    for(unsigned y=0;y<720;y++){
        uint32_t *row=fb+y*SCREEN_W;
        memset(row,0,160*4);memcpy(row+160,hle_scaled+y*960,960*4);memset(row+1120,0,160*4);
    }
}
#ifndef __ORBIS__
/* Paired captures before HUD, from the same completed retro_run; no extra VI. */
static void hle_compare_capture(void) {
    const char *dir=getenv("NPS64_COMPARE_DIR");
    if(!dir||!native_width||!native_height)return;
    if(hle_gpu_frames!=1&&hle_gpu_frames%60)return;
    const HleSceneFrame *scene=&hle_capture_scanouts[hle_display_cache].scene;
    const HleViState *vi=nps64_hle_vi_state();
    nps64_log("[hle-compare] frame=%llu origin=%x framebuffer=%x VI=%ux%u active=%d,%d %dx%d start=%d,%d step=%d,%d\n",
        (unsigned long long)core_frames,vi->origin,vi->framebuffer,vi->width,vi->height,vi->left,vi->top,vi->active_width,vi->active_height,vi->x_start,vi->y_start,vi->x_step,vi->y_step);
    char path[512];
    const void *blocks[5]={scene->vertices,scene->materials,scene->depth,scene->atlas,hle_pixels};
    size_t sizes[5]={scene->count*sizeof(HleVertex),scene->count/3*sizeof(HleMaterial),scene->count/3,512*512*4,256*256*4};
    const char *names[5]={"vertices","materials","depth","atlas","scanout"};
    for(unsigned i=0;i<5;i++){
        snprintf(path,sizeof(path),"%s/frame-%llu-%s.bin",dir,(unsigned long long)core_frames,names[i]);
        FILE *f=fopen(path,"wb");if(!f){perror(path);exit(2);}
        if(fwrite(blocks[i],1,sizes[i],f)!=sizes[i]){fclose(f);exit(2);}if(fclose(f))exit(2);
    }
    snprintf(path,sizeof(path),"%s/frame-%llu.json",dir,(unsigned long long)core_frames);
    FILE *meta=fopen(path,"w");if(!meta){perror(path);exit(2);}
    fprintf(meta,"{\"core_frame\":%llu,\"video_frames\":%llu,\"native_width\":%u,\"native_height\":%u,\"gpu_frames\":%llu,\"filtered_vi\":%s,\"vi_origin\":%u,\"render_target\":%u,\"display_offset_pixels\":%u,\"display_target\":%u,\"scene_frame\":%llu}\n",
            (unsigned long long)core_frames,(unsigned long long)video_frames,
            native_width,native_height,hle_gpu_frames,filtered_vi?"true":"false",vi->origin,vi->framebuffer,hle_display_offset,hle_scanouts[hle_display_cache].address,hle_capture_scanouts[hle_display_cache].frame);
    if(fclose(meta)){perror(path);exit(2);}
    for(unsigned mode=0;mode<2;mode++){
        if(mode)hle_game_draw();else game_video_draw();
        snprintf(path,sizeof(path),"%s/frame-%llu-%s.ppm",dir,
                 (unsigned long long)core_frames,mode?"vulkan":"cpu");
        FILE *f=fopen(path,"wb");if(!f){perror(path);exit(2);}
        fprintf(f,"P6\n960 720\n255\n");
        const uint32_t *fb=platform_framebuffer();
        for(unsigned y=0;y<720;y++)for(unsigned x=0;x<960;x++){
            uint32_t c=fb[y*SCREEN_W+x+160];
            unsigned char rgb[3]={(unsigned char)(c>>16),(unsigned char)(c>>8),(unsigned char)c};
            if(fwrite(rgb,1,3,f)!=3){fclose(f);exit(2);}
        }
        if(fclose(f)){perror(path);exit(2);}
    }
}
#endif
static void hle_game_frame(void) {
    HleSceneFrame scene={0};
    nps64_hle_geometry_log_detail(hle_gpu_frames<3||hle_gpu_frames%60==0);
    scene.vertices=nps64_hle_geometry_scene(native_width,native_height,&scene.count);
    scene.depth=nps64_hle_geometry_depth();scene.materials=nps64_hle_geometry_materials();scene.atlas=nps64_hle_geometry_atlas();
    if(!scene.count){
        if(hle_frame_ready&&!nps64_hle_geometry_commands()){
            hle_frame_ready=hle_select_scanout();
            hle_repeated_frames++;
            if(hle_repeated_frames==1||hle_repeated_frames%60==0)nps64_log("[hle-live] unchanged RDP repeated_frames=%llu\n",hle_repeated_frames);
            return;
        }
        hle_frame_ready=false;hle_cpu_fallbacks++;
        if(hle_cpu_fallbacks==1||hle_cpu_fallbacks%60==0)nps64_log("[hle-live] CPU fallback empty geometry frames=%llu\n",hle_cpu_fallbacks);
        return;
    }
    if(!nps64_hle_geometry_complete()){
        hle_frame_ready=false;hle_cpu_fallbacks++;hle_incomplete_frames++;
        if(hle_incomplete_frames<=3||hle_incomplete_frames%60==0){
            nps64_log("[hle-live] CPU fallback incomplete graphics frames=%llu\n",hle_cpu_fallbacks);
            nps64_hle_geometry_failure_log();
        }
        return;
    }
#ifndef __ORBIS__
    /* Real-ROM test of deferred VI recovery with a deterministic CPU fallback. */
    const char *forced_fallback=getenv("NPS64_TEST_HLE_FALLBACK_FRAME");
    if(forced_fallback&&strtoull(forced_fallback,NULL,10)==core_frames){
        hle_frame_ready=false;hle_cpu_fallbacks++;
        nps64_log("[hle-live] test CPU fallback frame=%llu\n",(unsigned long long)core_frames);return;
    }
#endif
    int status=0;
    if(!hle_renderer)status=nps64_hle_renderer_open(&hle_renderer,&scene);
    if(!status)status=nps64_hle_renderer_frame(hle_renderer,&scene,hle_pixels);
    if(status){
        hle_continuous=false;hle_frame_ready=false;hle_renderer_failed=true;
        nps64_log("[hle-live] renderer failed; CPU mode restored\n");
        notify(nps64_tr("Error Vulkan; vuelta a CPU. Consulta nps64.log"));return;
    }
    const HleViState *vi=nps64_hle_vi_state();
    unsigned cache=3;
    for(unsigned i=0;i<3;i++)if(hle_scanouts[i].valid&&hle_scanouts[i].address==vi->framebuffer){cache=i;break;}
    if(cache==3){cache=hle_scanout_next;hle_scanout_next=(hle_scanout_next+1)%3;}
    HleScanout *b=&hle_scanouts[cache];b->address=vi->framebuffer;b->width=vi->target_width;b->height=vi->target_height;b->pixel_bytes=vi->pixel_bytes;b->valid=vi->framebuffer&&b->width&&b->height&&b->pixel_bytes;
    memcpy(b->pixels,hle_pixels,sizeof(hle_pixels));
#ifndef __ORBIS__
    if(getenv("NPS64_COMPARE_DIR")){
        memcpy(hle_capture_scanouts[cache].vertices,scene.vertices,scene.count*sizeof(HleVertex));
        memcpy(hle_capture_scanouts[cache].materials,scene.materials,scene.count/3*sizeof(HleMaterial));
        memcpy(hle_capture_scanouts[cache].depth,scene.depth,scene.count/3);
        memcpy(hle_capture_scanouts[cache].atlas,scene.atlas,512*512*4);
        hle_capture_scanouts[cache].frame=core_frames;
        hle_capture_scanouts[cache].scene=(HleSceneFrame){hle_capture_scanouts[cache].vertices,scene.count,hle_capture_scanouts[cache].depth,hle_capture_scanouts[cache].materials,hle_capture_scanouts[cache].atlas};
    }
#endif
    hle_frame_ready=hle_select_scanout();hle_scaled_dirty=true;hle_gpu_frames++;
    if(!hle_frame_ready){hle_cpu_fallbacks++;return;}

#ifndef __ORBIS__
    hle_compare_capture();
#endif
    if(hle_gpu_frames==1||hle_gpu_frames%60==0)nps64_log("[hle-live] GPU frames=%llu vertices=%zu CPU_reference=Angrylion fallback=%llu\n",hle_gpu_frames,scene.count,hle_cpu_fallbacks);
}
static int hle_sequence_next(unsigned frame,HleSceneFrame *scene,void *context) {
    (void)context;
    if(!frame)hle_sequence_started=platform_time();
    if(!frame&&context){*scene=*(const HleSceneFrame *)context;return 1;}
    if(frame){platform_poll(pads);if(pads[0].buttons&BTN_BACK)return 0;}
    nps64_hle_vi_defer_enable(0);
    nps64_hle_geometry_capture_textures(1);
    for(unsigned attempt=0;attempt<6;attempt++) {
        nps64_hle_geometry_begin();retro_run();core_frames++;
        scene->vertices=nps64_hle_geometry_scene(native_width,native_height,&scene->count);
        if(scene->count||core_shutdown)break;
    }
    nps64_hle_geometry_capture_textures(0);platform_audio_clear();
    if(!scene->count||core_shutdown){nps64_log("[hle-game] capture failed frame=%u after 6 VI: vertices=%zu shutdown=%u VI=%ux%u\n",frame,scene->count,core_shutdown,native_width,native_height);return -1;}
    scene->depth=nps64_hle_geometry_depth();scene->materials=nps64_hle_geometry_materials();scene->atlas=nps64_hle_geometry_atlas();
    if((frame<8||frame==63)&&native_format==RETRO_PIXEL_FORMAT_XRGB8888){
        unsigned lit=0;
        for(size_t i=0;i<(size_t)native_width*native_height;i++){uint32_t p;memcpy(&p,native_video_pixels()+i*4,4);lit+=(p&0xffffffu)!=0;}
        nps64_log("[hle-game] CPU reference frame=%u lit=%u total=%u\n",frame,lit,native_width*native_height);
    }
    return 1;
}
static void hle_sequence_present(unsigned frame,const unsigned char *pixels,void *context) {
    (void)pixels;(void)context;hle_preview_draw(frame);platform_present();
#ifndef __ORBIS__
    uint64_t hash=1469598103934665603ull;
    for(size_t i=0;i<sizeof(hle_pixels);i++){hash^=pixels[i];hash*=1099511628211ull;}
    nps64_log("[hle-game] image_hash frame=%u value=%016llx\n",frame,(unsigned long long)hash);
#endif
    if(frame==63)nps64_log("[hle-game] sequence elapsed=%.3f seconds; includes CPU reference, Vulkan and display\n",platform_time()-hle_sequence_started);
}
#endif
static size_t audio_batch(const int16_t *data,size_t frames) {
#ifdef NPS64_HLE_GAME
    if(nps64_hle_sequence_active)return frames;
#endif
    platform_audio(data,frames,av.timing.sample_rate); return frames;
}
static void audio_sample(int16_t l,int16_t r) { int16_t samples[2]={l,r}; audio_batch(samples,1); }
static void save_path(char path[PATH_CAP],const char *suffix) { snprintf(path,PATH_CAP,"%s/%s%s",saves_dir,current.key,suffix); }
static bool save_ram(void) {
    sram_wrote=false;
    if(!ram_writes_allowed) return false;
    size_t n=retro_get_memory_size(RETRO_MEMORY_SAVE_RAM); void *p=retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    if(!p || !n) return true;
    char path[PATH_CAP]; save_path(path,".srm");
    /* Verify existence before skipping: FTP deletion must not turn a clean
     * cache into a missing save forever. No file data is rewritten here. */
    if(nps64_save_cache_equal(&sram_cache,p,n)){
        FILE *existing=fopen(path,"rb");if(existing){fclose(existing);return true;}
    }
    bool ok=file_write_atomic(path,p,n);sram_wrote=ok;
    if(ok)nps64_save_cache_remember(&sram_cache,p,n);
    if(!ok) notify(nps64_tr("ERROR al guardar partida; revisa espacio en /data")); return ok;
}
static void state_action(bool load) {
    size_t n=retro_serialize_size(); if(!n || n>64*1024*1024) { notify(nps64_tr("Este nucleo no ofrece un estado valido")); return; }
    void *p=malloc(n); if(!p) { notify(nps64_tr("Memoria insuficiente para estado")); return; }
    char suffix[32],path[PATH_CAP]; snprintf(suffix,sizeof(suffix),".slot%u.state",slot); save_path(path,suffix);
    bool ok=load ? (state_read(path,current.key,p,n) && retro_unserialize(p,n)) : (retro_serialize(p,n) && state_write(path,current.key,p,n));
    free(p); platform_audio_clear();
#ifdef NPS64_FRAME_CAPTURE_TEST
    if(ok&&load) {
        bool armed=nps64_frame_capture_arm(DATA_ROOT "/frame-captures",current.key,SCREEN_W,SCREEN_H,"savestate");
        nps64_log("[frame-capture] state_load_arm=%u\n",armed);
    }
#endif
#ifdef NPS64_HLE_GAME
    if(ok&&load){hle_frame_ready=false;memset(hle_scanouts,0,sizeof(hle_scanouts));hle_display_vi.width=0;}
#endif
    notify(ok ? (load?nps64_tr("Estado cargado"):nps64_tr("Estado guardado")) : (load?nps64_tr("Estado vacio, incompatible o corrupto"):nps64_tr("No se pudo guardar estado")));
}
static void apply_game_settings(const Nps64GameSettings *s) {
    resolution_video_pending=false;aspect_mode=s->aspect;widescreen=aspect_mode!=NPS64_ASPECT_NATIVE;filtered_vi=s->filtered_vi;slot=s->slot;controller_pak=s->controller_pak;resolution_mode=resolution_next=s->resolution;
}
static void config_save(void) {
    preferences.theme=theme;
    if(!nps64_settings_save(CONFIG_PATH,&preferences))notify(nps64_tr("No se pudo guardar configuracion"));
}
static const char *distance_label(void){return preferences.draw_distance?nps64_tr("Ampliada (experimental)"):nps64_tr("Predeterminada");}
static void distance_apply(void){
    if(!distance_supported||!nps64_draw_distance_update)return;
    int status=nps64_draw_distance_update();
    if(status!=distance_status){distance_status=status;nps64_log("[draw-distance] mode=%u supported=1 status=%d frame=%llu\n",preferences.draw_distance,status,(unsigned long long)core_frames);}
}
static void distance_change(void){
    preferences.draw_distance^=1;config_save();
    if(nps64_draw_distance_set)nps64_draw_distance_set(distance_supported,preferences.draw_distance);
    distance_status=0;distance_apply();
    notify(nps64_tr(distance_supported?"Distancia aplicada al continuar":"Distancia guardada; solo juegos compatibles"));
}
static bool game_config_save(void) {
    Nps64GameSettings s={aspect_mode,filtered_vi,slot,controller_pak,resolution_next};
    bool saved=nps64_game_settings_save(GAME_SETTINGS_DIR,current.key,&s);
    if(!saved)notify(nps64_tr("No se pudo guardar ajuste del juego"));return saved;
}
static void resolution_change(void){
    unsigned next=resolution_mode^1;
    double started=platform_time();
    if(!use_gpu||!nps64_parallel_resolution||!nps64_parallel_resolution(next?2:1)){
        notify(nps64_tr("No se pudo cambiar la resolucion; se conserva la anterior"));return;
    }
    resolution_mode=resolution_next=next;resolution_video_pending=true;options_dirty=true;
    bool saved=game_config_save();
    nps64_log("[resolution-live] mode=%u elapsed_ms=%.3f frame=%llu\n",next,(platform_time()-started)*1000,(unsigned long long)core_frames);
    if(saved){char text[128];snprintf(text,sizeof text,nps64_tr("Resolucion aplicada: %s"),next?"2x":nps64_tr("nativa"));notify(text);}
}
static const char *aspect_label(unsigned mode){
    return mode==NPS64_ASPECT_EXPERIMENTAL?nps64_tr("16:9 experimental"):mode==NPS64_ASPECT_STRETCHED?nps64_tr("16:9 (estirado)"):"4:3";
}
static unsigned aspect_cycle(unsigned mode,bool left,bool supported){
    unsigned next=(mode+(left?NPS64_ASPECT_COUNT-1:1))%NPS64_ASPECT_COUNT;
    if(next==NPS64_ASPECT_EXPERIMENTAL&&!supported){
        notify(nps64_tr("Widescreen experimental no disponible para esta version de la ROM"));
        next=(next+(left?NPS64_ASPECT_COUNT-1:1))%NPS64_ASPECT_COUNT;
    }
    return next;
}
static void aspect_change(bool left){
    unsigned next=aspect_cycle(aspect_mode,left,wide_profile!=NULL);
    if(wide_profile&&!nps64_widescreen_enable(next==NPS64_ASPECT_EXPERIMENTAL)){
        notify(nps64_tr("No se pudo aplicar Widescreen experimental"));return;
    }
    aspect_mode=next;widescreen=next!=NPS64_ASPECT_NATIVE;bool saved=game_config_save();
    nps64_log("[widescreen] live mode=%u frame=%llu profile=%s\n",next,(unsigned long long)core_frames,wide_profile?wide_profile->name:"none");
    if(wide_profile&&saved)notify(nps64_tr("Formato aplicado; se actualiza al continuar la partida"));
}
static bool open_game_settings(void) {
    if(!game_count)return false;
    if(strncmp(games[selected].key,"rom-",4)!=0 && !rom_content_key(&games[selected])){notify(nps64_tr("No se pudo leer la ROM"));return false;}
    nps64_game_settings_load(GAME_SETTINGS_DIR,games[selected].key,&preferences.defaults,&editing_game);
    editing_wide_profile=nps64_widescreen_enable?nps64_wide_probe(games[selected].path):NULL;
    settings_page=2;settings_row=0;sidebar_focus=false;return true;
}
static void open_cheats(void){
    if(!running){
        if(!game_count)return;
        if(strncmp(games[selected].key,"rom-",4)!=0&&!rom_content_key(&games[selected])){notify(nps64_tr("No se pudo leer la ROM"));return;}
        cheat_database_ok=nps64_cheats_load(&game_cheats,&games[selected],NPS64_CHEAT_DATABASE,CHEAT_SELECTION_DIR);
    }
    cheat_selected=0;cheat_screen=true;sidebar_focus=false;
    notify(nps64_tr(cheat_database_ok?"Todos desactivados por defecto; las variantes de un truco son excluyentes.":"Base de trucos no disponible o invalida"));
}
static void cheats_draw(void){
    if(platform_overlay_begin)platform_overlay_begin(0,0,SCREEN_W,SCREEN_H);
    char rows[8][224];const char*labels[8];unsigned first=cheat_selected/8*8,count=game_cheats.count-first;if(count>8)count=8;
    if(!count){count=1;snprintf(rows[0],sizeof rows[0],"%s",nps64_tr(cheat_database_ok?"Sin trucos para esta version de la ROM":"Base de trucos no disponible o invalida"));labels[0]=rows[0];}
    else for(unsigned i=0;i<count;i++){Nps64Cheat*c=&game_cheats.items[first+i];snprintf(rows[i],sizeof rows[i],"[%s] %s",c->enabled?"ON":"OFF",c->name);labels[i]=rows[i];}
#ifdef NPS64_HD_UI
    library_ui_cheats(running?current.name:games[selected].name,labels,count,cheat_selected%8,first,game_cheats.count,accent[theme],message);
#else
    memset(platform_framebuffer(),0,SCREEN_W*SCREEN_H*4);platform_text(64,64,nps64_tr("Trucos"),accent[theme],3);
    for(unsigned i=0;i<count;i++)platform_text(64,150+(int)i*48,labels[i],i==cheat_selected%8?accent[theme]:0xffffffff,2);
    platform_text(64,620,message,accent[theme],1);
#endif
}
static void cheats_input(unsigned pressed){
    unsigned count=game_cheats.count;
    if(pressed&(BTN_BACK|BTN_PAUSE)){cheat_screen=false;return;}
    if(count){
        if(pressed&BTN_UP)cheat_selected=(cheat_selected+count-1)%count;
        if(pressed&BTN_DOWN)cheat_selected=(cheat_selected+1)%count;
        if(pressed&(BTN_PREV|BTN_LEFT))cheat_selected=cheat_selected>=8?cheat_selected-8:0;
        if(pressed&(BTN_NEXT|BTN_RIGHT))cheat_selected=cheat_selected+8<count?cheat_selected+8:count-1;
        if(pressed&BTN_CONFIRM){
            bool ok=nps64_cheats_toggle(&game_cheats,cheat_selected,CHEAT_SELECTION_DIR);
            if(ok&&running)nps64_cheats_apply(&game_cheats,false,retro_cheat_reset,retro_cheat_set);
            notify(nps64_tr(ok?"Trucos guardados para este juego":"No se pudieron guardar trucos o se alcanzo el limite de 32 activos"));
        }
        if(pressed&BTN_SCAN){
            bool ok=nps64_cheats_disable_all(&game_cheats,CHEAT_SELECTION_DIR);
            if(ok&&running)nps64_cheats_apply(&game_cheats,false,retro_cheat_reset,retro_cheat_set);
            notify(nps64_tr(ok?"Trucos desactivados. Los cambios realizados pueden requerir reiniciar.":"No se pudieron guardar trucos o se alcanzo el limite de 32 activos"));
        }
    }
}
static bool start_game_impl(void) {
    if(platform_ui_sound)platform_ui_sound(false);
    distance_supported=false;if(nps64_draw_distance_set)nps64_draw_distance_set(0,0);
    nps64_ui_suspend();
#ifdef NPS64_GPU_GAME_TEST
    if(setenv("NPS64_PIPELINE_CACHE_DIR",DATA_ROOT "/pipeline-cache",1))return false;
#ifndef NPS64_PUBLIC_RELEASE
    game_test_wall_limit=NPS64_GAME_TEST_SECONDS;
#endif
    /* Persist variant parameters only. Never restore opaque driver binaries. */
    if(setenv("NPS64_PIPELINE_CACHE_LOAD","0",1))return false;
    if(unsetenv("NPS64_GPU_API_TRACE") || unsetenv("NPS64_PIPELINE_RECIPE_DIR"))return false;
    nps64_log("[pipeline-cache-policy] raw_binary_restore=0 portable_recipes=0 hybrid_async=1\n");

#endif
#ifdef NPS64_GPU_PRESENT_TEST
    gpu_prepared=gpu_fresh=false;
#endif
    nps64_save_cache_reset(&sram_cache);
    current=games[selected]; core_shutdown=false; options_dirty=false; ram_writes_allowed=true;
    core_frames=video_frames=0; first_video=false; visible_video=false;native_width=native_height=0;native_borrowed=NULL;game_fps=video_fps=0;
    nps64_log("[load] path=%s name=%s\n",current.path,current.name);
    notify(nps64_tr("Leyendo ROM. Espera...")); menu_draw();
    if(!platform_present()) return false;
    double started=platform_time();
    nps64_log("[load] hash_begin\n");
    if(!rom_content_key(&current)) {notify(nps64_tr("No se pudo leer la ROM completa"));return false;}
    nps64_log("[load] hash_ok key=%s seconds=%.3f\n",current.key,platform_time()-started);

    if(requested_gpu && !strcmp(current.key,"rom-a28743209f426e5b") && nps64_game_threads_enter)nps64_game_threads_enter();
    games[selected]=current;
    Nps64GameSettings game_settings;
    nps64_game_settings_load(GAME_SETTINGS_DIR,current.key,&preferences.defaults,&game_settings);
    wide_profile=nps64_widescreen_enable?nps64_wide_probe(current.path):NULL;
    if(game_settings.aspect==NPS64_ASPECT_EXPERIMENTAL&&!wide_profile){game_settings.aspect=NPS64_ASPECT_NATIVE;nps64_log("[widescreen] unsupported saved profile; using 4:3\n");}
    apply_game_settings(&game_settings);
    use_gpu=requested_gpu && nps64_gpu_begin();
    if(use_gpu && nps64_parallel_primitive_capacity)nps64_log("[rdp-batch-capacity] primitives=%u hazards=preserved fullsync=preserved\n",nps64_parallel_primitive_capacity());
#ifdef NPS64_GPU_GAME_TEST
    if(!use_gpu){notify(nps64_tr("No se pudo iniciar Vulkan. Consulta vulkan-game-test.log"));return false;}
#endif
    if(nps64_core_game_profile || nps64_parallel_set_safe_tiles) {
        uint8_t header[64];unsigned profile=0;bool safe_tiles=false;
        FILE *rom=fopen(current.path,"rb");
        if(rom){size_t size=fread(header,1,sizeof(header),rom);fclose(rom);profile=nps64_cpu_profile_header(header,size);safe_tiles=nps64_rom_needs_full_tiles(header,size);}
        if(nps64_core_game_profile)nps64_core_game_profile(profile);
        if(nps64_parallel_set_safe_tiles)nps64_parallel_set_safe_tiles(safe_tiles);
        nps64_log("[rdp-compat] full_tiles=%u header_match=%s\n",safe_tiles,safe_tiles?"MARIOKART64":"none");
        nps64_log("[cpu-profile] %s\n",profile?"zelda-pal-gc reciprocal lanes":"standard lanes");
    }
    struct retro_game_info info={current.path,NULL,0,NULL};
#ifdef NPS64_CORE_NEXT
    /* Next requests in-memory content. Keep its data alive for load_game;
     * the existing core continues to use its full-path loading contract. */
    FILE *next_rom=fopen(current.path,"rb");
    long next_size=0;
    void *next_bytes=NULL;
    if(next_rom && !fseek(next_rom,0,SEEK_END))next_size=ftell(next_rom);
    if(next_rom && next_size>=4096 && next_size<=512*1024*1024 && !fseek(next_rom,0,SEEK_SET)) {
        next_bytes=malloc((size_t)next_size);
        if(next_bytes && fread(next_bytes,1,(size_t)next_size,next_rom)!=(size_t)next_size){free(next_bytes);next_bytes=NULL;}
    }
    if(next_rom)fclose(next_rom);
    if(!next_bytes){nps64_gpu_close();use_gpu=false;notify(nps64_tr("No se pudo leer la ROM completa"));return false;}
    info.data=next_bytes;info.size=(size_t)next_size;
#endif
    for(;;) {
        use_jit=requested_cpu && nps64_core_jit_supported();
        nps64_log("[jit] requested=%u executable=%d selected=%s\n",requested_cpu,use_jit,use_jit?"Ari64":"cached interpreter");
        nps64_log("[load] renderer=%s CPU=%s\n",use_gpu?"paraLLEl-RDP Vulkan":"Angrylion",use_jit?"Ari64":"cached");
        #ifdef NPS64_CORE_NEXT
        nps64_log("[rdp-policy-request] fullsync=%s resolution=%s rom=%s\n",override("mupen64plus-parallel-rdp-synchronous"),resolution_mode?"2x":"native",current.key);
#else
        nps64_log("[rdp-policy] fullsync=%s resolution=%s rom=%s\n",override("parallel-n64-parallel-rdp-synchronous"),resolution_mode?"2x":"native",current.key);
#endif
        retro_init();
        bool loaded=retro_load_game(&info);
#ifdef NPS64_CORE_NEXT
        free(next_bytes);next_bytes=NULL;info.data=NULL;info.size=0;
#endif
        if(!loaded) {
            retro_deinit();nps64_gpu_close();use_gpu=false;
            notify(nps64_tr("No se pudo cargar la ROM. Consulta nps64.log"));return false;
        }
        if(!use_gpu || nps64_gpu_start()) {
#ifdef NPS64_CORE_NEXT
            nps64_log("[next-rdp-policy] actual_bits=%u synchronous=%u\n",nps64_next_rdp_policy(),nps64_next_rdp_policy()&1u);
#endif
            break;
        }
        nps64_log("[gpu] startup failed; reloading with Angrylion\n");
        retro_unload_game();nps64_gpu_destroy_context();retro_deinit();nps64_gpu_close();use_gpu=false;
#if defined(NPS64_GPU_GAME_TEST) || defined(NPS64_CORE_NEXT)
        notify(nps64_tr("Fallo al iniciar Vulkan. Consulta vulkan-game-test.log"));return false;
#endif
        core_shutdown=false;native_width=native_height=0;
    }
    nps64_log("[load] retro_load_game_ok\n");
#ifdef NPS64_NEXT_HLE
    nps64_log("[next-hle] selected=%u renderer=Vulkan fallback=paraLLEl-RSP\n",nps64_next_hle_selected()!=0);
#endif
    retro_get_system_av_info(&av);
    nps64_log("[load] AV fps=%.3f audio=%.3f\n",av.timing.fps,av.timing.sample_rate);
    for(unsigned i=0;i<4;i++) retro_set_controller_port_device(i,pads[i].connected?RETRO_DEVICE_JOYPAD:RETRO_DEVICE_NONE);
    size_t n=retro_get_memory_size(RETRO_MEMORY_SAVE_RAM); void *p=retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    char path[PATH_CAP]; save_path(path,".srm");
    Nps64SaveRead save_status=p && n?save_ram_load(path,p,n):NPS64_SAVE_MISSING;
    bool bad_save=save_status==NPS64_SAVE_INVALID;
    nps64_log("[sram] load status=%s expected_bytes=%zu path=%s\n",bad_save?"invalid":save_status==NPS64_SAVE_LOADED?"loaded":"new",n,path);
    if(bad_save) ram_writes_allowed=false;
    else if(save_status==NPS64_SAVE_LOADED)nps64_save_cache_remember(&sram_cache,p,n);
#ifdef NPS64_HD_UI
    covers_set_paused(true);
#endif
#ifdef NPS64_AUDIO_HQ_TEST
    /* Build the finite voice-filter banks while the loading screen is up. */
    audio_quality_prepare();
#endif
    cheat_database_ok=nps64_cheats_load(&game_cheats,&current,NPS64_CHEAT_DATABASE,CHEAT_SELECTION_DIR);
    nps64_cheats_apply(&game_cheats,true,retro_cheat_reset,retro_cheat_set);
    if(wide_profile){
        /* Reserved slot is outside the visible catalog. Register once, then toggle
         * its enabled state without losing the original memory snapshots. */
        retro_cheat_set(NPS64_CHEAT_MAX,true,wide_profile->code);
        nps64_widescreen_enable(aspect_mode==NPS64_ASPECT_EXPERIMENTAL);
    }
    nps64_log("[widescreen] mode=%u supported=%u profile=%s live=1\n",aspect_mode,wide_profile!=NULL,wide_profile?wide_profile->name:"none");
    const Nps64WideProfile *distance_profile=nps64_wide_probe(current.path);
    distance_supported=nps64_draw_distance_set&&nps64_draw_distance_update&&distance_profile&&distance_profile->crc1==0x635a2bff&&distance_profile->crc2==0x8b022326;
    distance_status=0;if(nps64_draw_distance_set)nps64_draw_distance_set(distance_supported,preferences.draw_distance);
    nps64_log("[draw-distance] mode=%u supported=%u profile=%s global=1\n",preferences.draw_distance,distance_supported,distance_supported?"SM64 USA rev0 coin formations":"none");
    if(nps64_cheat_button)nps64_cheat_button(0);
    cheat_screen=false;
    nps64_log("[cheats] matched=%u enabled=%u identity=%s database_ok=%u\n",game_cheats.count,nps64_cheats_enabled(&game_cheats),game_cheats.identity,cheat_database_ok);
    settings_page=0;sidebar_focus=false;
    running=true; paused=false; last_autosave=platform_time(); platform_audio_clear();
#if defined(NPS64_GPU_GAME_TEST) && !defined(NPS64_PUBLIC_RELEASE)
    game_test_started=platform_time();game_test_limit_reached=false;
    nps64_log("[gpu-test] session wall_limit_s=%.3f includes_manual_pause=1\n",game_test_wall_limit);
#endif
    notify(bad_save?nps64_tr("Partida no cargada; original conservado. Revisa el registro"):nps64_tr("L3 + R3: pausa / estados / volver a biblioteca")); return true;
}
static bool start_game(void){
    bool ok=start_game_impl();
    if(ok && nps64_game_cpu_enter)nps64_game_cpu_enter();
    if(!ok && nps64_game_threads_leave)nps64_game_threads_leave();
    if(!ok)nps64_ui_resume();
    return ok;
}
static void request_game_start(void){
#ifdef NPS64_HD_UI
    if(!game_count||launch_pending)return;
    launch_pending=true;launch_sound_played=false;launch_started=platform_time();settings_page=0;
    library_ui_launch(0);
#else
    start_game();
#endif
}

static void stop_game(void) {
#ifdef NPS64_FRAME_CAPTURE_TEST
    nps64_frame_capture_finish();
#endif
#if defined(NPS64_GPU_GAME_TEST) && !defined(NPS64_PUBLIC_RELEASE)
    nps64_log("[gpu-test] stop VI=%llu elapsed_s=%.3f limit_reached=%u\n",
        (unsigned long long)core_frames,platform_time()-game_test_started,game_test_limit_reached);
#endif
#ifdef NPS64_HLE_GAME
    hle_continuous=false;hle_frame_ready=false;hle_preview=false;memset(hle_scanouts,0,sizeof(hle_scanouts));hle_display_vi.width=0;
    nps64_hle_geometry_capture_textures(0);
    nps64_hle_geometry_log_detail(1);
    nps64_log("[hle-live] session ended GPU_frames=%llu CPU_fallback=%llu; context reused\n",hle_gpu_frames,hle_cpu_fallbacks);
    hle_gpu_frames=hle_cpu_fallbacks=hle_repeated_frames=hle_incomplete_frames=0;
#endif
    platform_rumble_clear();
    cheat_screen=false;if(nps64_cheat_button)nps64_cheat_button(0);
    nps64_ui_resume();
    if(nps64_draw_distance_set)nps64_draw_distance_set(0,0);distance_supported=false;
    bool saved=save_ram(); retro_unload_game(); nps64_gpu_destroy_context(); retro_deinit(); nps64_gpu_close();if(nps64_game_threads_leave)nps64_game_threads_leave();use_gpu=false; running=false; paused=false; native_borrowed=NULL;native_width=native_height=0;platform_audio_clear();
#ifdef NPS64_GPU_PRESENT_TEST
    gpu_prepared=gpu_fresh=false;
#endif
    nps64_save_cache_reset(&sram_cache);
    notify(!ram_writes_allowed?nps64_tr("Partida original conservada: revisa el registro"):saved?nps64_tr("Partida guardada. Selecciona otro juego"):nps64_tr("No se pudo guardar la partida. Revisa espacio en /data"));
    apply_game_settings(&preferences.defaults);
#ifdef NPS64_HD_UI
    covers_set_paused(false);
#endif
}
static void rect(int x,int y,int w,int h,uint32_t color) {
    uint32_t *fb=platform_framebuffer();
    for(int py=y;py<y+h && py<SCREEN_H;py++) for(int px=x;px<x+w && px<SCREEN_W;px++) if(px>=0 && py>=0) fb[py*SCREEN_W+px]=color;
}
static void game_hud_draw(void) {
    if(!preferences.hud_mode)return;
    if(platform_overlay_begin)platform_overlay_begin(0,12,SCREEN_W,preferences.hud_mode==1?24:44);
    char text[160];
    const char *renderer=use_gpu?"GPU Vulkan":"CPU Angrylion";
#ifdef NPS64_HLE_GAME
    if(hle_continuous)renderer=hle_frame_ready?"Vulkan + ref CPU":"CPU (fallback Vulkan)";
#endif
    double target=av.timing.fps,speed=target>0?100*game_fps/target:0;
    rect(16,12,SCREEN_W-32,preferences.hud_mode==1?24:44,0xff101820);
    snprintf(text,sizeof(text),nps64_tr("FPS %.1f / %.0f | velocidad %.0f%% | CPU %s | %s"),
             game_fps,target,speed,use_jit?"Ari64":"cached",renderer);
    platform_text(24,17,text,0xffeeeeee,1);
    if(preferences.hud_mode==1)return;
    snprintf(text,sizeof(text),nps64_tr("core %.1f ms [RDP %.1f VI %.1f] | dibujo %.1f | flip %.1f ms | video %.1f FPS"),
             perf_core_ms,perf_rdp_ms,perf_vi_ms,perf_draw_ms,perf_flip_ms,video_fps);
    platform_text(24,36,text,0xffadbcd2,1);
}
static const char *hud_label(void) {return preferences.hud_mode==0?nps64_tr("Informacion en juego: oculta"):preferences.hud_mode==1?nps64_tr("Informacion en juego: FPS"):nps64_tr("Informacion en juego: FPS y detalles");}
static void settings_draw(void) {
    char update[160];const char *status=current_message(update,sizeof update);
    char rows[11][128];const char *labels[11];unsigned count=settings_page==2?9:11;
    Nps64GameSettings *g=settings_page==2?&editing_game:&preferences.defaults;
    if(settings_page==2) {
        snprintf(rows[0],128,nps64_tr("Aspecto: %s"),aspect_label(g->aspect));
        snprintf(rows[1],128,nps64_tr("Filtro VI: %s"),g->filtered_vi?nps64_tr("preciso"):nps64_tr("rapido"));
        snprintf(rows[2],128,nps64_tr("Accesorio: %s"),g->controller_pak==0?"Rumble Pak":g->controller_pak==1?"Memory Pak":nps64_tr("ninguno"));
        snprintf(rows[3],128,nps64_tr("Ranura de estado: %u"),g->slot);
        snprintf(rows[4],128,nps64_tr("Resolucion interna: %s"),g->resolution?"2x":nps64_tr("nativa"));
        snprintf(rows[5],128,"%s",nps64_tr("Restablecer ajustes de este juego"));snprintf(rows[6],128,"%s",nps64_tr("Jugar"));snprintf(rows[7],128,"%s",nps64_tr("Trucos"));snprintf(rows[8],128,"%s",nps64_tr("Volver"));
    } else {
        snprintf(rows[0],128,"%s",hud_label());snprintf(rows[1],128,nps64_tr("Tema: %u / 3"),theme+1);
        snprintf(rows[2],128,nps64_tr("Filtro VI predeterminado: %s"),g->filtered_vi?nps64_tr("preciso"):nps64_tr("rapido"));
        snprintf(rows[3],128,nps64_tr("Accesorio predeterminado: %s"),g->controller_pak==0?"Rumble Pak":g->controller_pak==1?"Memory Pak":nps64_tr("ninguno"));
        snprintf(rows[4],128,nps64_tr("Ranura predeterminada: %u"),g->slot);
        snprintf(rows[5],128,nps64_tr("Resolucion predeterminada: %s"),g->resolution?"2x":nps64_tr("nativa"));
        snprintf(rows[6],128,"%s",nps64_tr("Ajustes del juego seleccionado"));
#ifdef NPS64_UPDATES
        snprintf(rows[7],128,"%s",nps64_tr("Buscar actualizaciones"));
#else
        snprintf(rows[7],128,"%s",nps64_tr("Actualizar caratulas"));
#endif
        snprintf(rows[8],128,nps64_tr("Idioma: %s"),nps64_language_name(preferences.language));
        snprintf(rows[9],128,nps64_tr("Distancia de dibujado: %s"),distance_label());
        snprintf(rows[10],128,"%s",nps64_tr("Volver a biblioteca"));
    }
    for(unsigned i=0;i<count;i++)labels[i]=rows[i];
#ifdef NPS64_HD_UI
    library_ui_settings(settings_page==2?nps64_tr("Ajustes del juego"):nps64_tr("Configuracion"),settings_page==2?games[selected].name:nps64_tr("Valores generales; el aspecto se guarda por juego"),labels,count,settings_row,sidebar_focus,sidebar_selected,accent[theme],status);
#else
    platform_text(64,150,settings_page==2?games[selected].name:nps64_tr("CONFIGURACION"),accent[theme],2);
    for(unsigned i=0;i<count;i++){if(i==settings_row)rect(48,195+i*45,1180,40,0xff263b51);platform_text(64,203+i*45,labels[i],i==settings_row?accent[theme]:0xffeeeeee,2);}
    platform_text(64,620,nps64_tr("X / Izq / Der: cambiar | Circulo: volver | Menu 16:9"),accent[theme],1);
    platform_text(64,677,status,accent[theme],1);
#endif
}
static void menu_draw(void) {
#ifdef NPS64_HD_UI
    if(launch_pending){
        library_ui_draw(games,game_count,selected,accent[theme],"","",false,0);
        return;
    }
#endif
#ifdef NPS64_HD_UI
    if(input_test){
#endif
    rect(0,0,SCREEN_W,SCREEN_H,0xff101e30);
    rect(0,0,SCREEN_W,5,accent[theme]);
    platform_text(64,40,"NPS64 by lTunix",accent[theme],4);
    platform_text(64,115,nps64_tr("BIBLIOTECA     |     NINTENDO 64     |     PS4"),0xffadbcd2,2);
#ifdef NPS64_HD_UI
    }
#endif
    if(input_test) {
        platform_text(64,190,nps64_tr("PRUEBA DEL MANDO - acciones de biblioteca suspendidas"),accent[theme],2);
        platform_text(64,245,nps64_tr("X: jugar | Cuadrado: buscar ROMs | Circulo: volver"),0xffeeeeee,2);
        platform_text(64,285,nps64_tr("Options: salir | Triangulo: cerrar esta prueba"),0xffeeeeee,2);
        platform_text(64,325,nps64_tr("En juego: X=A, Cuadrado=B, L2=Z, Options=Start"),0xffeeeeee,2);
        platform_text(64,365,nps64_tr("Stick izquierdo: N64 | Stick derecho: botones C"),0xffeeeeee,2);
        char values[150];
        snprintf(values,sizeof(values),nps64_tr("ScePad: %08x  acciones: %04x  N64: %04x"),pads[0].raw_buttons,pads[0].buttons,pads[0].joy);
        platform_text(64,425,values,accent[theme],2);
        snprintf(values,sizeof(values),nps64_tr("X=%d Circulo=%d Cuadrado=%d Triangulo=%d"),!!(pads[0].buttons&BTN_CONFIRM),!!(pads[0].buttons&BTN_BACK),!!(pads[0].buttons&BTN_SCAN),!!(pads[0].buttons&BTN_HELP));
        platform_text(64,465,values,accent[theme],2);
        snprintf(values,sizeof(values),nps64_tr("Izq: %d %d  Der: %d %d  Conectado: %d"),pads[0].lx,pads[0].ly,pads[0].rx,pads[0].ry,pads[0].connected);
        platform_text(64,505,values,0xffadbcd2,2);
        return;
    }
#ifdef NPS64_HD_UI
    if(settings_page){settings_draw();goto maybe_modal;}
    char update[160], badge[96]="";
#ifdef NPS64_UPDATES
    {
        Nps64UpdaterInfo uinfo;nps64_updater_info(&uinfo);
        if(uinfo.state==NPS64_UPDATER_AVAILABLE)snprintf(badge,sizeof(badge),"%s %s",nps64_tr("Actualizacion disponible"),uinfo.tag);
        else if(uinfo.state==NPS64_UPDATER_READY)snprintf(badge,sizeof(badge),"%s",nps64_tr("Actualizacion lista"));
    }
#endif
    library_ui_draw(games,game_count,selected,accent[theme],current_message(update,sizeof update),badge,sidebar_focus,sidebar_selected);
maybe_modal:
#ifdef NPS64_UPDATES
    {
        Nps64UpdaterInfo uinfo;
        if(update_modal_visible(&uinfo))library_ui_modal(&uinfo,accent[theme]);
    }
#endif
    return;
#endif
    if(settings_page){settings_draw();return;}
    if(!game_count) {
        platform_text(64,235,nps64_tr("No hay ROMs validas. Formatos: .z64 .v64 .n64"),0xffeeeeee,2);
        platform_text(64,280,nps64_tr("Copia tus juegos en /data/NPS64/games"),accent[theme],2);
    }
    size_t first=selected>=8?selected-7:0;
    for(size_t i=first;i<game_count && i<first+9;i++) {
        int y=195+(int)(i-first)*42;
        if(i==selected) rect(48,y-5,1180,36,0xff263b51);
        char label[74]; snprintf(label,sizeof(label),"%s%.67s",i==selected?"> ":"  ",games[i].name);
        platform_text(64,y,label,i==selected?accent[theme]:0xffdee4ed,2);
    }
#ifdef NPS64_UPDATES
    platform_text(64,600,nps64_tr("X: jugar | Cuadrado: ROMs | L1/R1: pagina | L2: actualizaciones"),0xffadbcd2,2);
#else
    platform_text(64,600,nps64_tr("X: jugar | Cuadrado: buscar ROMs | L1/R1: pagina"),0xffadbcd2,2);
#endif
#ifdef NPS64_GPU_GAME_TEST
    platform_text(64,565,nps64_tr("Shaders: generales en GPU + variantes en segundo plano"),accent[theme],1);
#endif
    platform_text(64,633,nps64_tr("L2: configuracion | R2: ajustes del juego | Options: salir"),0xffadbcd2,2);

    char status_update[160];platform_text(64,677,current_message(status_update,sizeof status_update),accent[theme],1);
}
static void pause_draw(void) {
#ifdef NPS64_HD_UI
#ifdef NPS64_UPDATES
    if(platform_overlay_begin){
        Nps64UpdaterInfo uinfo;
        if(update_modal_visible(&uinfo))platform_overlay_begin(0,0,SCREEN_W,SCREEN_H);
        else platform_overlay_begin(272,80,736,576);
    }
#else
    if(platform_overlay_begin)platform_overlay_begin(272,80,736,576);
#endif
#else
    if(platform_overlay_begin)platform_overlay_begin(0,80,SCREEN_W,SCREEN_H-80);
#endif
#ifndef NPS64_HD_UI
    rect(275,95,730,510,0xff101e30); rect(275,95,730,5,accent[theme]);
    platform_text(320,128,nps64_tr("PAUSA"),accent[theme],3);
#endif
    char aspect_row[128];snprintf(aspect_row,sizeof aspect_row,nps64_tr("Aspecto: %s"),aspect_label(aspect_mode));
    char resolution_label[96];snprintf(resolution_label,sizeof(resolution_label),nps64_tr("Resolucion: %s"),resolution_mode?"2x":nps64_tr("nativa"));
    char distance_row[128];snprintf(distance_row,sizeof distance_row,nps64_tr("Distancia de dibujado: %s"),distance_label());
    const char *labels[]={nps64_tr("Continuar"),nps64_tr("Guardar estado"),nps64_tr("Cargar estado"),aspect_row,nps64_tr("Volver a biblioteca"),filtered_vi?nps64_tr("Filtro VI: preciso"):nps64_tr("Filtro VI: rapido")
#ifdef NPS64_UPDATES
        ,nps64_tr("Buscar actualizaciones")
#endif
        ,nps64_tr("Trucos"),resolution_label,hud_label(),controller_pak==0?nps64_tr("Accesorio: Rumble Pak"):controller_pak==1?nps64_tr("Accesorio: Memory Pak"):nps64_tr("Accesorio: ninguno"),distance_row
    };
#ifdef NPS64_HD_UI
    char updates[160]="";
#ifdef NPS64_UPDATES
    nps64_updater_status(updates,sizeof(updates),NULL);
#endif
    library_ui_pause(labels,PAUSE_CHOICES,pause_selected,slot,accent[theme],message,updates);
#ifdef NPS64_UPDATES
    {
        Nps64UpdaterInfo uinfo;
        if(update_modal_visible(&uinfo))library_ui_modal(&uinfo,accent[theme]);
    }
#endif
    return;
#endif
    for(unsigned i=0;i<PAUSE_CHOICES;i++) {
        if(pause_selected==i) rect(310,169+(int)i*(PAUSE_CHOICES>10?28:32),650,33,0xff263b51);
        platform_text(325,175+(int)i*(PAUSE_CHOICES>10?28:32),labels[i],pause_selected==i?accent[theme]:0xffeeeeee,2);
    }
    char text[100]; snprintf(text,sizeof(text),nps64_tr("Ranura: %u / 7  |  Izq/Der: cambiar"),slot);
    platform_text(320,525,text,0xffadbcd2,2);
    platform_text(320,562,message,accent[theme],1);
#ifdef NPS64_UPDATES
    char update[81];nps64_updater_status(update,sizeof(update),NULL);
    platform_text(320,583,update,accent[theme],1);
#endif
}
static void cadence_report(const Nps64CadenceStats *s,const char *phase){
    if(!s->frames)return;
    nps64_log("[cadence] phase=%s source=present_return scope=play_segment frames=%llu slow=%llu slow_pct=%.2f observed_ms=%.3f slow_ms=%.3f excess_ms=%.3f max_ms=%.3f episodes=%llu longest_frames=%llu longest_ms=%.3f active_frames=%llu active_ms=%.3f over_1_5x=%llu over_2x=%llu over50=%llu over100=%llu includes_sleep=1 tolerance_ms=0.5\n",phase,
      (unsigned long long)s->frames,(unsigned long long)s->slow_frames,100.*s->slow_frames/s->frames,s->observed_ms,s->slow_ms,s->excess_ms,s->max_ms,
      (unsigned long long)s->episodes,(unsigned long long)s->longest_frames,s->longest_ms,(unsigned long long)s->active_frames,s->active_ms,
      (unsigned long long)s->over_1_5x,(unsigned long long)s->over_2x,(unsigned long long)s->over50,(unsigned long long)s->over100);
}
int main(void) {
#if defined(__ORBIS__) && defined(NPS64_GPU)
    extern void nps64_boot_trace(const char*);
    nps64_boot_trace("main entered");
#endif
    const char *dirs[]={DATA_ROOT,games_dir,saves_dir,system_dir};
    for(size_t i=0;i<4;i++) { if(mkdir(dirs[i],0777)) { struct stat st; if(stat(dirs[i],&st) || !S_ISDIR(st.st_mode)) { nps64_log("No se puede crear %s\n",dirs[i]); return 1; } } }
#if defined(NPS64_CORE_NEXT) && !defined(NPS64_PUBLIC_RELEASE)
    nps64_log_init(DATA_ROOT "/next-game-test.log");
    crash_capture_ready=nps64_gpu_crashlog_init(DATA_ROOT "/next-game-crash.log");
    nps64_log("NPS64 Mupen64Plus-Next " NPS64_UI_VERSION "; HLE Vulkan; live draw distance; isolated saves\n");
#elif defined(NPS64_PUBLIC_RELEASE)
    nps64_log_init(DATA_ROOT "/nps64.log");
    crash_capture_ready=nps64_gpu_crashlog_init(DATA_ROOT "/vulkan-game-crash.log");
    nps64_log("NPS64 by lTunix " NPS64_VERSION "; Vulkan; synchronous FullSync; audio recovery; no session cap\n");
#elif defined(NPS64_GPU_GAME_TEST)
    nps64_log_init(DATA_ROOT "/vulkan-game-test.log");
    crash_capture_ready=nps64_gpu_crashlog_init(DATA_ROOT "/vulkan-game-crash-00.76.log");
    nps64_log("NPS64 Vulkan Game Test 00.76; compiler worker 8MiB; cached readback; split RDP; transfer profiling; resource guard; session cap disabled; hybrid asynchronous shaders; compact logs; isolated title\n");
#else
    nps64_log_init(DATA_ROOT "/nps64.log");
#endif
#if defined(NPS64_GPU_GAME_TEST)
    nps64_log("[gpu] physical compute probes passed; game workloads still experimental\n");
#elif defined(NPS64_HLE_GAME)
    nps64_log("NPS64 00.76 Ari64 / Angrylion + Vulkan game geometry sequence\n");
#elif defined(NPS64_GPU_EXPERIMENTAL)
    nps64_log("NPS64 00.76 EXPERIMENTAL core 890323d Ari64 / Vulkan color raster\n");
#elif defined(NPS64_GPU) && defined(__ORBIS__)
    nps64_log("NPS64 00.76 core 890323d Ari64 / Vulkan quarantined + Angrylion\n");
#elif defined(NPS64_GPU)
    nps64_log("NPS64 00.76 core 890323d Ari64 / Vulkan + Angrylion\n");
#else
#ifdef NPS64_CPU_RDP_PGO
    nps64_log("NPS64 by lTunix " NPS64_VERSION " CPU ONLY core 890323d Ari64 / Angrylion PGO\n");
#else
    nps64_log("NPS64 by lTunix " NPS64_VERSION " CPU ONLY core 890323d Ari64 / Angrylion\n");
#endif
#endif
    nps64_settings_load(CONFIG_PATH,&preferences);nps64_language_set(preferences.language);theme=preferences.theme;apply_game_settings(&preferences.defaults);
    FILE *diag=fopen(DIAGNOSTICS_PATH,"r");
    if(diag) {
        char format[20]; unsigned workers,hle=1,cpu=1,filter=filtered_vi,gpu=1;
        if(fscanf(diag,"%19s %u %u %u %u %u",format,&workers,&hle,&cpu,&filter,&gpu)>=2 && (workers<=8) && hle<=1 && cpu<=1 && filter<=1 && gpu<=1) {
            if(!strcmp(format,"NPS64DIAG1") || !strcmp(format,"NPS64DIAG2") || !strcmp(format,"NPS64DIAG3") || !strcmp(format,"NPS64DIAG4") || !strcmp(format,"NPS64DIAG5")) {
                diagnostic_workers=workers;diagnostic_hle=hle!=0;requested_cpu=cpu;filtered_vi=filter!=0;requested_gpu=gpu;
                nps64_log("[diag] diagnostics.cfg override: workers=%u\n",workers);
            }
        }
        fclose(diag);
    }
#ifndef __ORBIS__
    /* Host benchmark only; console profile remains explicit and reproducible. */
    const char *gpu=getenv("BENCH_GPU");if(gpu)requested_gpu=strcmp(gpu,"off")!=0;
    const char *rsp=getenv("BENCH_RSP"); if(rsp) diagnostic_hle=!strcmp(rsp,"hle");
    const char *cpu=getenv("BENCH_CPU");if(cpu)requested_cpu=!strcmp(cpu,"jit");
    const char *filter=getenv("BENCH_VI");if(filter)filtered_vi=strcmp(filter,"fast")!=0;
#endif
#ifdef NPS64_HLE_GAME
    diagnostic_hle=true; /* The geometry observer requires the HLE walker. */
#endif
#if (defined(__ORBIS__) && !defined(NPS64_GPU_EXPERIMENTAL) && !defined(NPS64_GPU_GAME_TEST)) || defined(NPS64_TEST_GPU_QUARANTINE)
    /* GPU hangs affect the whole console. Ignore old GPU requests until the
       GNM compute path has been verified on hardware. */
    requested_gpu=0;
#ifdef NPS64_HLE_GAME
    nps64_log("[gpu] graphics Vulkan available for continuous game mode; Angrylion reference retained\n");
#elif defined(NPS64_GPU)
    nps64_log("[gpu] PS4 Vulkan quarantined after system freeze; using CPU Angrylion\n");
#endif
#endif
#if !defined(NPS64_GPU) && !defined(NPS64_HLE_GAME)
    requested_gpu=0;
    nps64_log("[renderer] CPU Angrylion; Vulkan not included\n");
#endif
    preferences.defaults.filtered_vi=filtered_vi;
    nps64_log("[diag] cpu_requested=%u rsp=%s workers=%u vi=%s\n",requested_cpu,diagnostic_hle?"hle":"cxd4",diagnostic_workers,filtered_vi?"filtered":"fast");
#ifdef __ORBIS__
    extern const char *ps4rt_heap_source(void);
    extern size_t ps4rt_heap_size(void),ps4rt_direct_available(void),ps4rt_flexible_available(void);
    nps64_log("[heap] source=%s size=%zu direct_available=%zu flexible_available=%zu\n",ps4rt_heap_source(),ps4rt_heap_size(),ps4rt_direct_available(),ps4rt_flexible_available());
#endif
#if defined(__ORBIS__) && defined(NPS64_GPU)
    nps64_boot_trace("frontend log/config ready; platform init begin");
#endif
    if(!platform_init()) { nps64_log("Error inicializando PS4\n"); free(native_frame); return 1; }
#if defined(NPS64_HLE_GAME) && defined(__ORBIS__)
    nps64_gpu_static_init();
    setenv("RADV_PS4_SERIAL_SUBMIT","1",1);
#endif
#if defined(__ORBIS__) && defined(NPS64_GPU)
    nps64_boot_trace("platform init complete");
#endif
    if(retro_api_version()!=RETRO_API_VERSION) { notify(nps64_tr("ABI libretro incompatible")); platform_shutdown(); free(native_frame); return 1; }
    retro_set_environment(environment); retro_set_video_refresh(video_refresh);
#ifdef NPS64_CORE_NEXT
    {
        struct retro_system_info core_info;
        retro_get_system_info(&core_info);
        nps64_log("[core] name=%s version=%s rsp=%s migration_test=1\n",core_info.library_name,core_info.library_version,
#ifdef NPS64_NEXT_HLE
                  "HLE with paraLLEl-RSP fallback"
#else
                  "paraLLEl-RSP"
#endif
                  );
    }
#endif
    retro_set_audio_sample(audio_sample); retro_set_audio_sample_batch(audio_batch);
    retro_set_input_poll(input_poll); retro_set_input_state(input_state);
    game_count=library_scan(games_dir,games,512);
    snprintf(message,sizeof(message),nps64_tr("%zu ROMs encontradas. Selecciona un juego"),game_count);
    nps64_log("[library] startup count=%zu\n",game_count);
#ifdef NPS64_UPDATES
    nps64_updater_set_confirm_mode(true);
    nps64_updater_init();
#endif
#ifdef NPS64_HD_UI
    library_ui_init();
#endif
    uint32_t previous=0; bool connected[4]={false}; double repeat_at=0,deadline=platform_time();
    double perf_since=platform_time(),poll_sum=0,core_sum=0,draw_sum=0,flip_sum=0,gpu_sum=0;
    double rdp_sum=0,vi_sum=0,pace_sum=0,pace_overshoot_sum=0,fullsync_sum=0,hle_sum=0;
    unsigned hle_calls=0;
    unsigned fullsync_calls=0;
    unsigned late_frames=0,pace_clamps=0;
    double core_peak=0,rdp_peak=0;
    unsigned perf_samples=0;uint64_t perf_core_frames=core_frames,perf_video_frames=video_frames;bool perf_game=false;
    Nps64FrameStats work_stats={0},core_stats={0};
    Nps64CadenceStats cadence={0};double previous_present=0;
    while(!quit_requested) {
        double loop_start=platform_time(),core_elapsed=0,gpu_elapsed=0;
        platform_poll(pads); uint32_t held=pads[0].buttons,pressed=held&~previous; previous=held;
#ifdef NPS64_FRAME_CAPTURE_TEST
        static bool capture_chord;
        bool capture_held=(held&(BTN_UPDATE|BTN_GAME_SETTINGS|BTN_HELP))==(BTN_UPDATE|BTN_GAME_SETTINGS|BTN_HELP);
        if(running && capture_held && !capture_chord) {
            bool armed=nps64_frame_capture_arm(DATA_ROOT "/frame-captures",current.key,SCREEN_W,SCREEN_H,"L2+R2+Triangle");
            notify(armed?"Captura preparada: 16 cuadros. Reanuda si esta en pausa.":"Captura ocupada o sin memoria. Consulta el log.");
        }
        capture_chord=capture_held;
        if(capture_held){held&=~(BTN_UPDATE|BTN_GAME_SETTINGS|BTN_HELP);pressed&=~(BTN_UPDATE|BTN_GAME_SETTINGS|BTN_HELP);pads[0].joy=0;}
        int capture_result=nps64_frame_capture_result();
        if(capture_result)notify(capture_result>0?"Capturas guardadas. Comparte los logs.":"Error guardando capturas. Consulta el log.");
#endif
        double poll_elapsed=platform_time()-loop_start;
        if(pressed) nps64_log("[input] raw=%08x pressed=%04x running=%d paused=%d test=%d\n",pads[0].raw_buttons,pressed,running,paused,input_test);
        double now=platform_time();
        double draw_start=now;
        if((held&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)) && now>=repeat_at) { pressed|=held&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT); repeat_at=now+0.16; }
        if(!(held&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT))) repeat_at=now+0.3;
        if(cheat_screen){cheats_input(pressed);if(cheat_screen){cheats_draw();goto present_frame;}pressed=0;}
        if(!running) {
#ifdef NPS64_HD_UI
            if(launch_pending){
                if(pressed&(BTN_BACK|BTN_EXIT)){
                    if(platform_ui_sound)platform_ui_sound(false);
                    launch_pending=false;library_ui_launch(-1);
                    if(pressed&BTN_EXIT)quit_requested=true;
                    menu_draw();goto present_frame;
                }
                float progress=(float)((now-launch_started)/LIBRARY_LAUNCH_SECONDS);
                if(!launch_sound_played&&progress<1&&(now-launch_started)>=NPS64_LIBRARY_INSERT_END){
                    launch_sound_played=true;if(platform_ui_sound)platform_ui_sound(true);
                    nps64_log("[ui-audio] insertion trigger elapsed=%.3f\n",now-launch_started);
                }
                library_ui_launch(fminf(progress,1));
                menu_draw();
                if(progress<1)goto present_frame;
                /* Keep the loading present black; ROM errors return to browsing. */
                start_game();launch_pending=false;library_ui_launch(-1);
                previous=pads[0].buttons;repeat_at=platform_time()+.3;
                if(!running){menu_draw();goto present_frame;}
                pressed=held=0;pads[0].joy=0;goto game_frame;
            }
#endif
#ifdef NPS64_UPDATES
            if(update_modal_handle(pressed)){menu_draw();goto present_frame;}
#endif
            bool was_testing=input_test;
            if(pressed&BTN_HELP) input_test=!input_test;
            if(was_testing && (pressed&BTN_BACK)) input_test=false;
            if(was_testing || input_test) { menu_draw(); goto present_frame; }
            if(pressed&BTN_UPDATE){settings_page=1;settings_row=0;sidebar_selected=1;sidebar_focus=false;menu_draw();goto present_frame;}
            if(pressed&BTN_GAME_SETTINGS){open_game_settings();menu_draw();goto present_frame;}
            if(sidebar_focus) {
                if(pressed&(BTN_UP|BTN_DOWN))sidebar_selected^=1;
                if(pressed&(BTN_CONFIRM|BTN_RIGHT)){settings_page=sidebar_selected;settings_row=0;sidebar_focus=false;}
                if(pressed&BTN_BACK)sidebar_focus=false;
                if(pressed&BTN_EXIT)quit_requested=true;
                menu_draw();goto present_frame;
            }
            if(settings_page) {
                unsigned count=settings_page==2?9:11;
                if(pressed&BTN_UP)settings_row=(settings_row+count-1)%count;
                if(pressed&BTN_DOWN)settings_row=(settings_row+1)%count;
                if(pressed&BTN_BACK){settings_page=0;sidebar_selected=0;}
                else if(pressed&(BTN_CONFIRM|BTN_LEFT|BTN_RIGHT)) {
                    unsigned delta=(pressed&BTN_LEFT)?7:1;
                    if(settings_page==2) {
                        if(settings_row==0)editing_game.aspect=aspect_cycle(editing_game.aspect,(pressed&BTN_LEFT)!=0,editing_wide_profile!=NULL);
                        if(settings_row==1)editing_game.filtered_vi=!editing_game.filtered_vi;
                        if(settings_row==2)editing_game.controller_pak=(editing_game.controller_pak+((pressed&BTN_LEFT)?2:1))%3;
                        if(settings_row==3)editing_game.slot=(editing_game.slot+delta)%8;
                        if(settings_row==4)editing_game.resolution^=1;
                        if(settings_row<5 && !nps64_game_settings_save(GAME_SETTINGS_DIR,games[selected].key,&editing_game))notify(nps64_tr("No se pudo guardar ajuste del juego"));
                        if((pressed&BTN_CONFIRM)&&settings_row==5){if(nps64_game_settings_reset(GAME_SETTINGS_DIR,games[selected].key))nps64_game_settings_load(GAME_SETTINGS_DIR,games[selected].key,&preferences.defaults,&editing_game);else notify(nps64_tr("No se pudo restablecer"));}
                        if((pressed&BTN_CONFIRM)&&settings_row==6)request_game_start();
                        if((pressed&BTN_CONFIRM)&&settings_row==7)open_cheats();
                        if((pressed&BTN_CONFIRM)&&settings_row==8){settings_page=0;sidebar_selected=0;}
                    } else {
                        if(settings_row==0)preferences.hud_mode=(preferences.hud_mode+((pressed&BTN_LEFT)?2:1))%3;
                        if(settings_row==1)theme=(theme+((pressed&BTN_LEFT)?2:1))%3;
                        if(settings_row==2)preferences.defaults.filtered_vi=!preferences.defaults.filtered_vi;
                        if(settings_row==3)preferences.defaults.controller_pak=(preferences.defaults.controller_pak+((pressed&BTN_LEFT)?2:1))%3;
                        if(settings_row==4)preferences.defaults.slot=(preferences.defaults.slot+delta)%8;
                        if(settings_row==5)preferences.defaults.resolution^=1;
                        if(settings_row<6){config_save();apply_game_settings(&preferences.defaults);}
                        if((pressed&BTN_CONFIRM)&&settings_row==6)open_game_settings();
#ifdef NPS64_UPDATES
                        if((pressed&BTN_CONFIRM)&&settings_row==7)request_updates();
#elif defined(NPS64_HD_UI)
                        if((pressed&BTN_CONFIRM)&&settings_row==7){covers_refresh();notify(nps64_tr("Caratulas actualizadas"));}
#endif
                        if(settings_row==8){preferences.language=(preferences.language+((pressed&BTN_LEFT)?NPS64_LANGUAGE_COUNT-1:1))%NPS64_LANGUAGE_COUNT;nps64_language_set(preferences.language);config_save();notify(nps64_tr("Idioma cambiado"));}
                        if(settings_row==9)distance_change();
                        if((pressed&BTN_CONFIRM)&&settings_row==10){settings_page=0;sidebar_selected=0;}
                    }
                }
                if(pressed&BTN_EXIT)quit_requested=true;
                if(!running)menu_draw();goto present_frame;
            }
#ifdef NPS64_HD_UI
            if(game_count && (pressed&(BTN_UP|BTN_LEFT))) selected=(selected+game_count-1)%game_count;
            if(game_count && (pressed&(BTN_DOWN|BTN_RIGHT))) selected=(selected+1)%game_count;
            if(game_count && (pressed&BTN_PREV)) selected=selected>=5?selected-5:0;
            if(game_count && (pressed&BTN_NEXT)) selected=selected+5<game_count?selected+5:game_count-1;
#else
            if(pressed&BTN_LEFT){sidebar_focus=true;sidebar_selected=0;menu_draw();goto present_frame;}
            if(game_count && (pressed&BTN_UP)) selected=(selected+game_count-1)%game_count;
            if(game_count && (pressed&BTN_DOWN)) selected=(selected+1)%game_count;
            if(game_count && (pressed&BTN_PREV)) selected=selected>=6?selected-6:0;
            if(game_count && (pressed&BTN_NEXT)) selected=selected+6<game_count?selected+6:game_count-1;
#endif
#ifdef NPS64_UPDATES
            if(pressed&BTN_UPDATE) request_updates();
#endif
            if(pressed&BTN_SCAN) {
#ifdef NPS64_HD_UI
                covers_refresh();
#endif
                game_count=library_scan(games_dir,games,512); selected=0;
                char text[160]; snprintf(text,sizeof(text),nps64_tr("Biblioteca actualizada: %zu ROMs. Selecciona un juego"),game_count); notify(text);
            }

            if((pressed&BTN_CONFIRM) && game_count) request_game_start();
            if(pressed&BTN_BACK) notify(nps64_tr("Ya estas en la biblioteca. X: abrir | Cuadrado: buscar"));
            if(pressed&BTN_EXIT) quit_requested=true;
            if(!running) menu_draw();
        }
#ifdef NPS64_HD_UI
    game_frame:
#endif
        if(running) {
#ifdef NPS64_HLE_GAME
            if(hle_preview) {
                hle_preview_draw(0);
                if(pressed&BTN_BACK)hle_preview=false;
                goto present_frame;
            }
            bool snapshot_requested=false;
#ifndef __ORBIS__
            snapshot_requested=getenv("BENCH_HLE_PREVIEW")!=NULL&&getenv("BENCH_HLE_LIVE")==NULL;
#endif
            if(paused&&(pressed&BTN_HELP)&&!snapshot_requested){
                if(hle_renderer_failed)notify("Vulkan fallo; reinicia la app para reintentar");
                else{
                    hle_continuous=!hle_continuous;hle_frame_ready=false;paused=false;memset(hle_scanouts,0,sizeof(hle_scanouts));hle_display_vi.width=0;
                    platform_audio_clear();
                    nps64_log("[hle-live] mode=%s; audio and controls active; CPU reference retained\n",hle_continuous?"Vulkan":"CPU");
                    notify(hle_continuous?"Vulkan continuo activo (referencia CPU incluida)":"Renderer CPU activo");
                }
            }
            if(paused&&(pressed&BTN_HELP)&&snapshot_requested) {
                if(hle_preview_used)notify("La prueba Vulkan se permite una vez por inicio de la app");
                else {
                    if(!nps64_log_ok()){nps64_log_close();nps64_log_init(DATA_ROOT "/hle-error.log");}
                    notify("Preparando secuencia de geometria Vulkan...");
                    game_video_draw();game_hud_draw();platform_present();
                    nps64_hle_sequence_active=true;
                    HleSceneFrame first={0};
                    int status=hle_sequence_next(0,&first,NULL);
                    if(status==1){
                        hle_preview_used=true;
                        HleSequence sequence={.next=hle_sequence_next,.present=hle_sequence_present,.context=&first,.frames=64};
                        status=nps64_hle_scene_sequence(&sequence,hle_pixels);
                    }else status=2;
                    nps64_hle_sequence_active=false;
                    if(status&&!nps64_log_ok()){nps64_log_close();nps64_log_init(DATA_ROOT "/hle-error.log");}
                    nps64_log("[hle-game] snapshot returned=%d\n",status);
                    if(!status)hle_preview=true;
                    else if(status==2)notify("Sin geometria tras 6 VI. Puedes reintentar en otra escena.");
                    else notify("Fallo Vulkan; detalle en /data/NPS64/nps64.log o hle-error.log");
                }
            }
#endif
            for(unsigned i=0;i<4;i++) if(connected[i]!=pads[i].connected) { connected[i]=pads[i].connected; retro_set_controller_port_device(i,connected[i]?RETRO_DEVICE_JOYPAD:RETRO_DEVICE_NONE); }
            if(pressed&BTN_PAUSE) { paused=!paused; pause_selected=0; platform_audio_clear(); if(paused) platform_rumble_clear(); }
            if(paused) {
#ifdef NPS64_UPDATES
                if(update_modal_handle(pressed))pressed=0;
#endif
                if(pressed&BTN_UP) pause_selected=(pause_selected+PAUSE_CHOICES-1)%PAUSE_CHOICES;
                if(pressed&BTN_DOWN) pause_selected=(pause_selected+1)%PAUSE_CHOICES;
                if((pressed&BTN_LEFT)&&pause_selected!=PAUSE_BASE_CHOICES-3&&pause_selected!=PAUSE_BASE_CHOICES-4&&pause_selected!=3&&pause_selected!=PAUSE_CHOICES-1) {slot=(slot+7)%8;game_config_save();}
                if((pressed&BTN_RIGHT)&&pause_selected!=PAUSE_BASE_CHOICES-3&&pause_selected!=PAUSE_BASE_CHOICES-4&&pause_selected!=3&&pause_selected!=PAUSE_CHOICES-1) {slot=(slot+1)%8;game_config_save();}
                if(pause_selected==3&&(pressed&(BTN_LEFT|BTN_RIGHT)))aspect_change((pressed&BTN_LEFT)!=0);
                if(pause_selected==PAUSE_CHOICES-1&&(pressed&(BTN_CONFIRM|BTN_LEFT|BTN_RIGHT)))distance_change();
                if(pressed&BTN_BACK) paused=false;
                if(pause_selected==PAUSE_BASE_CHOICES-3 && (pressed&(BTN_CONFIRM|BTN_LEFT|BTN_RIGHT))) {
                    resolution_change();
                }
                if(pressed&BTN_CONFIRM) {
                    if(pause_selected==PAUSE_BASE_CHOICES-4)open_cheats();
                    else if(pause_selected==PAUSE_BASE_CHOICES-1) {controller_pak=(controller_pak+1)%3;options_dirty=true;platform_rumble_clear();game_config_save();notify(nps64_tr("Accesorio cambiado para los cuatro mandos"));}
                    else if(pause_selected==PAUSE_BASE_CHOICES-2){preferences.hud_mode=(preferences.hud_mode+1)%3;config_save();}
                    else if(pause_selected==0) paused=false;
                    else if(pause_selected==1) state_action(false);
                    else if(pause_selected==2) state_action(true);
                    else if(pause_selected==3) { aspect_change(false); }
                    else if(pause_selected==4) stop_game();
                    else if(pause_selected==5) {filtered_vi=!filtered_vi;options_dirty=true;game_config_save();notify(filtered_vi?nps64_tr("Imagen precisa"):nps64_tr("Imagen rapida: filtro VI desactivado"));}
#ifdef NPS64_UPDATES
                    else if(pause_selected==6) request_updates();
#endif
                }
            }
#if defined(NPS64_GPU_GAME_TEST) && !defined(NPS64_PUBLIC_RELEASE)
            /* Wall-clock cap per load. Manual resume cannot bypass an expired cap. */
            if(running && game_test_wall_limit>0 && !game_test_limit_reached && platform_time()-game_test_started>=game_test_wall_limit) {
                game_test_limit_reached=true;paused=true;pause_selected=4;platform_audio_clear();
                nps64_log("[gpu-test] LIMIT reached elapsed_s=%.3f VI=%llu; no further retro_run until another load\n",
                    platform_time()-game_test_started,(unsigned long long)core_frames);
                notify(nps64_tr("Sesion de prueba terminada. Comparte los logs."));
            }
            if(running && game_test_limit_reached)paused=true;
#endif
            if(running && !paused) {
                if(core_frames<3 || (use_gpu && getenv("NPS64_GPU_API_TRACE"))) nps64_log("[run] frame=%llu begin\n",(unsigned long long)core_frames);
                if(nps64_cheat_button)nps64_cheat_button((held&BTN_GAME_SETTINGS)!=0);
                double core_start=platform_time();
#ifdef NPS64_HLE_GAME
                int defer_vi=hle_continuous&&native_width&&native_height;
#ifndef __ORBIS__
                if(getenv("NPS64_COMPARE_DIR")||getenv("NPS64_HLE_CPU_VI"))defer_vi=0;
#endif
                nps64_hle_vi_defer_enable(defer_vi);
                nps64_hle_geometry_capture_textures(hle_continuous);
                nps64_hle_geometry_begin();
#endif
                distance_apply();retro_run();
                core_elapsed=platform_time()-core_start;
                if(core_frames<3 || (use_gpu && getenv("NPS64_GPU_API_TRACE"))) nps64_log("[run] frame=%llu end video=%d\n",(unsigned long long)core_frames,first_video);
                core_frames++;

#ifdef NPS64_HLE_GAME
                if(hle_continuous&&!core_shutdown){double gpu_start=platform_time();hle_game_frame();gpu_elapsed=platform_time()-gpu_start;}
                int vi_finish=nps64_hle_cpu_vi_finish(!hle_continuous||!hle_frame_ready);
                if(vi_finish==2)video_frames++; /* GPU supplied this VI instead. */
                if(vi_finish==1||vi_finish==2){
                    uint64_t deferred,resolved;nps64_hle_cpu_vi_stats(&deferred,&resolved);
                    if(deferred==1||deferred%120==0||vi_finish==1)nps64_log("[hle-live] CPU VI deferred=%llu fallback_resolved=%llu\n",(unsigned long long)deferred,(unsigned long long)resolved);
                }
#ifndef __ORBIS__
                if(getenv("NPS64_HLE_FRAME_HASHES")&&hle_continuous){
                    const unsigned char *data=hle_frame_ready?hle_pixels:native_video_pixels();
                    size_t bytes=hle_frame_ready?sizeof(hle_pixels):(size_t)native_width*native_height*(native_format==RETRO_PIXEL_FORMAT_XRGB8888?4:2);
                    uint64_t hash=1469598103934665603ull;
                    for(size_t i=0;data&&i<bytes;i++){hash^=data[i];hash*=1099511628211ull;}
                    nps64_log("[hle-hash] frame=%llu GPU=%u bytes=%zu value=%016llx\n",(unsigned long long)core_frames,hle_frame_ready?1:0,bytes,(unsigned long long)hash);
                }
#endif
                nps64_hle_geometry_capture_textures(0);
#endif
                if(now-last_autosave>30) {
                    double save_started=platform_time();bool save_ok=save_ram();last_autosave=now;
                    nps64_log("[autosave] frame=%llu elapsed_ms=%.3f ok=%u wrote=%u\n",(unsigned long long)core_frames,1000*(platform_time()-save_started),save_ok!=0,sram_wrote!=0);
                }
            }
        if(running) {
#ifdef NPS64_HLE_GAME
                if(hle_continuous&&hle_frame_ready)hle_game_draw();else game_video_draw();
#else
                game_video_draw();
#endif
#ifdef NPS64_FRAME_CAPTURE_TEST
                if(!paused && !cheat_screen && visible_video)nps64_frame_capture_before(platform_framebuffer(),core_frames,video_frames,native_width,native_height,resolution_mode?2u:1u);
#endif
                game_hud_draw();
                if(cheat_screen)cheats_draw();
                else if(paused) pause_draw();
#ifdef NPS64_HLE_GAME
                if(paused)platform_text(32,680,hle_continuous?"Triangulo: volver a CPU y continuar":"Triangulo: activar Vulkan continuo y continuar",0xffffffff,1);
#endif
                else {
                    if(!visible_video) {
                    if(platform_overlay_begin)platform_overlay_begin(0,677,SCREEN_W,32);
                    char boot[160];snprintf(boot,sizeof(boot),nps64_tr("Arrancando: frame %llu | %.1f FPS | log %s"),(unsigned long long)core_frames,ui_fps,nps64_log_ok()?"OK":"ERROR");
                    platform_text(64,677,boot,accent[theme],1);
                    }
                }
            }
            else menu_draw();
            if(core_shutdown && running) stop_game();
        }
present_frame:
        ; bool measuring_game=running && !paused;
        if(perf_game!=measuring_game || core_frames<perf_core_frames || video_frames<perf_video_frames) {
            cadence_report(&cadence,"play_end");nps64_cadence_reset(&cadence);previous_present=0;
            Nps64GpuPerf discarded;nps64_gpu_perf_take(&discarded);
            nps64_frame_stats_reset(&work_stats);nps64_frame_stats_reset(&core_stats);
            perf_since=platform_time();poll_sum=core_sum=draw_sum=flip_sum=gpu_sum=0;perf_samples=0;rdp_sum=vi_sum=pace_sum=pace_overshoot_sum=fullsync_sum=0;fullsync_calls=0;hle_sum=0;hle_calls=0;late_frames=0;pace_clamps=0;core_peak=rdp_peak=0;
            perf_core_frames=core_frames;perf_video_frames=video_frames;perf_game=measuring_game;
        }
        double draw_elapsed=platform_time()-draw_start-core_elapsed;
        double flip_start=platform_time();
#if defined(NPS64_FRAME_CAPTURE_TEST) && !defined(__ORBIS__)
        nps64_frame_capture_after(platform_framebuffer());
#endif
        if(!nps64_ui_present()){notify(nps64_tr("Error presentando imagen"));break;}
        if(!platform_present()) { notify(nps64_tr("Error presentando imagen")); break; }
        double presented_at=platform_time();
        if(measuring_game){
            if(previous_present>0 && av.timing.fps>1){
                uint64_t run_frames=cadence.active_frames;
                double run_ms=cadence.active_ms,run_max=cadence.active_max_ms,run_excess=cadence.active_excess_ms;
                double interval=presented_at-previous_present;
                nps64_cadence_add(&cadence,interval,1./av.timing.fps);
                if(run_frames && !cadence.active_frames && run_ms>=1500./av.timing.fps)
                    nps64_log("[stutter] first_frame=%llu last_frame=%llu frames=%llu end_s=%.6f duration_ms=%.3f max_ms=%.3f excess_ms=%.3f target_ms=%.3f\n",(unsigned long long)(core_frames-run_frames),(unsigned long long)(core_frames-1),(unsigned long long)run_frames,(cadence.observed_ms-interval*1000)/1000,run_ms,run_max,run_excess,1000./av.timing.fps);
            }
            previous_present=presented_at;
        }
#ifdef NPS64_HLE_GAME
        if(hle_preview&&!hle_preview_displayed){nps64_log("[hle-game] result screen presented\n");hle_preview_displayed=true;}
#endif
        double rdp_time,vi_time;nps64_core_perf_take(&rdp_time,&vi_time);
        if(use_gpu && nps64_parallel_perf_take){double sync;unsigned calls;nps64_parallel_perf_take(&rdp_time,&vi_time,&sync,&calls);fullsync_sum+=sync;fullsync_calls+=calls;}
        if(nps64_hle_cpu_perf_take){double hle;unsigned calls;nps64_hle_cpu_perf_take(&hle,&calls);hle_sum+=hle;hle_calls+=calls;}
        rdp_sum+=rdp_time;vi_sum+=vi_time;
        if(core_elapsed>core_peak)core_peak=core_elapsed;
        if(rdp_time>rdp_peak)rdp_peak=rdp_time;
        gpu_sum+=gpu_elapsed;poll_sum+=poll_elapsed;core_sum+=core_elapsed;draw_sum+=draw_elapsed;flip_sum+=platform_time()-flip_start;perf_samples++;
        if(measuring_game) {
            nps64_frame_stats_add(&work_stats,platform_time()-loop_start);
            nps64_frame_stats_add(&core_stats,core_elapsed);
        }
        double perf_elapsed=platform_time()-perf_since;
        if(perf_elapsed>=1) {
            ui_fps=perf_samples/perf_elapsed;
            game_fps=(core_frames-perf_core_frames)/perf_elapsed;video_fps=(video_frames-perf_video_frames)/perf_elapsed;
            perf_poll_ms=1000*poll_sum/perf_samples;perf_core_ms=1000*core_sum/perf_samples;
            perf_rdp_ms=1000*rdp_sum/perf_samples;perf_vi_ms=1000*vi_sum/perf_samples;
            perf_gpu_ms=1000*gpu_sum/perf_samples;perf_draw_ms=1000*draw_sum/perf_samples;perf_flip_ms=1000*flip_sum/perf_samples;
            nps64_log("[perf] state=%s fps=%.2f vi_fps=%.2f video_fps=%.2f target=%.2f speed_pct=%.1f cpu=%s workers=%u requested_workers=%u vi_mode=%s rdp_ms=%.3f vi_ms=%.3f poll_ms=%.3f core_ms=%.3f draw_ms=%.3f flip_ms=%.3f gpu_ms=%.3f pace_ms=%.3f sleep_over_ms=%.3f late=%u frames=%llu video=%d visible=%d\n",running?(paused?"pause":"game"):"library",ui_fps,game_fps,video_fps,av.timing.fps,av.timing.fps>0?100*game_fps/av.timing.fps:0,use_jit?"Ari64":"cached",nps64_core_workers(),diagnostic_workers,filtered_vi?"filtered":"fast",perf_rdp_ms,perf_vi_ms,perf_poll_ms,perf_core_ms,perf_draw_ms,perf_flip_ms,perf_gpu_ms,1000*pace_sum/perf_samples,1000*pace_overshoot_sum/perf_samples,late_frames,(unsigned long long)core_frames,first_video,visible_video);
            if(use_gpu && nps64_parallel_perf_take)nps64_log("[rdp-times] list_ms=%.3f vi_ms=%.3f fullsync_ms=%.3f fullsync_calls=%u list_includes_fullsync=1 vi_includes_readback=1\n",1000*rdp_sum/perf_samples,1000*vi_sum/perf_samples,1000*fullsync_sum/perf_samples,fullsync_calls);
            if(nps64_hle_detail_take){double vertex,triangle;unsigned vs,ts;nps64_hle_detail_take(&vertex,&triangle,&vs,&ts);
                nps64_log("[hle-detail] vertex_ms=%.3f triangle_ms=%.3f vertex_samples=%u triangle_samples=%u strides=32,128 sampled_wall_estimate=1 excludes_backend_wait=1 clock=platform_tsc timer_overhead_corrected=1 jittered=1\n",1000*vertex/perf_samples,1000*triangle/perf_samples,vs,ts);}
            if(hle_calls){double other=core_sum-hle_sum-vi_sum;nps64_log("[hle-cpu] task_ms=%.3f calls=%u core_other_est_ms=%.3f task_includes_rdp_wait=1 includes_streaming_slices=1 stream_fallbacks=%u\n",1000*hle_sum/perf_samples,hle_calls,1000*(other>0?other:0)/perf_samples,nps64_hle_stream_fallback_take?nps64_hle_stream_fallback_take():0);}
#ifdef NPS64_NEXT_HLE
            {
                double rsp,fallback;unsigned tasks,forwards;
                nps64_next_rsp_perf_take(&rsp,&fallback,&tasks,&forwards);
#ifdef NPS64_NEXT_GEOMETRY_FAST
                uint64_t direct_triangles,culled_triangles;
                nps64_next_geometry_take(&direct_triangles,&culled_triangles);
                nps64_log("[next-geometry] direct_triangles=%llu culled=%llu exact_rsp_writer=1\n",(unsigned long long)direct_triangles,(unsigned long long)culled_triangles);
#endif
                double other=core_sum-rsp-vi_sum;
                nps64_log("[next-rsp] wall_ms=%.3f fallback_ms=%.3f core_other_est_ms=%.3f tasks=%u fallback_tasks=%u includes_rdp_wait=1 fallback_is_subset=1\n",1000*rsp/perf_samples,1000*fallback/perf_samples,1000*(other>0?other:0)/perf_samples,tasks,forwards);
            }
#endif
            if(use_gpu && nps64_parallel_stage_log)nps64_parallel_stage_log();
            if(use_gpu && nps64_parallel_flush_log)nps64_parallel_flush_log();
            if(use_gpu && nps64_parallel_active_rows_log)nps64_parallel_active_rows_log();
            if(use_gpu && nps64_parallel_batch_tuning_log)nps64_parallel_batch_tuning_log();
            nps64_log("[log-queue] async=%u dropped=%u\n",nps64_log_async()!=0,nps64_log_dropped());
            nps64_log("[pacing] debt_clamps=%u core_peak_ms=%.3f rdp_peak_ms=%.3f\n",pace_clamps,1000*core_peak,1000*rdp_peak);
            Nps64GpuPerf transfer;nps64_gpu_perf_take(&transfer);
            if(transfer.compositions){double scale=1000.0/perf_samples;
                nps64_log("[gpu-present-times] loops=%u compositions=%llu acquire_ms=%.3f record_ms=%.3f submit_ms=%.3f fence_wait_ms=%.3f cpu_copy_ms=%.3f units=wall_ms_per_loop\n",perf_samples,(unsigned long long)transfer.compositions,scale*transfer.compose_acquire_seconds,scale*transfer.compose_record_seconds,scale*transfer.compose_submit_seconds,scale*transfer.compose_wait_seconds,scale*transfer.compose_copy_seconds);
            }
            if(transfer.readbacks) {
                double scale=1000.0/perf_samples;
                nps64_log("[vulkan-times] loops=%u readbacks=%llu record_ms=%.3f submit_ms=%.3f fence_wait_ms=%.3f invalidate_ms=%.3f readback_ms=%.3f snapshot_ms=%.3f core_other_ms=%.3f units=wall_ms_per_loop\n",
                    perf_samples,(unsigned long long)transfer.readbacks,scale*transfer.record_seconds,
                    scale*transfer.submit_seconds,scale*transfer.wait_seconds,scale*transfer.invalidate_seconds,
                    scale*transfer.total_seconds,scale*transfer.snapshot_seconds,
                    scale*(core_sum-transfer.total_seconds-transfer.snapshot_seconds));
            }
            cadence_report(&cadence,"interval");
            if(work_stats.count) {
                nps64_log("[frame-times] samples=%u native=%ux%u work_mean_ms=%.3f work_p50_upper_ms=%.3f work_p95_upper_ms=%.3f work_p99_upper_ms=%.3f work_max_ms=%.3f core_p95_upper_ms=%.3f bucket_ms=0.25 excludes_sleep=1\n",work_stats.count,native_width,native_height,work_stats.sum_ms/work_stats.count,nps64_frame_stats_percentile(&work_stats,50),nps64_frame_stats_percentile(&work_stats,95),nps64_frame_stats_percentile(&work_stats,99),work_stats.maximum_ms,nps64_frame_stats_percentile(&core_stats,95));
                nps64_frame_stats_reset(&work_stats);nps64_frame_stats_reset(&core_stats);
            }
            perf_since=platform_time();poll_sum=core_sum=draw_sum=flip_sum=gpu_sum=0;perf_samples=0;rdp_sum=vi_sum=pace_sum=pace_overshoot_sum=fullsync_sum=0;fullsync_calls=0;hle_sum=0;hle_calls=0;late_frames=0;pace_clamps=0;core_peak=rdp_peak=0;perf_core_frames=core_frames;perf_video_frames=video_frames;
        }
        double period=running && !paused && av.timing.fps>1?1.0/av.timing.fps:1.0/60.0;
        double after=platform_time();
        if(deadline+period<after-period)pace_clamps++;
        deadline=nps64_frame_deadline(deadline,after,period);
        double requested_sleep=deadline>after?deadline-after:0;
        if(!requested_sleep)late_frames++;
        platform_sleep(requested_sleep);
        double slept=platform_time()-after;
        pace_sum+=slept;
        if(requested_sleep && slept>requested_sleep)pace_overshoot_sum+=slept-requested_sleep;
    }
#ifdef NPS64_UPDATES
    nps64_updater_shutdown();
#endif
#ifdef NPS64_HD_UI
    library_ui_shutdown();
#endif
    cadence_report(&cadence,"shutdown");
    if(running) stop_game();
#ifdef NPS64_HLE_GAME
    nps64_hle_renderer_release(hle_renderer);
#endif
    nps64_cheats_free(&game_cheats);
#ifdef NPS64_FRAME_CAPTURE_TEST
    nps64_frame_capture_shutdown();
#endif
    config_save(); platform_shutdown(); free(native_frame); nps64_log("[exit] cleanup complete; requesting platform close\n");nps64_log_close();
    if(platform_exit)platform_exit();
    return 0;
}
