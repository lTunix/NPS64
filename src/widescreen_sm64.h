/* SM64 USA rev0: widen the horizontal culling bound, never the FOV angle. */
#ifndef NPS64_WIDESCREEN_SM64_H
#define NPS64_WIDESCREEN_SM64_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

/* The projection uses 0x3fe30000 (1.7734375). Use that same factor for
 * -cameraZ before sin/cos. Reuse the dead angle store/load and its NOP;
 * AT and f18 are dead at these sites. Keep the original near/far tests. */
#define NPS64_SM64_WIDE_CODE \
 "8127D55E 4700 " \
 "8127D58C 3C01 8127D58E BFE3 " \
 "8127D590 312A 8127D592 FFFF " \
 "8127D594 4481 8127D596 9000 " \
 "8127D5B0 4612 8127D5B2 2182 " \
 "8127BD20 3C07 8127BD22 3FE3 " \
 "D11A3E40 8FA7 811A3E40 3C07 D11A3E42 0054 811A3E42 3FE3"

/* Verified original instructions, also needed when the first loaded state
 * already contains a patch. This table applies only to the hidden profile. */
static inline int nps64_sm64_wide_original(uint32_t address,uint32_t value,uint16_t *original) {
 static const struct {uint32_t address;uint16_t patched,original;} sites[]={
  {0x8127d55e,0x4700,0x4700},
  {0x8127d58c,0x3c01,0x0000},{0x8127d58e,0xbfe3,0x0000},
  {0x8127d590,0x312a,0xa7a9},{0x8127d592,0xffff,0x000c},
  {0x8127d594,0x4481,0x97aa},{0x8127d596,0x9000,0x000c},
  {0x8127d5b0,0x4612,0x4600},{0x8127d5b2,0x2182,0x2187},
  {0x8127bd20,0x3c07,0x8fa7},{0x8127bd22,0x3fe3,0x0034}
 };
 for(unsigned i=0;i<sizeof(sites)/sizeof(*sites);i++)
  if(address==sites[i].address&&value==sites[i].patched){*original=sites[i].original;return 1;}
 return 0;
}
static inline int nps64_sm64_wide_ready(const void *ram,size_t size) {
 if(!ram||size<0x27d600)return 0;
 const unsigned char *p=ram;uint32_t angle,transfer,next;
 memcpy(&angle,p+0x27d55c,4);memcpy(&transfer,p+0x27d560,4);memcpy(&next,p+0x27bd24,4);
 return (angle==0x3c014700||angle==0x3c0147e0)&&transfer==0x44819000&&next==0x46809120;
}
#endif
