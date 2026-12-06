#ifndef NPS64_PLATFORM_H
#define NPS64_PLATFORM_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#define SCREEN_W 1280
#define SCREEN_H 720
enum { BTN_UP=1, BTN_DOWN=2, BTN_LEFT=4, BTN_RIGHT=8, BTN_CONFIRM=16,
       BTN_BACK=32, BTN_SCAN=64, BTN_PAUSE=128, BTN_PREV=256, BTN_NEXT=512,
       BTN_HELP=1024, BTN_EXIT=2048, BTN_UPDATE=4096, BTN_GAME_SETTINGS=8192 };
typedef struct { uint32_t buttons,raw_buttons; int16_t lx,ly,rx,ry; uint16_t joy; bool connected; } Input;
bool platform_init(void);
void platform_shutdown(void);
/* Console titles close through the system service rather than returning to CRT. */
void platform_exit(void) __attribute__((weak));
void platform_poll(Input pads[4]);
bool platform_rumble(unsigned port,unsigned effect,uint16_t strength);
void platform_rumble_clear(void);
uint32_t *platform_framebuffer(void);
bool platform_present(void);
/* Call before CPU drawing over GPU-owned output; no-op for the CPU canvas. */
void platform_overlay_begin(int x,int y,int width,int height) __attribute__((weak));
/* Optional Vulkan-owned coherent scanout buffers. Weak on host backends. */
bool platform_gpu_scanout_register(void *const buffers[3]) __attribute__((weak));
bool platform_gpu_scanout_acquire(void *pixels) __attribute__((weak));
bool platform_gpu_scanout_select(void *pixels) __attribute__((weak));
bool platform_gpu_scanout_unregister(void) __attribute__((weak));
void platform_audio(const int16_t *samples, size_t frames, double sample_rate);
void platform_audio_clear(void);
/* Optional one-shot library sound. False cancels; never feeds the N64 FIFO. */
void platform_ui_sound(bool play) __attribute__((weak));
/* Optional core hook, implemented by the PS4 backend. */
void nps64_cpu_worker_enter(unsigned lane);
double platform_time(void);
void platform_sleep(double seconds);
void platform_text(int x,int y,const char *text,uint32_t color,int scale);
#endif
