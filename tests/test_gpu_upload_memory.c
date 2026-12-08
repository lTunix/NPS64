#include "gpu_upload_memory.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    VkPhysicalDeviceMemoryProperties p={0};p.memoryTypeCount=7;
    const unsigned flags[]={1,1,6,7,7,14,14};
    for(unsigned i=0;i<7;i++)p.memoryTypes[i].propertyFlags=flags[i];
    assert(nps64_cached_upload_memory_type(&p,0x2d)==5);
    assert(nps64_cached_upload_memory_type(&p,0x4d)==6);
    assert(nps64_cached_upload_memory_type(&p,0xd)==UINT32_MAX);
    assert(nps64_cached_upload_memory_type(&p,0)==UINT32_MAX);
    p.memoryTypes[5].propertyFlags=10;
    assert(nps64_cached_upload_memory_type(&p,0x2d)==UINT32_MAX);
    p.memoryTypes[5].propertyFlags=15;
    assert(nps64_cached_upload_memory_type(&p,0x2d)==5);
    p.memoryTypeCount=32;p.memoryTypes[31].propertyFlags=14;
    assert(nps64_cached_upload_memory_type(&p,UINT32_C(1)<<31)==31);
    p.memoryTypeCount=0;
    assert(nps64_cached_upload_memory_type(&p,UINT32_MAX)==UINT32_MAX);
    puts("PASS cached uploads: PS4 memory table, allowed type masks, mandatory coherence, unchanged fallback and bit31");
    return 0;
}
