#include "draw_distance_sm64.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
static unsigned writes;static unsigned char *ram;
static void word(unsigned a,uint32_t v){memcpy(ram+a,&v,4);}
static void write_half(void *ctx,uint32_t address,uint16_t value){assert(ctx==ram);unsigned offset=(address&0xffffff)^2;memcpy(ram+offset,&value,2);writes++;}
static void seed(void){word(0x2abf0c,0x27bdffd8);word(0x2abf10,0xafbf001c);word(0x2abf54,0x3c0144fa);word(0x2abf58,0x44813000);word(0x2abf5c,0xc5e4015c);word(0x2abf60,0x4606203c);word(0x2abfe4,0x3c018033);word(0x2abfe8,0xc42a7990);word(0x337990,0x45034000);}
int main(void){
 ram=calloc(1,4*1024*1024);assert(ram);assert(!nps64_sm64_distance_apply(ram,4*1024*1024,1,write_half,ram)&&!writes);
 seed();assert(nps64_sm64_distance_apply(ram,4*1024*1024,0,write_half,ram)==1&&!writes);
 for(unsigned i=0;i<20;i++){
  unsigned before=writes;assert(nps64_sm64_distance_apply(ram,4*1024*1024,1,write_half,ram)==1&&writes==before+2);
  assert(nps64_distance_word(ram,0x2abf54)==0x3c01457a&&nps64_distance_word(ram,0x337990)==0x45834000);
  assert(nps64_sm64_distance_apply(ram,4*1024*1024,1,write_half,ram)==1&&writes==before+2);
  assert(nps64_sm64_distance_apply(ram,4*1024*1024,0,write_half,ram)==1&&writes==before+4);
 }
 word(0x2abf58,0xdeadbeef);unsigned before=writes;assert(nps64_sm64_distance_apply(ram,4*1024*1024,1,write_half,ram)==-1&&writes==before);
 seed();word(0x337990,0x00001234);assert(nps64_sm64_distance_apply(ram,4*1024*1024,1,write_half,ram)==-1&&writes==before);
 assert(!nps64_sm64_distance_apply(ram,0x337990,1,write_half,ram));free(ram);
 puts("PASS draw distance: resident code guards, enable/disable, repeat cycles, no repeated writes, fresh patched-state restoration and incompatible RAM rejected");return 0;
}
