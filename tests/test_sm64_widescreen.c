#include "widescreen_sm64.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static float bits_float(uint32_t bits){float value;memcpy(&value,&bits,4);return value;}
int main(void){
 uint32_t words[4]={0,0xa7a9000c,0x97aa000c,0x46002187};
 const uint32_t sites[4]={0x8127d58c,0x8127d590,0x8127d594,0x8127d5b0};
 const char *text=NPS64_SM64_WIDE_CODE;
 while(*text){unsigned address,value;int used=0;assert(sscanf(text,"%x %x %n",&address,&value,&used)==2&&used>0);text+=used;
  for(unsigned i=0;i<4;i++)if(address==sites[i]||address==sites[i]+2){
   unsigned shift=address==sites[i]?16:0;words[i]=(words[i]&~(0xffffu<<shift))|(value<<shift);
  }
 }
 /* Decode and execute the real replacement instructions. The removed
  * stack round-trip must still produce exactly LHU(SH(angle)). */
 for(unsigned angle=0;angle<65536;angle++){
  uint32_t reg[32]={0};float fp[32]={0};reg[9]=0xa5000000u|angle;fp[4]=-800;
  for(unsigned i=0;i<4;i++){
   uint32_t ins=words[i],op=ins>>26,rs=(ins>>21)&31,rt=(ins>>16)&31,rd=(ins>>11)&31;
   if(op==15)reg[rt]=(ins&65535)<<16;
   else if(op==12)reg[rt]=reg[rs]&(ins&65535);
   else if(op==17&&rs==4)fp[rd]=bits_float(reg[rt]);
   else if(op==17&&rs==16&&(ins&63)==2)fp[(ins>>6)&31]=fp[rd]*fp[rt];
   else assert(!"Unexpected culling instruction");
  }
  assert(reg[10]==angle&&reg[9]==(0xa5000000u|angle));
  assert(fp[4]==-800&&fp[6]==800*bits_float(0x3fe30000));
 }
 const double pi=acos(-1.0);
 double old_angle=(60.0/2+1)*3.5*pi/180;
 assert(tan(old_angle)<0); /* Original mansion regression. */
 for(unsigned fov=30;fov<=90;fov++){
  double angle=(fov/2.0+1)*pi/180;
  double edge=800*bits_float(0x3fe30000)*tan(angle);
  assert(isfinite(edge)&&edge>0);
 }
 puts("PASS SM64 culling: actual MIPS patch, 65536 angle round-trips, positive frustum at FOV 30..90");
}
