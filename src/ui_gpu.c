/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Ordered, tiled compute drawing for the library. No game/core Vulkan state. */
#include "ui_gpu.h"
#include "platform.h"
#include "gpu_readback_memory.h"
#include "ui_gpu_spv.h"
#include "log.h"
#include <vulkan/vulkan.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifndef __ORBIS__
#include <dlfcn.h>
#endif
#define COMMANDS 8192u
#define TILE_COUNT (40u*45u)
#define BIN_WORDS (TILE_COUNT*2u+524288u)
#define TEX_WORDS (31u*1024u*1024u)
#define SPAN_WORDS (1024u*1024u)
#define CACHE_SIZE 4096u
#define FUNCTIONS(X) \
 X(DestroyDevice) X(DeviceWaitIdle) X(CreateBuffer) X(DestroyBuffer) X(GetBufferMemoryRequirements) X(AllocateMemory) X(FreeMemory) \
 X(BindBufferMemory) X(MapMemory) X(UnmapMemory) X(CreateDescriptorSetLayout) X(DestroyDescriptorSetLayout) \
 X(CreateDescriptorPool) X(DestroyDescriptorPool) X(AllocateDescriptorSets) X(UpdateDescriptorSets) \
 X(CreatePipelineLayout) X(DestroyPipelineLayout) X(CreateShaderModule) X(DestroyShaderModule) X(CreateComputePipelines) X(DestroyPipeline) \
 X(CreateCommandPool) X(DestroyCommandPool) X(AllocateCommandBuffers) X(ResetCommandPool) X(BeginCommandBuffer) X(EndCommandBuffer) \
 X(CreateFence) X(DestroyFence) X(ResetFences) X(WaitForFences) X(QueueSubmit) \
 X(CmdBindPipeline) X(CmdBindDescriptorSets) X(CmdPushConstants) X(CmdDispatch) X(CmdPipelineBarrier)
typedef struct {uint32_t tag[4];float bounds[4],aux[4],edge[4][4],plane[3][4];} Command;
_Static_assert(sizeof(Command)==160,"std430 command layout");
typedef struct {VkBuffer buffer;VkDeviceMemory memory;void *pixels;VkDeviceSize size;} Buffer;
typedef struct {const void *key;uint64_t generation;unsigned width,height,stride,denom,offset;} CachedTexture;
typedef Nps64UiVertex Vertex;
static struct {
 VkInstance instance;VkPhysicalDevice gpu;VkDevice device;VkQueue queue;
 PFN_vkGetInstanceProcAddr gipa;PFN_vkGetDeviceProcAddr gdpa;PFN_vkDestroyInstance DestroyInstance;
#define DECL(n) PFN_vk##n n;
 FUNCTIONS(DECL)
#undef DECL
 VkCommandPool commands;VkCommandBuffer command;VkFence fence;
 VkDescriptorSetLayout set_layout;VkDescriptorPool descriptors;VkDescriptorSet sets[3];
 VkPipelineLayout layout;VkPipeline pipeline;VkShaderModule shader;
 Buffer draws,bins,tex,output[3];VkPhysicalDeviceMemoryProperties memory;
 bool ready,active,failed,external,attempted,allowed;
 unsigned index,count,tex_used,span_used,cache_count,frames;
 double draw_started;
 uint64_t generation;CachedTexture cache[CACHE_SIZE];
 float camera[4],finish[4];double cpu_ms,gpu_ms,max_ms;
#ifndef __ORBIS__
 void *loader;
#endif
} s={.allowed=true};
#define CHECK(call) do{VkResult result=(call);if(result!=VK_SUCCESS){nps64_log("[ui-vulkan] %s failed=%d\n",#call,result);goto fail;}}while(0)
static bool buffer_create(Buffer *b,VkDeviceSize bytes){
 b->size=bytes;VkBufferCreateInfo info={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=bytes,.usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT};
 CHECK(s.CreateBuffer(s.device,&info,NULL,&b->buffer));VkMemoryRequirements req;s.GetBufferMemoryRequirements(s.device,b->buffer,&req);
 unsigned type=nps64_readback_memory_type(&s.memory,req.memoryTypeBits);
 VkMemoryPropertyFlags needed=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT;
 if(type==UINT32_MAX||(s.memory.memoryTypes[type].propertyFlags&needed)!=needed)goto fail;
 VkMemoryAllocateInfo allocation={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=req.size,.memoryTypeIndex=type};
 CHECK(s.AllocateMemory(s.device,&allocation,NULL,&b->memory));CHECK(s.BindBufferMemory(s.device,b->buffer,b->memory,0));
 CHECK(s.MapMemory(s.device,b->memory,0,VK_WHOLE_SIZE,0,&b->pixels));return true;
fail:return false;
}
static void buffer_destroy(Buffer *b){
 if(b->pixels)s.UnmapMemory(s.device,b->memory);if(b->buffer)s.DestroyBuffer(s.device,b->buffer,NULL);if(b->memory)s.FreeMemory(s.device,b->memory,NULL);memset(b,0,sizeof(*b));
}
void nps64_ui_close(void){
 if(s.device&&s.DeviceWaitIdle)s.DeviceWaitIdle(s.device);
 if(s.external&&platform_gpu_scanout_unregister)platform_gpu_scanout_unregister();
 if(s.device){
  if(s.pipeline)s.DestroyPipeline(s.device,s.pipeline,NULL);if(s.shader)s.DestroyShaderModule(s.device,s.shader,NULL);
  if(s.layout)s.DestroyPipelineLayout(s.device,s.layout,NULL);if(s.descriptors)s.DestroyDescriptorPool(s.device,s.descriptors,NULL);
  if(s.set_layout)s.DestroyDescriptorSetLayout(s.device,s.set_layout,NULL);if(s.fence)s.DestroyFence(s.device,s.fence,NULL);
  if(s.commands)s.DestroyCommandPool(s.device,s.commands,NULL);
  for(unsigned i=0;i<3;i++)buffer_destroy(&s.output[i]);buffer_destroy(&s.draws);buffer_destroy(&s.bins);buffer_destroy(&s.tex);
  if(s.DestroyDevice)s.DestroyDevice(s.device,NULL);
 }
 if(s.instance&&s.DestroyInstance)s.DestroyInstance(s.instance,NULL);
#ifndef __ORBIS__
 if(s.loader)dlclose(s.loader);
#endif
 bool allowed=s.allowed;memset(&s,0,sizeof s);s.allowed=allowed;
}
void nps64_ui_suspend(void){nps64_ui_close();s.allowed=false;}
void nps64_ui_resume(void){s.allowed=true;s.attempted=false;}
static bool initialize(void){
#ifdef __ORBIS__
 extern void nps64_gpu_static_init(void);extern PFN_vkVoidFunction vk_icdGetInstanceProcAddr(VkInstance,const char *);
 extern PFN_vkGetInstanceProcAddr nps64_pipeline_guard_wrap(PFN_vkGetInstanceProcAddr);
 if(setenv("ACO_DEBUG","nosched",1)||setenv("NPS64_GPU_COMPILE_WORKER","1",1))goto fail;
 nps64_gpu_static_init();s.gipa=nps64_pipeline_guard_wrap(vk_icdGetInstanceProcAddr);
#else
 s.loader=dlopen("libvulkan.so.1",RTLD_NOW|RTLD_LOCAL);
 if(s.loader)s.gipa=(PFN_vkGetInstanceProcAddr)dlsym(s.loader,"vkGetInstanceProcAddr");
#endif
 if(!s.gipa)goto fail;
 PFN_vkCreateInstance create=(PFN_vkCreateInstance)s.gipa(VK_NULL_HANDLE,"vkCreateInstance");if(!create)goto fail;
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="NPS64 Library",.apiVersion=VK_API_VERSION_1_1};
 VkInstanceCreateInfo instance={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app};CHECK(create(&instance,NULL,&s.instance));
 s.DestroyInstance=(PFN_vkDestroyInstance)s.gipa(s.instance,"vkDestroyInstance");
 PFN_vkEnumeratePhysicalDevices enumerate=(PFN_vkEnumeratePhysicalDevices)s.gipa(s.instance,"vkEnumeratePhysicalDevices");
 PFN_vkGetPhysicalDeviceQueueFamilyProperties queues=(PFN_vkGetPhysicalDeviceQueueFamilyProperties)s.gipa(s.instance,"vkGetPhysicalDeviceQueueFamilyProperties");
 PFN_vkGetPhysicalDeviceMemoryProperties memory=(PFN_vkGetPhysicalDeviceMemoryProperties)s.gipa(s.instance,"vkGetPhysicalDeviceMemoryProperties");
 PFN_vkCreateDevice device=(PFN_vkCreateDevice)s.gipa(s.instance,"vkCreateDevice");
 s.gdpa=(PFN_vkGetDeviceProcAddr)s.gipa(s.instance,"vkGetDeviceProcAddr");
 if(!s.DestroyInstance||!enumerate||!queues||!memory||!device||!s.gdpa)goto fail;
 unsigned count=0;CHECK(enumerate(s.instance,&count,NULL));if(!count||count>32)goto fail;VkPhysicalDevice devices[32];CHECK(enumerate(s.instance,&count,devices));
 unsigned family=UINT32_MAX;
 for(unsigned d=0;d<count&&family==UINT32_MAX;d++){
  unsigned n=0;queues(devices[d],&n,NULL);if(!n||n>64)continue;VkQueueFamilyProperties props[64];queues(devices[d],&n,props);
  for(unsigned i=0;i<n;i++)if(props[i].queueCount&&(props[i].queueFlags&VK_QUEUE_COMPUTE_BIT)){s.gpu=devices[d];family=i;break;}
 }
 if(family==UINT32_MAX)goto fail;
 float priority=1;VkDeviceQueueCreateInfo queue={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
 VkDeviceCreateInfo dev={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.queueCreateInfoCount=1,.pQueueCreateInfos=&queue};CHECK(device(s.gpu,&dev,NULL,&s.device));
#define LOAD(n) s.n=(PFN_vk##n)s.gdpa(s.device,"vk" #n);if(!s.n)goto fail;
 FUNCTIONS(LOAD)
#undef LOAD
 PFN_vkGetDeviceQueue get_queue=(PFN_vkGetDeviceQueue)s.gdpa(s.device,"vkGetDeviceQueue");if(!get_queue)goto fail;get_queue(s.device,family,0,&s.queue);memory(s.gpu,&s.memory);
 if(!buffer_create(&s.draws,COMMANDS*sizeof(Command))||!buffer_create(&s.bins,BIN_WORDS*4)||!buffer_create(&s.tex,(TEX_WORDS+SPAN_WORDS)*4))goto fail;
 for(unsigned i=0;i<3;i++)if(!buffer_create(&s.output[i],1280*720*4))goto fail;
 VkDescriptorSetLayoutBinding bindings[4];for(unsigned i=0;i<4;i++)bindings[i]=(VkDescriptorSetLayoutBinding){.binding=i,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT};
 VkDescriptorSetLayoutCreateInfo set={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=4,.pBindings=bindings};CHECK(s.CreateDescriptorSetLayout(s.device,&set,NULL,&s.set_layout));
 VkDescriptorPoolSize size={VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,12};VkDescriptorPoolCreateInfo pool={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=3,.poolSizeCount=1,.pPoolSizes=&size};CHECK(s.CreateDescriptorPool(s.device,&pool,NULL,&s.descriptors));
 VkDescriptorSetLayout layouts[3]={s.set_layout,s.set_layout,s.set_layout};VkDescriptorSetAllocateInfo sets={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=s.descriptors,.descriptorSetCount=3,.pSetLayouts=layouts};CHECK(s.AllocateDescriptorSets(s.device,&sets,s.sets));
 for(unsigned i=0;i<3;i++){
  Buffer *all[]={&s.draws,&s.bins,&s.tex,&s.output[i]};VkDescriptorBufferInfo info[4];VkWriteDescriptorSet writes[4];
  for(unsigned b=0;b<4;b++){info[b]=(VkDescriptorBufferInfo){all[b]->buffer,0,all[b]->size};writes[b]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=s.sets[i],.dstBinding=b,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,.pBufferInfo=&info[b]};}
  s.UpdateDescriptorSets(s.device,4,writes,0,NULL);
 }
 VkPushConstantRange range={VK_SHADER_STAGE_COMPUTE_BIT,0,32};VkPipelineLayoutCreateInfo layout={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&s.set_layout,.pushConstantRangeCount=1,.pPushConstantRanges=&range};CHECK(s.CreatePipelineLayout(s.device,&layout,NULL,&s.layout));
 VkShaderModuleCreateInfo shader={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sizeof nps64_ui_spv,.pCode=nps64_ui_spv};CHECK(s.CreateShaderModule(s.device,&shader,NULL,&s.shader));
 VkComputePipelineCreateInfo pipeline={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=s.shader,.pName="main"},.layout=s.layout};CHECK(s.CreateComputePipelines(s.device,VK_NULL_HANDLE,1,&pipeline,NULL,&s.pipeline));
 VkCommandPoolCreateInfo cp={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.queueFamilyIndex=family};CHECK(s.CreateCommandPool(s.device,&cp,NULL,&s.commands));
 VkCommandBufferAllocateInfo cb={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=s.commands,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};CHECK(s.AllocateCommandBuffers(s.device,&cb,&s.command));
 VkFenceCreateInfo fence={.sType=VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};CHECK(s.CreateFence(s.device,&fence,NULL,&s.fence));
 if(platform_gpu_scanout_register){void *pixels[3];for(unsigned i=0;i<3;i++)pixels[i]=s.output[i].pixels;s.external=platform_gpu_scanout_register(pixels);}
 s.ready=true;nps64_log("[ui-vulkan] ready renderer=tiled-compute resolution=1280x720 direct_videoout=%u buffers=3\n",s.external);return true;
fail:nps64_ui_close();s.attempted=true;nps64_log("[ui-vulkan] initialization failed; CPU fallback\n");return false;
}
bool nps64_ui_active(void){return s.active;}
bool nps64_ui_begin(void){
 if(!s.allowed)return false;if(!s.ready&&(s.attempted||!initialize()))return false;
 s.draw_started=platform_time();s.active=true;s.failed=false;s.count=s.span_used=0;s.generation=0;
 if(s.tex_used>TEX_WORDS-9u*1024u*1024u){s.tex_used=s.cache_count=0;}
 s.camera[0]=640;s.camera[1]=360;s.camera[2]=1;s.camera[3]=0;memset(s.finish,0,sizeof s.finish);return true;
}
void nps64_ui_cover_generation(uint64_t generation){s.generation=generation;}
static Command *command(unsigned kind,float x,float y,float width,float height,uint32_t color){
 if(s.count==COMMANDS||!isfinite(x)||!isfinite(y)||!isfinite(width)||!isfinite(height)){s.failed=true;return NULL;}
 Command *c=(Command*)s.draws.pixels+s.count++;memset(c,0,sizeof(*c));c->tag[0]=kind;c->tag[1]=color;c->bounds[0]=x;c->bounds[1]=y;c->bounds[2]=x+width;c->bounds[3]=y+height;return c;
}
static unsigned texture(const void *pixels,int width,int height,int stride,unsigned denom){
 if(!pixels||width<=0||height<=0||width>1280||height>1024){s.failed=true;return 0;}
 uint64_t gen=denom?0:s.generation;
 for(unsigned i=0;i<s.cache_count;i++){CachedTexture *t=&s.cache[i];if(t->key==pixels&&t->generation==gen&&t->width==(unsigned)width&&t->height==(unsigned)height&&t->stride==(unsigned)stride&&t->denom==denom)return t->offset;}
 unsigned words=(unsigned)width*(unsigned)height;
 if(words>TEX_WORDS-s.tex_used||s.cache_count==CACHE_SIZE){s.failed=true;return 0;}
 unsigned offset=s.tex_used;s.tex_used+=words;uint32_t *dst=(uint32_t*)s.tex.pixels+offset;
 if(denom){const unsigned char *src=pixels;for(int y=0;y<height;y++)for(int x=0;x<width;x++)dst[y*width+x]=((uint32_t)src[y*stride+x]<<24)|0xffffff;}
 else {const uint32_t *src=pixels;for(int y=0;y<height;y++)memcpy(dst+y*width,src+y*stride,(size_t)width*4);}
 s.cache[s.cache_count++]=(CachedTexture){pixels,gen,(unsigned)width,(unsigned)height,(unsigned)stride,denom,offset};return offset;
}
void nps64_ui_rect(float x,float y,float w,float h,uint32_t color,unsigned alpha,float radius,uint32_t border,float line){
 Command *c=command(0,x,y,w,h,(color&0xffffff)|(alpha<<24));if(c){c->aux[0]=radius;c->aux[1]=line;c->tag[2]=border;}
}
void nps64_ui_image(float x,float y,float w,float h,const uint32_t *pixels,int tw,int th,bool opaque){
 (void)opaque;Command *c=command(1,x,y,w,h,0xffffffff);if(c){c->tag[2]=texture(pixels,tw,th,tw,0);c->aux[0]=(float)tw;c->aux[1]=(float)th;}
}
void nps64_ui_mask(int x,int y,const unsigned char *pixels,int width,int height,int stride,unsigned denom,uint32_t color){
 Command *c=command(1,(float)x,(float)y,(float)width,(float)height,color);if(c){c->tag[2]=texture(pixels,width,height,stride,denom);c->tag[3]=1;c->aux[0]=(float)width;c->aux[1]=(float)height;c->aux[2]=(float)denom;}
}
void nps64_ui_stage(uint32_t color,int floor_y){Command *c=command(4,0,0,1280,720,color);if(c)c->aux[0]=(float)floor_y;}
static float edge(const Vertex *a,const Vertex *b,const Vertex *p){return (p->sx-a->sx)*(b->sy-a->sy)-(p->sy-a->sy)*(b->sx-a->sx);}
void nps64_ui_quad(const void *vertices,uint32_t color,float light,const uint32_t *pixels,int tw,int th,bool mirror,float floor_y,float fade,float opacity){
 const Vertex *v=vertices;float area=edge(v,v+1,v+2);if(fabsf(area)<.01f)return;
 float lx=v[0].sx,hx=lx,ly=v[0].sy,hy=ly;for(unsigned i=1;i<4;i++){lx=fminf(lx,v[i].sx);hx=fmaxf(hx,v[i].sx);ly=fminf(ly,v[i].sy);hy=fmaxf(hy,v[i].sy);}
 lx=floorf(lx);hx=ceilf(hx)+1;ly=fmaxf(mirror?floor_y:0,floorf(ly));hy=fminf(mirror?ceilf(floor_y+fade):720,ceilf(hy)+1);
 if(hx<=0||lx>=1280||hy<=ly||hy<=0||ly>=720)return;
 Command *c=command(2,lx,ly,hx-lx,hy-ly,color);if(!c)return;
 c->aux[0]=fmaxf(0,fminf(light,1.35f));c->aux[1]=opacity;c->aux[2]=floor_y;c->aux[3]=fade;c->tag[3]=mirror?2:0;
 float sign=area>0?1:-1;
 for(unsigned i=0;i<4;i++){const Vertex *a=v+i,*b=v+((i+1)&3);float *e=c->edge[i];e[0]=(b->sy-a->sy)*sign;e[1]=(a->sx-b->sx)*sign;e[2]=-a->sx*e[0]-a->sy*e[1];e[3]=.25f*(fabsf(e[0])+fabsf(e[1]));}
 if(!pixels||tw<=0||th<=0)return;
 c->tag[2]=texture(pixels,tw,th,tw,0);c->tag[3]|=1;
 float inv=1/area,wa=(v[2].sy-v[1].sy)*inv,wb=(v[1].sx-v[2].sx)*inv,wc=-v[1].sx*wa-v[1].sy*wb;
 float va=(v[0].sy-v[2].sy)*inv,vb=(v[2].sx-v[0].sx)*inv,vc=-v[2].sx*va-v[2].sy*vb;
 for(int k=0;k<3;k++){float a=v[0].inv_z*(k==0?v[0].u:k==1?v[0].v:1),b=v[1].inv_z*(k==0?v[1].u:k==1?v[1].v:1),d=v[2].inv_z*(k==0?v[2].u:k==1?v[2].v:1);c->plane[k][0]=wa*(a-d)+va*(b-d);c->plane[k][1]=wb*(a-d)+vb*(b-d);c->plane[k][2]=d+wc*(a-d)+vc*(b-d);}
 c->plane[0][3]=(float)tw;c->plane[1][3]=(float)th;
}
void nps64_ui_polygon(const void *vertices,int n,uint32_t color,bool mirror,float floor_y,float opacity){
 const Vertex *v=vertices;float lo=v[0].sy,hi=lo,lx=v[0].sx,hx=lx;
 for(int i=1;i<n;i++){lo=fminf(lo,v[i].sy);hi=fmaxf(hi,v[i].sy);lx=fminf(lx,v[i].sx);hx=fmaxf(hx,v[i].sx);}
 int y0=(int)fmaxf(mirror?floor_y:0,floorf(lo)),y1=(int)fminf(mirror?fminf(719,ceilf(floor_y+92)-1):719,ceilf(hi));
 if(y1<y0)return;unsigned words=(unsigned)(y1-y0+1)*4;
 if(words>SPAN_WORDS-s.span_used){s.failed=true;return;}
 Command *c=command(3,floorf(lx),(float)y0,ceilf(hx)-floorf(lx)+1,(float)(y1-y0+1),color);if(!c)return;
 c->tag[2]=TEX_WORDS+s.span_used;c->tag[3]=mirror?2:0;c->aux[1]=opacity;c->aux[2]=floor_y;
 float *spans=(float*)((uint32_t*)s.tex.pixels+TEX_WORDS+s.span_used);s.span_used+=words;
 for(int y=y0;y<=y1;y++)for(int k=0;k<2;k++){
  float left=1e9f,right=-1e9f,sy=y+.25f+.5f*k;
  for(int i=0;i<n;i++){const Vertex *a=v+i,*b=v+(i+1)%n;if((a->sy<=sy&&b->sy>sy)||(b->sy<=sy&&a->sy>sy)){float x=a->sx+(sy-a->sy)*(b->sx-a->sx)/(b->sy-a->sy);left=fminf(left,x);right=fmaxf(right,x);}}
  *spans++=left;*spans++=right;
 }
}
void nps64_ui_snapshot(void){command(6,0,0,1280,720,0);}
void nps64_ui_finish(float ui_fade,float cx,float cy,float zoom,float fade){
 if(ui_fade>0)command(7,0,0,1280,720,(unsigned)(ui_fade*255));s.camera[0]=cx;s.camera[1]=cy;s.camera[2]=zoom;s.finish[0]=(float)(unsigned)(255*fade);
}
static void bounds(const Command *c,int *x0,int *y0,int *x1,int *y1){
 *x0=(int)fmaxf(0,fminf(40,floorf(c->bounds[0]/32)));*x1=(int)fmaxf(0,fminf(40,ceilf(c->bounds[2]/32)));
 *y0=(int)fmaxf(0,fminf(45,floorf(c->bounds[1]/16)));*y1=(int)fmaxf(0,fminf(45,ceilf(c->bounds[3]/16)));
}
bool nps64_ui_present(void){
 if(!s.active)return true;if(s.failed)goto fail;
 uint32_t *bins=s.bins.pixels;memset(bins,0,TILE_COUNT*2*4);Command *cmds=s.draws.pixels;
 for(unsigned i=0;i<s.count;i++){int x0,y0,x1,y1;bounds(cmds+i,&x0,&y0,&x1,&y1);for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)bins[(y*40+x)*2+1]++;}
 unsigned at=TILE_COUNT*2;
 for(unsigned t=0;t<TILE_COUNT;t++){bins[t*2]=at;if(bins[t*2+1]>BIN_WORDS-at)goto fail;at+=bins[t*2+1];bins[t*2+1]=0;}
 for(unsigned i=0;i<s.count;i++){int x0,y0,x1,y1;bounds(cmds+i,&x0,&y0,&x1,&y1);for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){unsigned t=(unsigned)(y*40+x)*2;bins[bins[t]+bins[t+1]++]=i;}}
 void *output=s.output[s.index].pixels;
 if(s.external&&(!platform_gpu_scanout_acquire||!platform_gpu_scanout_acquire(output)))goto fail;
 CHECK(s.ResetCommandPool(s.device,s.commands,0));VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};CHECK(s.BeginCommandBuffer(s.command,&begin));
 VkMemoryBarrier before={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_HOST_WRITE_BIT,.dstAccessMask=VK_ACCESS_SHADER_READ_BIT};
 s.CmdPipelineBarrier(s.command,VK_PIPELINE_STAGE_HOST_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,1,&before,0,NULL,0,NULL);
 s.CmdBindPipeline(s.command,VK_PIPELINE_BIND_POINT_COMPUTE,s.pipeline);s.CmdBindDescriptorSets(s.command,VK_PIPELINE_BIND_POINT_COMPUTE,s.layout,0,1,s.sets+s.index,0,NULL);
 float push[8];memcpy(push,s.camera,16);memcpy(push+4,s.finish,16);s.CmdPushConstants(s.command,s.layout,VK_SHADER_STAGE_COMPUTE_BIT,0,32,push);
 s.CmdDispatch(s.command,160,90,1);VkMemoryBarrier after={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_SHADER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};
 s.CmdPipelineBarrier(s.command,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&after,0,NULL,0,NULL);
 CHECK(s.EndCommandBuffer(s.command));CHECK(s.ResetFences(s.device,1,&s.fence));VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&s.command};
 double built=platform_time();CHECK(s.QueueSubmit(s.queue,1,&submit,s.fence));CHECK(s.WaitForFences(s.device,1,&s.fence,VK_TRUE,5000000000ULL));
 double finished=platform_time();
 if(s.external){if(!platform_gpu_scanout_select||!platform_gpu_scanout_select(output))goto fail;}
 else memcpy(platform_framebuffer(),output,1280*720*4);
 s.cpu_ms+=(built-s.draw_started)*1000;s.gpu_ms+=(finished-built)*1000;s.max_ms=fmax(s.max_ms,(finished-s.draw_started)*1000);
 if(++s.frames==120){nps64_log("[ui-vulkan] frames=120 commands=%u tile_refs=%u record_ms=%.3f submit_wait_ms=%.3f max_ms=%.3f texture_MiB=%.2f\n",s.count,at-TILE_COUNT*2,s.cpu_ms/120,s.gpu_ms/120,s.max_ms,s.tex_used*4./1048576);s.frames=0;s.cpu_ms=s.gpu_ms=s.max_ms=0;}
 s.index=(s.index+1)%3;s.active=false;return true;
fail:s.active=false;s.failed=true;nps64_log("[ui-vulkan] frame failed; aborting before unsafe reuse\n");return false;
}
