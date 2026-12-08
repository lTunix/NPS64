/* Native migration probe: boots a user supplied ROM through Next's Vulkan
 * path, with neutral input. Never loads or writes the application's saves.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#define _POSIX_C_SOURCE 200809L
#include "gpu.h"
#include "storage.h"
#include "sha256.h"
#include "next_options.h"
extern unsigned nps64_next_rdp_policy(void);
#include "platform.h"
#include "log.h"
#include <libretro.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static struct { char key[160], value[160]; } options[512];
static unsigned option_count, width, height, video_frames, pixel_format;
static uint64_t audio_frames, audio_nonzero;
static unsigned char *last_pixels;
static size_t last_size;
#ifdef NPS64_NEXT_HLE
#include "rdp_emit_backend.h"
static RdpEmitBackend monitored_backend;
static void (*original_submit)(const unsigned char *,unsigned,unsigned);
static Nps64Sha256 command_hash;
static uint64_t command_bytes;
static bool hash_active;
extern void __real_rdp_emit_set_backend(const RdpEmitBackend *);
static void monitor_submit(const unsigned char *p,unsigned base,unsigned bytes) {
    if(hash_active) { nps64_sha256_update(&command_hash,p,bytes); command_bytes+=bytes; }
    original_submit(p,base,bytes);
}
void __wrap_rdp_emit_set_backend(const RdpEmitBackend *backend) {
    if(!backend) { __real_rdp_emit_set_backend(backend); return; }
    monitored_backend=*backend;original_submit=backend->submit;
    monitored_backend.submit=monitor_submit;
    __real_rdp_emit_set_backend(&monitored_backend);
}
#endif
#ifdef NPS64_NEXT_TRIANGLE_BATCH
extern void nps64_triangle_stats(uint64_t *,uint64_t *,uint64_t *);
#endif
#ifdef NPS64_NEXT_GEOMETRY_FAST
extern void nps64_next_geometry_take(uint64_t *,uint64_t *);
#endif
extern void nps64_draw_distance_set(int, int) __attribute__((weak));
extern int nps64_draw_distance_update(void) __attribute__((weak));
static bool check_distance(void) {
    if (!nps64_draw_distance_set || !nps64_draw_distance_update) return false;
    const unsigned char *ram = retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
    size_t size = retro_serialize_size();
    void *state = malloc(size);
    if (!ram || !state) { free(state); return false; }
    uint32_t spawn, despawn;
    nps64_draw_distance_set(0, 1);
    bool ok = nps64_draw_distance_update() == 0;
    nps64_draw_distance_set(1, 1);
    ok = ok && nps64_draw_distance_update() == 1;
    memcpy(&spawn, ram + 0x2abf54, 4); memcpy(&despawn, ram + 0x337990, 4);
    ok = ok && spawn == 0x3c01457a && despawn == 0x45834000;
    ok = ok && retro_serialize(state, size);
    nps64_draw_distance_set(1, 0);
    ok = ok && nps64_draw_distance_update() == 1;
    memcpy(&spawn, ram + 0x2abf54, 4); memcpy(&despawn, ram + 0x337990, 4);
    ok = ok && spawn == 0x3c0144fa && despawn == 0x45034000;
    ok = ok && retro_unserialize(state, size);
    ok = ok && nps64_draw_distance_update() == 1;
    memcpy(&spawn, ram + 0x2abf54, 4); memcpy(&despawn, ram + 0x337990, 4);
    ok = ok && spawn == 0x3c0144fa && despawn == 0x45034000;
    nps64_draw_distance_set(0, 0);
    free(state);
    fprintf(stderr, "[next-distance] live_enable_disable_and_state_restore=%s\n", ok ? "PASS" : "FAIL");
    return ok;
}
static bool failed;
/* Optional native profiler hooks; never linked into the console frontend. */
extern void nps64_jit_profile_reset(void) __attribute__((weak));
extern void nps64_probe_sampling_begin(void) __attribute__((weak));
extern void nps64_probe_sampling_end(void) __attribute__((weak));
extern int nps64_parallel_resolution(unsigned) __attribute__((weak));
#ifdef NPS64_NEXT_HLE
extern int nps64_next_hle_selected(void);
extern void nps64_next_rsp_perf_take(double *, double *, unsigned *, unsigned *);
#endif

static double probe_cpu_time(void) {
    struct timespec t;
    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)) { failed=true;return 0; }
    return t.tv_sec+t.tv_nsec*1e-9;
}
double platform_time(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}
void nps64_log(const char *fmt, ...) {
    va_list args; va_start(args, fmt); vfprintf(stderr, fmt, args); va_end(args);
}
void nps64_vlog(const char *fmt, va_list args) { vfprintf(stderr, fmt, args); }
double nps64_profile_time(void) { return platform_time(); }
static void core_log(enum retro_log_level level, const char *fmt, ...) {
    (void)level;
    va_list args; va_start(args, fmt); vfprintf(stderr, fmt, args); va_end(args);
}
static bool environment(unsigned cmd, void *data) {
    if (nps64_gpu_environment(cmd, data)) return true;
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned *)data = 0; return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
        const struct retro_variable *v = data;
        option_count = 0;
        for (; v->key && option_count < 512; ++v) {
            const char *value = strstr(v->value, "; ");
            if (!value) continue;
            value += 2;
            snprintf(options[option_count].key, 160, "%s", v->key);
            size_t length = strcspn(value, "|");
            if (length >= 160) { failed = true; return false; }
            memcpy(options[option_count].value, value, length);
            options[option_count].value[length] = 0;
            ++option_count;
        }
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v = data;
        if (!strcmp(v->key, "mupen64plus-rdp-plugin")) { v->value = "parallel"; return true; }
        if (!strcmp(v->key, "mupen64plus-rsp-plugin")) {
#ifdef NPS64_NEXT_HLE
            v->value = "hle";
#else
            v->value = "parallel";
#endif
            return true;
        }
        if (!strcmp(v->key, "mupen64plus-cpucore")) { v->value = "dynamic_recompiler"; return true; }
        if (!strcmp(v->key, "mupen64plus-parallel-rdp-upscaling")) {
            const char *scale = getenv("NPS64_NEXT_SCALE");
            v->value = scale && !strcmp(scale, "2x") ? "2x" : "1x"; return true;
        }
        const char *legacy = NULL;
        if (!strcmp(v->key,"mupen64plus-parallel-rdp-synchronous") ||
            !strcmp(v->key,"mupen64plus-parallel-rdp-vi-aa") ||
            !strcmp(v->key,"mupen64plus-parallel-rdp-vi-bilinear") ||
            !strcmp(v->key,"mupen64plus-parallel-rdp-native-texture-lod") ||
            !strcmp(v->key,"mupen64plus-parallel-rdp-native-tex-rect")) legacy = "enabled";
        if (legacy) { v->value = nps64_next_option_value(v->key,legacy); return true; }
        for (unsigned i = 0; i < option_count; ++i)
            if (!strcmp(v->key, options[i].key)) { v->value = options[i].value; return true; }
        v->value = NULL; return false;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)data = false; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)data = "."; return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)data)->log = core_log; return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: pixel_format = *(enum retro_pixel_format *)data; return pixel_format == RETRO_PIXEL_FORMAT_XRGB8888;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)data = true; return true;
    case RETRO_ENVIRONMENT_GET_LANGUAGE: *(unsigned *)data = RETRO_LANGUAGE_ENGLISH; return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY: return true;
    case RETRO_ENVIRONMENT_SHUTDOWN: failed = true; return true;
    default: return false;
    }
}
static void video(const void *data, unsigned w, unsigned h, size_t pitch) {
    if (!data) return;
    if (data != RETRO_HW_FRAME_BUFFER_VALID || !w || !h || w > 4096 || h > 4096) {
        failed = true; return;
    }
    if (!nps64_gpu_readback(&data, w, h)) { failed = true; return; }
    (void)pitch;
    size_t bytes = (size_t)w * h * 4;
    if (bytes != last_size) {
        void *next = realloc(last_pixels, bytes);
        if (!next) { failed = true; return; }
        last_pixels = next; last_size = bytes;
    }
    memcpy(last_pixels, data, bytes);
    width = w; height = h; ++video_frames;
}
static size_t audio(const int16_t *samples, size_t frames) {
    audio_frames += frames;
    for (size_t i = 0; i < frames * 2; ++i) audio_nonzero += samples[i] != 0;
    return frames;
}
static void audio_sample(int16_t left, int16_t right) { int16_t samples[2] = {left, right}; audio(samples, 1); }
static void poll(void) {}
static int16_t input(unsigned port, unsigned device, unsigned index, unsigned id) {
    (void)port; (void)device; (void)index; (void)id; return 0;
}
int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "Usage: %s ROM frames output.ppm\n", argv[0]); return 2; }
    char *end;
    unsigned long count = strtoul(argv[2], &end, 10);
    if (*end || !count || count > 100000) return 2;
    FILE *rom = fopen(argv[1], "rb");
    if (!rom || fseek(rom, 0, SEEK_END)) return 2;
    long size = ftell(rom);
    if (size < 4096 || size > 512 * 1024 * 1024 || fseek(rom, 0, SEEK_SET)) return 2;
    void *bytes = malloc((size_t)size);
    if (!bytes || fread(bytes, 1, (size_t)size, rom) != (size_t)size) return 2;
    fclose(rom);
    if (!nps64_gpu_begin()) return 3;
    retro_set_environment(environment); retro_set_video_refresh(video);
    retro_set_audio_sample(audio_sample); retro_set_audio_sample_batch(audio);
    retro_set_input_poll(poll); retro_set_input_state(input);
    struct retro_system_info system;
    retro_get_system_info(&system);
    if (!system.library_name || strcmp(system.library_name, "Mupen64Plus-Next")) return 3;
    fprintf(stderr, "[next-reference] core=%s version=%s rdp=parallel rsp=%s\n", system.library_name, system.library_version,
#ifdef NPS64_NEXT_HLE
            "hle"
#else
            "parallel"
#endif
            );
    retro_init();
    struct retro_game_info game = {argv[1], bytes, (size_t)size, NULL};
    bool recovered_startup_failure = false;
    if (getenv("NPS64_NEXT_TEST_RECOVERY")) {
        if (setenv("NPS64_NEXT_TEST_FAIL_GFX_OPEN", "1", 1)) return 3;
        if (!retro_load_game(&game) || nps64_gpu_start()) return 3;
        fprintf(stderr, "[next-reference] expected plugin failure returned safely; reloading\n");
        retro_unload_game(); nps64_gpu_destroy_context(); retro_deinit(); nps64_gpu_close();
        if (unsetenv("NPS64_NEXT_TEST_FAIL_GFX_OPEN") || !nps64_gpu_begin()) return 3;
        retro_init();
        recovered_startup_failure = true;
    }
    if (!retro_load_game(&game) || !nps64_gpu_start()) return 3;
    unsigned policy = nps64_next_rdp_policy();
    fprintf(stderr,"[next-reference] actual_rdp_policy=%u expected=31\n",policy);
    if (policy != 31) return 3;
    const void *rdram = retro_get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
    bool aligned_rdram = rdram && !((uintptr_t)rdram & 65535);
    if (!aligned_rdram) { fprintf(stderr, "[next-reference] unaligned RDRAM: %p\n", rdram); return 3; }
    double rsp_sum = 0, fallback_sum = 0;
    unsigned rsp_tasks = 0, fallback_tasks = 0;
#ifdef NPS64_NEXT_HLE
    if (!nps64_next_hle_selected()) { fprintf(stderr, "[next-reference] HLE was not selected\n"); return 3; }
    nps64_next_rsp_perf_take(&rsp_sum, &fallback_sum, &rsp_tasks, &fallback_tasks);
    rsp_sum = fallback_sum = 0; rsp_tasks = fallback_tasks = 0;
#endif
    const char *state_path = getenv("NPS64_NEXT_STATE");
    if (state_path) {
        const char *key = getenv("NPS64_NEXT_STATE_KEY");
        size_t bytes = retro_serialize_size();
        void *state = malloc(bytes);
        /* Finish initialization before asking the core to restore its state. */
        for (unsigned i=0;i<30;i++) retro_run();
        bool loaded = key && state && state_read(state_path,key,state,bytes) && retro_unserialize(state,bytes);
        free(state);
        if (!loaded) { fprintf(stderr,"[next-reference] state rejected\n"); return 3; }
        fprintf(stderr,"[next-reference] state restored: %s\n",state_path);
    }
    const char *csv_path=getenv("NPS64_NEXT_FRAME_CSV");
    FILE *csv=csv_path?fopen(csv_path,"w"):NULL;
    if(csv_path && !csv) return 3;
    if(csv) fprintf(csv,"frame,core_ms,cpu_thread_ms\n");
#ifdef NPS64_NEXT_HLE
    nps64_sha256_init(&command_hash);
    hash_active=getenv("NPS64_NEXT_HASH_COMMANDS")!=NULL;
#endif
    uint64_t geometry_direct=0,geometry_culled=0,batch_jobs=0,batch_flushes=0,batch_waits=0;
#ifdef NPS64_NEXT_GEOMETRY_FAST
    nps64_next_geometry_take(&geometry_direct,&geometry_culled);
#endif
    if(nps64_jit_profile_reset) nps64_jit_profile_reset();
    if(nps64_probe_sampling_begin) nps64_probe_sampling_begin();
    double started = platform_time(), peak = 0, sum = 0, cpu_sum=0;
    for (unsigned long i = 0; i < count && !failed; ++i) {
        if (getenv("NPS64_NEXT_TEST_LIVE_RESOLUTION") && (i == 200 || i == 400)) {
            if (!nps64_parallel_resolution || !nps64_parallel_resolution(i == 200 ? 1 : 2)) {
                fprintf(stderr, "[next-reference] live resolution failed at frame=%lu\n", i);
                failed = true; break;
            }
        }
        double cpu_begin=probe_cpu_time();
        double t = platform_time(); retro_run(); double elapsed = platform_time() - t;
        double cpu_elapsed=probe_cpu_time()-cpu_begin;cpu_sum+=cpu_elapsed;
#ifdef NPS64_NEXT_HLE
        double rsp, fallback; unsigned tasks, forwards;
        nps64_next_rsp_perf_take(&rsp, &fallback, &tasks, &forwards);
        rsp_sum += rsp; fallback_sum += fallback; rsp_tasks += tasks; fallback_tasks += forwards;
        if (!(i % 60)) fprintf(stderr, "[next-rsp] frame=%lu scope_ms=%.3f fallback_ms=%.3f tasks=%u fallback_tasks=%u includes_backend_wait=1\n", i, rsp*1000, fallback*1000, tasks, forwards);
#endif
        if(csv) fprintf(csv,"%lu,%.6f,%.6f\n",i,elapsed*1000,cpu_elapsed*1000);
        sum += elapsed; if (elapsed > peak) peak = elapsed;
        if (!(i % 60)) fprintf(stderr, "[next-frame] frame=%lu core_ms=%.3f video_frames=%u\n", i, elapsed * 1000, video_frames);
    }
    double seconds = platform_time() - started;
    if(nps64_probe_sampling_end) nps64_probe_sampling_end();
#ifdef NPS64_NEXT_GEOMETRY_FAST
    nps64_next_geometry_take(&geometry_direct,&geometry_culled);
#endif
#ifdef NPS64_NEXT_TRIANGLE_BATCH
    nps64_triangle_stats(&batch_jobs,&batch_flushes,&batch_waits);
#endif
    fprintf(stderr,"[next-triangle-batch] jobs=%llu flushes=%llu waits=%llu\n",(unsigned long long)batch_jobs,(unsigned long long)batch_flushes,(unsigned long long)batch_waits);
    fprintf(stderr,"[next-geometry] direct_triangles=%llu culled=%llu\n",(unsigned long long)geometry_direct,(unsigned long long)geometry_culled);
#ifdef NPS64_NEXT_HLE
    if(hash_active) {
        unsigned char digest[32];nps64_sha256_final(&command_hash,digest);
        fprintf(stderr,"[next-command-stream] bytes=%llu sha256=",(unsigned long long)command_bytes);
        for(unsigned i=0;i<32;i++)fprintf(stderr,"%02x",digest[i]);
        fprintf(stderr,"\n");hash_active=false;
    }
#endif
    if (getenv("NPS64_NEXT_TEST_DISTANCE") && !check_distance()) failed = true;
    if(csv && fclose(csv)) failed=true;
    if (!video_frames || !last_pixels || width < 160 || height < 120 ||
        !audio_nonzero || nps64_gpu_failed()) failed = true;
    if (!failed) {
        FILE *out = fopen(argv[3], "wb");
        if (!out) failed = true;
        else {
            fprintf(out, "P6\n%u %u\n255\n", width, height);
            for (size_t i = 0; i < last_size; i += 4) {
                /* Vulkan scanout is R8G8B8A8, as in the existing readback path. */
                if (fwrite(last_pixels + i, 1, 3, out) != 3) { failed = true; break; }
            }
            if (fclose(out)) failed = true;
        }
    }
    printf("{\"core\":\"Mupen64Plus-Next\",\"frames_requested\":%lu,\"video_frames\":%u,\"width\":%u,\"height\":%u,\"seconds\":%.6f,\"core_mean_ms\":%.6f,\"core_max_ms\":%.6f,\"audio_frames\":%llu,\"audio_nonzero_samples\":%llu,\"rdram_aligned_64k\":%s,\"recovered_startup_failure\":%s,\"geometry_direct_triangles\":%llu,\"triangle_batch_jobs\":%llu,\"ok\":%s}\n",
           count, video_frames, width, height, seconds, sum * 1000 / count, peak * 1000,
           (unsigned long long)audio_frames, (unsigned long long)audio_nonzero,
           aligned_rdram ? "true" : "false", recovered_startup_failure ? "true" : "false", (unsigned long long)geometry_direct,(unsigned long long)batch_jobs, failed ? "false" : "true");
    fprintf(stderr,"[next-cpu-summary] thread_mean_ms=%.6f excludes_gpu_wait=1\n",cpu_sum*1000/count);
    fprintf(stderr, "[next-rsp-summary] scope_ms=%.3f fallback_ms=%.3f tasks=%u fallback_tasks=%u includes_backend_wait=1\n", rsp_sum*1000, fallback_sum*1000, rsp_tasks, fallback_tasks);
    retro_unload_game(); nps64_gpu_destroy_context(); retro_deinit(); nps64_gpu_close();
    free(last_pixels); free(bytes); return failed ? 4 : 0;
}
