/* Native research benchmark; not integrated into game rendering. */
/* Shared host/PS4 compute diagnostic. A host PASS is not GNM validation. */
#ifdef __ORBIS__
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <assert.h>
#include <string.h>
#ifdef __ORBIS__
#include "log.h"
#include "compute_probe_dispatch.h"
#define printf nps64_log
#define fprintf(stream,...) nps64_log(__VA_ARGS__)
#endif
#ifdef NPS64_MULTIWAVE_PROBE
enum { PROBE_TESTS=5, PROBE_WORDS=1280 };
#else
enum { PROBE_TESTS=3, PROBE_WORDS=256 };
#endif

#define CHECK(call) do { VkResult r = (call); if (r != VK_SUCCESS) { \
    fprintf(stderr, "%s: %d\n", #call, r); return 1; } } while (0)


static int light_dot(const int32_t*n,const int32_t*d){
 int64_t acc=32768;
 for(unsigned a=0;a<3;a++)acc+=2*(int64_t)(signed char)n[a]*256*(int64_t)(signed char)d[a]*256;
 return (acc<0?0:(acc>>16)>32767?65535:(int)(acc>>16))&32767;
}
static void cpu_lighting(const int32_t*data,unsigned vertex,int32_t out[4]){
 const int32_t*v=data+4+data[0]*204+vertex*16,*ctx=data+4+v[3]*204;
 int last=ctx[200]-1,rgb[3];for(unsigned a=0;a<3;a++)rgb[a]=ctx[(last+1)*4+a]&255;
 if(last>=0){int dot=light_dot(v+4,ctx+64+last*4);for(unsigned a=0;a<3;a++)rgb[a]+=((ctx[last*4+a]&255)*dot)>>15;}
 int64_t pos[3];for(unsigned a=0;a<3;a++)pos[a]=(((int64_t)v[a]+ctx[192+a])*ctx[196+a])>>16;
 for(int l=last-1;l>=0;l--){
  int64_t len=0;for(unsigned a=0;a<3;a++){int64_t delta=pos[a]-ctx[128+l*4+a];len+=delta*delta;}
  len=(2*len)>>16;int64_t factor=len<=0?32767:((int64_t)ctx[128+l*4+3]*2048)/len;
  if(factor>32767)factor=32767;
  if((ctx[201]&0x400000)&&factor>0)factor=(factor*light_dot(v+4,ctx+64+l*4))>>15;
  if(factor>0)for(unsigned a=0;a<3;a++)rgb[a]+=(int)(((ctx[l*4+a]&255)*factor)>>15);
 }
 for(unsigned a=0;a<3;a++)out[a]=(v[8+a]*(rgb[a]>255?255:rgb[a])/255)*65536;
 out[3]=v[11]*65536;
}
int nps64_compute_probe(const char *path, unsigned first, unsigned count)
{
    (void)first;(void)count;
    FILE*input=fopen(getenv("CBFD_GPU_INPUT"),"rb");assert(input);fseek(input,0,SEEK_END);size_t input_size=ftell(input);rewind(input);int32_t*source=malloc(input_size);assert(source&&fread(source,1,input_size,input)==input_size);fclose(input);
    FILE*expected_file=fopen(getenv("CBFD_GPU_EXPECTED"),"rb");assert(expected_file);int32_t*expected=malloc(source[1]*16);assert(expected&&fread(expected,16,source[1],expected_file)==(size_t)source[1]);fclose(expected_file);
    printf("[compute-probe] begin first=%u count=%u\n",first,count);
    FILE *f = fopen(path, "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END); long bytes = ftell(f); rewind(f);
    if (bytes <= 0 || bytes % 4) return 2;
    uint32_t *code = malloc((size_t)bytes);
    if (!code || fread(code, 1, (size_t)bytes, f) != (size_t)bytes) return 2;
    fclose(f);
#ifdef __ORBIS__
    if(!probe_load_global())return 1;
#endif
    VkInstance instance;
    VkApplicationInfo app = {.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO, .apiVersion=VK_API_VERSION_1_1};
    VkInstanceCreateInfo ici = {.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo=&app};
    CHECK(vkCreateInstance(&ici, NULL, &instance));
#ifdef __ORBIS__
    if(!probe_load_instance(instance))return 1;
#endif
    uint32_t n=0; CHECK(vkEnumeratePhysicalDevices(instance, &n, NULL));
    if (!n) return 1;
    VkPhysicalDevice *devices=calloc(n,sizeof(*devices));
    CHECK(vkEnumeratePhysicalDevices(instance, &n, devices));
    VkPhysicalDevice physical=devices[0]; free(devices);
    VkPhysicalDeviceProperties props; vkGetPhysicalDeviceProperties(physical,&props);
    printf("[compute-probe] device=%s vendor=%04x device_id=%04x\n",props.deviceName,props.vendorID,props.deviceID);
#ifndef __ORBIS__
    int offline=getenv("NPS64_COMPILE_ONLY")!=NULL;
    if(offline && !strstr(props.deviceName,"BONAIRE")) {
        fprintf(stderr,"Offline target must be BONAIRE\n");return 2;
    }
#endif
    vkGetPhysicalDeviceQueueFamilyProperties(physical,&n,NULL);
    VkQueueFamilyProperties *families=calloc(n,sizeof(*families));
    vkGetPhysicalDeviceQueueFamilyProperties(physical,&n,families);
    uint32_t family=0;
    while (family<n && !(families[family].queueFlags & VK_QUEUE_COMPUTE_BIT)) family++;
    free(families); if(family==n) return 1;
    float priority=1;
    VkDeviceQueueCreateInfo qci={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
    VkPhysicalDeviceFeatures enabled={.shaderInt64=VK_TRUE};
    VkDeviceCreateInfo dci={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&qci,.pEnabledFeatures=&enabled};
    VkDevice device; CHECK(vkCreateDevice(physical,&dci,NULL,&device));
#ifdef __ORBIS__
    if(!probe_load_device(device))return 1;
#endif
    printf("[compute-probe] device ready; family=%u\n",family);
    VkQueue queue; vkGetDeviceQueue(device,family,0,&queue);
    VkBuffer buffer;
    VkBufferCreateInfo bci={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=input_size,.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,.sharingMode=VK_SHARING_MODE_EXCLUSIVE};
    CHECK(vkCreateBuffer(device,&bci,NULL,&buffer));
    VkMemoryRequirements req; vkGetBufferMemoryRequirements(device,buffer,&req);
    VkPhysicalDeviceMemoryProperties memory; vkGetPhysicalDeviceMemoryProperties(physical,&memory);
    uint32_t mt=0;
    for(;mt<memory.memoryTypeCount;mt++) if((req.memoryTypeBits&(1u<<mt)) &&
        (memory.memoryTypes[mt].propertyFlags&(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) ==
        (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)) break;
    if(mt==memory.memoryTypeCount) return 1;
    VkMemoryAllocateInfo mai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=mt};
    VkDeviceMemory mem; CHECK(vkAllocateMemory(device,&mai,NULL,&mem));
    CHECK(vkBindBufferMemory(device,buffer,mem,0));
    uint32_t *mapped; CHECK(vkMapMemory(device,mem,0,VK_WHOLE_SIZE,0,(void**)&mapped));
    VkDescriptorSetLayoutBinding binding={.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT};
    VkDescriptorSetLayoutCreateInfo slci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=1,.pBindings=&binding};
    VkDescriptorSetLayout setlayout; CHECK(vkCreateDescriptorSetLayout(device,&slci,NULL,&setlayout));
    VkPushConstantRange push={VK_SHADER_STAGE_COMPUTE_BIT,0,8};
    VkPipelineLayoutCreateInfo plci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&setlayout,.pushConstantRangeCount=1,.pPushConstantRanges=&push};
    VkPipelineLayout layout; CHECK(vkCreatePipelineLayout(device,&plci,NULL,&layout));
    VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1};
    VkDescriptorPoolCreateInfo dpci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=1,.poolSizeCount=1,.pPoolSizes=&size};
    VkDescriptorPool pool; CHECK(vkCreateDescriptorPool(device,&dpci,NULL,&pool));
    VkDescriptorSetAllocateInfo dsai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&setlayout};
    VkDescriptorSet set; CHECK(vkAllocateDescriptorSets(device,&dsai,&set));
    VkDescriptorBufferInfo dbi={buffer,0,bci.size};
    VkWriteDescriptorSet write={.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=set,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&dbi};
    vkUpdateDescriptorSets(device,1,&write,0,NULL);
    VkShaderModuleCreateInfo smci={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=(size_t)bytes,.pCode=code};
    VkShaderModule shader; CHECK(vkCreateShaderModule(device,&smci,NULL,&shader)); free(code);
    VkCommandPoolCreateInfo cpci={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=family};
    VkCommandPool commands; CHECK(vkCreateCommandPool(device,&cpci,NULL,&commands));
    VkCommandBufferAllocateInfo cbai={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=commands,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};
    VkCommandBuffer cmd; CHECK(vkAllocateCommandBuffers(device,&cbai,&cmd));
    VkFenceCreateInfo fci={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence fence; CHECK(vkCreateFence(device,&fci,NULL,&fence));

    VkComputePipelineCreateInfo pci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=shader,.pName="main"},.layout=layout};
    VkPipeline pipeline;CHECK(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&pci,NULL,&pipeline));
    const unsigned batches[]={12,256,(unsigned)source[1],12};
    for(unsigned mode=0;mode<4;mode++) {
        double samples[50],sum=0,max=0;
        for(unsigned repeat=0;repeat<55;repeat++) {
            struct timespec t0,t1;clock_gettime(CLOCK_MONOTONIC,&t0);
            memcpy(mapped,source,input_size);
            unsigned total=source[1];
            for(unsigned offset=0;offset<total;) {
                CHECK(vkResetCommandBuffer(cmd,0));
                VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
                CHECK(vkBeginCommandBuffer(cmd,&begin));
                vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline);
                vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,layout,0,1,&set,0,NULL);
                do {
                    unsigned n=total-offset<batches[mode]?total-offset:batches[mode];
                    uint32_t range[]={offset,n};vkCmdPushConstants(cmd,layout,VK_SHADER_STAGE_COMPUTE_BIT,0,8,range);
                    vkCmdDispatch(cmd,(n+63)/64,1,1);offset+=n;
                }while(mode==3&&offset<total);
                VkMemoryBarrier barrier={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
                vkCmdPipelineBarrier(cmd,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&barrier,0,NULL,0,NULL);
                CHECK(vkEndCommandBuffer(cmd));
                VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cmd};
                CHECK(vkQueueSubmit(queue,1,&submit,fence));
                CHECK(vkWaitForFences(device,1,&fence,VK_TRUE,5000000000ull));
                CHECK(vkResetFences(device,1,&fence));
            }
            clock_gettime(CLOCK_MONOTONIC,&t1);double ms=(t1.tv_sec-t0.tv_sec)*1000+(t1.tv_nsec-t0.tv_nsec)*1e-6;
            if(repeat>=5){samples[repeat-5]=ms;sum+=ms;if(ms>max)max=ms;}
            if(repeat==0)for(unsigned v=0;v<total;v++)for(unsigned c=0;c<4;c++) {
                int32_t got=(int32_t)mapped[4+source[0]*204+v*16+12+c],want=expected[v*4+c];
                if(got!=want){fprintf(stderr,"LIGHT_GPU_MISMATCH mode=%u vertex=%u channel=%u got=%d expected=%d\n",mode,v,c,got,want);return 1;}
            }
        }
        for(unsigned i=0;i<50;i++)for(unsigned j=i+1;j<50;j++)if(samples[j]<samples[i]){double tmp=samples[j];samples[j]=samples[i];samples[i]=tmp;}
        printf("CBFD_GPU mode=%u vertices=%u chunk=%u submits=%u mean_ms=%.6f p95_ms=%.6f max_ms=%.6f exact=1 includes_upload_record_submit_wait=1\n",mode,source[1],batches[mode],mode==3?1:(source[1]+batches[mode]-1)/batches[mode],sum/50,samples[47],max);
    }
    double cpu_sum=0;
    for(unsigned repeat=0;repeat<200;repeat++) {
        struct timespec t0,t1;clock_gettime(CLOCK_MONOTONIC,&t0);
        for(unsigned v=0;v<(unsigned)source[1];v++) {
            int32_t out[4];cpu_lighting(source,v,out);
            if(memcmp(out,expected+v*4,16)){fprintf(stderr,"CPU_LIGHT_MISMATCH vertex=%u\n",v);return 1;}
        }
        clock_gettime(CLOCK_MONOTONIC,&t1);cpu_sum+=(t1.tv_sec-t0.tv_sec)*1000+(t1.tv_nsec-t0.tv_nsec)*1e-6;
    }
    printf("CBFD_CPU vertices=%d mean_ms=%.6f includes_exact_validation=1\n",source[1],cpu_sum/200);
    vkDestroyPipeline(device,pipeline,NULL);free(source);free(expected);
    vkDestroyFence(device,fence,NULL); vkDestroyCommandPool(device,commands,NULL);
    vkDestroyShaderModule(device,shader,NULL); vkDestroyDescriptorPool(device,pool,NULL);
    vkDestroyPipelineLayout(device,layout,NULL); vkDestroyDescriptorSetLayout(device,setlayout,NULL);
    vkUnmapMemory(device,mem); vkDestroyBuffer(device,buffer,NULL); vkFreeMemory(device,mem,NULL);
    vkDestroyDevice(device,NULL); vkDestroyInstance(instance,NULL);
    return 0;
}

int main(int argc,char**argv){return argc==2?nps64_compute_probe(argv[1],0,1):2;}
