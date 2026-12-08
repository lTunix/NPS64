#define _POSIX_C_SOURCE 200809L
#include "triangle_batch.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdatomic.h>
#include <time.h>
static unsigned sequence;
static atomic_uint slow_started;
int nps64_triangle_standard(void){return 1;}
static int reference(int32_t *out,const Nps64TriangleInput *in)
{
    unsigned i;uint32_t v=(uint32_t)in->tile;
    if(!(v%7))return 0;
    out[0]=(int32_t)0xcf000000;
    for(i=1;i<44;i++)out[i]=(int32_t)(v*131u+i*17u+(unsigned)in->vertex[0].s);
    return 44;
}
int nps64_triangle_compute(int32_t *out,const Nps64TriangleInput *in)
{
    if((uint32_t)in->tile>=0x70000000u) {
        struct timespec delay={0,2000000};atomic_fetch_add(&slow_started,1);nanosleep(&delay,NULL);
    }
    return reference(out,in);
}
static void append_job(uint32_t *packet,unsigned *used,uint32_t *expected,unsigned *size)
{
    Nps64TriangleInput input={0};int32_t cmd[44],ref[44];int n;
    input.tile=(int)++sequence;input.vertex[0].s=(int)sequence*3;
    n=reference(ref,&input);
    assert(nps64_triangle_enqueue(cmd,&input));
    memset(&input,0xa5,sizeof input); /* A job must own its input snapshot. */
    memcpy(packet+*used,cmd,sizeof cmd);*used+=44;
    if(n){memcpy(expected+*size,ref,(size_t)n*4);*size+=(unsigned)n;}
}
int main(void)
{
    uint32_t packet[32768],expected[32768],pending[44],copy[44];
    unsigned used,size,bytes,i,j;uint64_t a,b,c;
    alarm(20);assert(!setenv("NPS64_TRIANGLE_WORKERS","2",1));
    for(i=0;i<120;i++) {
        used=size=0;
        for(j=0;j<500;j++) {
            append_job(packet,&used,expected,&size);
            if(j%11==0){packet[used++]=expected[size++]=0xe7000000;packet[used++]=expected[size++]=0;}
        }
        /* The caller has produced the next fan before the previous FIFO
         * overflow is drained. Its token must remain valid after that drain. */
        unsigned extra=0,extra_size=0;
        uint32_t extra_ref[44];append_job(pending,&extra,extra_ref,&extra_size);
        bytes=used*4;assert(nps64_triangle_resolve((unsigned char*)packet,&bytes));
        assert(bytes==size*4&&!memcmp(packet,expected,bytes));
        bytes=sizeof pending;assert(nps64_triangle_resolve((unsigned char*)pending,&bytes));
        assert(bytes==extra_size*4&&!memcmp(pending,extra_ref,bytes));
    }
    used=size=0;append_job(packet,&used,expected,&size);memcpy(copy,packet,sizeof copy);
    memcpy(packet+44,packet,44*4);bytes=88*4;
    assert(!nps64_triangle_resolve((unsigned char*)packet,&bytes));assert(!memcmp(packet,copy,sizeof copy));
    bytes=44*4;assert(nps64_triangle_resolve((unsigned char*)packet,&bytes));
    nps64_triangle_stats(&a,&b,&c);assert(a==60121&&b==241);printf("Triangle pool: jobs=%llu flushes=%llu waits=%llu; FIFO order, compaction, pending fan and wrap PASS\n",(unsigned long long)a,(unsigned long long)b,(unsigned long long)c);
    used=size=0;atomic_store(&slow_started,0);
    for(i=0;i<16;i++) {
        Nps64TriangleInput input={0};int32_t cmd[44],ref[44];input.tile=(int)(0x70000000u+i);
        int n=reference(ref,&input);atomic_store(&slow_started,0);
        assert(nps64_triangle_enqueue(cmd,&input));memcpy(packet+used,cmd,sizeof cmd);used+=44;
        if(n){memcpy(expected+size,ref,(size_t)n*4);size+=(unsigned)n;}
    }
    while(atomic_load(&slow_started)<2) {struct timespec tick={0,10000};nanosleep(&tick,NULL);}
    bytes=used*4;assert(nps64_triangle_resolve((unsigned char*)packet,&bytes));
    assert(bytes==size*4&&!memcmp(packet,expected,bytes));
    nps64_triangle_stats(&a,&b,&c);assert(a==16&&b==1&&c>0); /* The pending tail is resolved safely. */
    nps64_triangle_shutdown();
    used=size=0;append_job(packet,&used,expected,&size);
    bytes=sizeof copy;assert(!nps64_triangle_resolve((unsigned char*)copy,&bytes));
    used=size=0; /* packet still owns its one queued job */
    Nps64TriangleInput current={0};current.tile=(int)sequence;current.vertex[0].s=(int)sequence*3;
    size=(unsigned)reference((int32_t*)expected,&current);used=44;
bytes=used*4;assert(nps64_triangle_resolve((unsigned char*)packet,&bytes));assert(bytes==size*4&&!memcmp(packet,expected,bytes));
    nps64_triangle_shutdown();alarm(0);return 0;
}
