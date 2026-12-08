/* SPDX-License-Identifier: GPL-2.0-or-later */
#pragma once
#ifndef VK_VERSION_1_0
#include <vulkan/vulkan.h>
#endif
#include <stdint.h>
/* CPU-written GPU inputs must remain coherent. Missing cached/coherent memory
 * leaves the original allocator priorities in control, including its fallback. */
static inline unsigned nps64_cached_upload_memory_type(const VkPhysicalDeviceMemoryProperties *props,uint32_t bits)
{
    const VkMemoryPropertyFlags required=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
    for(unsigned i=0;i<props->memoryTypeCount&&i<32;i++)
        if((bits&(UINT32_C(1)<<i))&&(props->memoryTypes[i].propertyFlags&required)==required)return i;
    return UINT32_MAX;
}
