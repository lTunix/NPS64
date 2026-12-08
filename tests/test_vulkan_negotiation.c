/* Exercise the shared v1 ABI prefix with v2 headers under ASan/UBSan. */
#define _POSIX_C_SOURCE 200809L
#include "gpu.h"
#include <libretro_vulkan.h>
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void nps64_log(const char *format, ...) { (void)format; }
double platform_time(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int nps64_parallel_ready(void) { abort(); } /* Startup is not part of this test. */
static bool create_device(struct retro_vulkan_context *c, VkInstance i, VkPhysicalDevice gpu,
    VkSurfaceKHR surface, PFN_vkGetInstanceProcAddr proc, const char **ext, unsigned ext_count,
    const char **layers, unsigned layer_count, const VkPhysicalDeviceFeatures *features) {
    (void)c; (void)i; (void)gpu; (void)surface; (void)proc; (void)ext; (void)ext_count;
    (void)layers; (void)layer_count; (void)features;
    abort(); /* Negotiation must not create a device. */
}
int main(void) {
    assert(nps64_gpu_begin());
    struct retro_hw_render_context_negotiation_interface_vulkan n = {0};
    n.interface_type = RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN;
    n.interface_version = 1;
    n.create_device = create_device;
    size_t v1_size = sizeof(n);
#if RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN_VERSION >= 2
    v1_size = offsetof(struct retro_hw_render_context_negotiation_interface_vulkan, create_instance);
#endif
    /* Only the actual v1 allocation is accessible. A whole-v2-struct copy
     * would read into ASan's redzone, even if no v2 callback was invoked. */
    void *v1 = malloc(v1_size);
    assert(v1); memcpy(v1, &n, v1_size);
    assert(nps64_gpu_environment(RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE, v1));
    free(v1);
    n.interface_version = 2;
    assert(nps64_gpu_environment(RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE, &n));
    n.interface_version = 3;
    assert(!nps64_gpu_environment(RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE, &n));
    n.interface_version = 2; n.create_device = NULL;
    assert(!nps64_gpu_environment(RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE, &n));
    nps64_gpu_close();
    puts("PASS: short v1 prefix and v2 legacy entry; reject unknown ABI/missing callback");
}
