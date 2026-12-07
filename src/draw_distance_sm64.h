/* Verified SM64 USA rev0 coin-formation radius, independent of projection. */
/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef NPS64_DRAW_DISTANCE_SM64_H
#define NPS64_DRAW_DISTANCE_SM64_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
typedef void (*Nps64DistanceWrite)(void*,uint32_t,uint16_t);
static inline uint32_t nps64_distance_word(const void *ram,size_t offset){uint32_t value;memcpy(&value,(const unsigned char*)ram+offset,4);return value;}
/* 0: not resident, -1: unexpected code (no writes), 1: verified/applied.
 * Writes go through the core's GameShark RAM writer for JIT invalidation, but
 * there is no cheat entry or shared user-cheat slot. Restore also accepts a
 * first-loaded save state containing the extended constants. */
static inline int nps64_sm64_distance_apply(const void *ram,size_t size,int expanded,Nps64DistanceWrite write,void *ctx){
    if(!ram||size<0x337994||!write)return 0;
    uint32_t start=nps64_distance_word(ram,0x2abf0c);
    if(!start)return 0;
    if(start!=0x27bdffd8||nps64_distance_word(ram,0x2abf10)!=0xafbf001c||
       nps64_distance_word(ram,0x2abf58)!=0x44813000||
       nps64_distance_word(ram,0x2abf5c)!=0xc5e4015c||
       nps64_distance_word(ram,0x2abf60)!=0x4606203c||
       nps64_distance_word(ram,0x2abfe4)!=0x3c018033||
       nps64_distance_word(ram,0x2abfe8)!=0xc42a7990)return -1;
    uint32_t spawn=nps64_distance_word(ram,0x2abf54),despawn=nps64_distance_word(ram,0x337990);
    if((spawn!=0x3c0144fa&&spawn!=0x3c01457a)||(despawn!=0x45034000&&despawn!=0x45834000))return -1;
    uint32_t want_spawn=expanded?0x3c01457a:0x3c0144fa,want_despawn=expanded?0x45834000:0x45034000;
    if(spawn!=want_spawn)write(ctx,0x812abf56,(uint16_t)want_spawn);
    if(despawn!=want_despawn)write(ctx,0x81337990,(uint16_t)(want_despawn>>16));
    return 1;
}
#endif
