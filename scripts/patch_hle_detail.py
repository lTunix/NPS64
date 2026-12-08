#!/usr/bin/env python3
"""Opt-in sampled geometry timings; no instrumentation in ordinary builds."""
from pathlib import Path
import sys
root=Path(sys.argv[1]).resolve();project=Path(__file__).resolve().parents[1]
if root==project/'vendor/parallel-n64':raise SystemExit('Use a build copy')
p=root/'mupen64plus-video-angrylion/rdp_emit_frontend.c';s=p.read_text()
marker='/* NPS64 opt-in sampled geometry timings. */'
if marker not in s:
 anchor='/* read a signed 16-bit big-endian halfword from RDRAM (N64 byte order) */'
 assert s.count(anchor)==1
 prefix='''/* NPS64 opt-in sampled geometry timings. */
#ifdef NPS64_HLE_DETAIL_PROFILE
#include <time.h>
#include <stdatomic.h>
static atomic_ullong nps64_detail_ns[2];
static atomic_uint nps64_detail_samples[2];
static unsigned nps64_detail_counter[2];
static uint64_t nps64_detail_clock(void)
{
    struct timespec t;
    if(clock_gettime(CLOCK_MONOTONIC,&t))return 0;
    return (uint64_t)t.tv_sec*UINT64_C(1000000000)+(uint64_t)t.tv_nsec;
}
void nps64_hle_detail_take(double *vertex,double *triangle,unsigned *vs,unsigned *ts)
{
    *vertex=(double)atomic_exchange_explicit(&nps64_detail_ns[0],0,memory_order_relaxed)*32/1e9;
    *triangle=(double)atomic_exchange_explicit(&nps64_detail_ns[1],0,memory_order_relaxed)*128/1e9;
    *vs=atomic_exchange_explicit(&nps64_detail_samples[0],0,memory_order_relaxed);
    *ts=atomic_exchange_explicit(&nps64_detail_samples[1],0,memory_order_relaxed);
}
#define gsp_vertex nps64_detail_vertex_impl
#define gsp_triangle nps64_detail_triangle_impl
#endif

'''
 s=s.replace(anchor,prefix+anchor,1)
 s+='''
#ifdef NPS64_HLE_DETAIL_PROFILE
#undef gsp_vertex
#undef gsp_triangle
void gsp_vertex(GSPState *s,const unsigned char *r,unsigned addr,int n,int v0)
{
    unsigned sample=(++nps64_detail_counter[0]&31u)==0;
    uint64_t begin=sample?nps64_detail_clock():0,end;
    nps64_detail_vertex_impl(s,r,addr,n,v0);
    if(sample){end=nps64_detail_clock();if(begin&&end>=begin){
        atomic_fetch_add_explicit(&nps64_detail_ns[0],end-begin,memory_order_relaxed);
        atomic_fetch_add_explicit(&nps64_detail_samples[0],1,memory_order_relaxed);}}
}
int gsp_triangle(GSPState *s,int32_t *cmd,int a,int b,int c,int tex,int z)
{
    unsigned sample=(++nps64_detail_counter[1]&127u)==0;
    uint64_t begin=sample?nps64_detail_clock():0,end;
    int words=nps64_detail_triangle_impl(s,cmd,a,b,c,tex,z);
    if(sample){end=nps64_detail_clock();if(begin&&end>=begin){
        atomic_fetch_add_explicit(&nps64_detail_ns[1],end-begin,memory_order_relaxed);
        atomic_fetch_add_explicit(&nps64_detail_samples[1],1,memory_order_relaxed);}}
    return words;
}
#endif
'''
 p.write_text(s)
print('Opt-in sampled HLE geometry timing prepared in',root)

# Version 2: kernel clock_gettime overhead is material for tiny PS4 helpers.
s=p.read_text()
if 'nps64_hle_profile_clock_ns' not in s:
    s=s.replace('static unsigned nps64_detail_counter[2];', 'static unsigned nps64_detail_counter[2]={0x9e3779b9u,0x85ebca6bu};\nstatic uint64_t nps64_detail_clock_overhead;\nextern uint64_t nps64_hle_profile_clock_ns(void) __attribute__((weak));')
    s=s.replace('    struct timespec t;\n    if(clock_gettime', '    struct timespec t;\n    if(nps64_hle_profile_clock_ns)return nps64_hle_profile_clock_ns();\n    if(clock_gettime',1)
    anchor='    *vertex=(double)atomic_exchange_explicit'
    pos=s.index(anchor)
    s=s[:pos]+'''    unsigned i;uint64_t minimum=UINT64_MAX;
    for(i=0;i<32;i++){uint64_t a=nps64_detail_clock(),b=nps64_detail_clock();if(b>=a && b-a<minimum)minimum=b-a;}
    if(minimum!=UINT64_MAX)nps64_detail_clock_overhead=minimum;
'''+s[pos:]
    s=s.replace('unsigned sample=(++nps64_detail_counter[0]&31u)==0;', 'unsigned sample_bits=nps64_detail_counter[0];sample_bits^=sample_bits<<13;sample_bits^=sample_bits>>17;sample_bits^=sample_bits<<5;nps64_detail_counter[0]=sample_bits;\n    unsigned sample=(sample_bits&31u)==0;')
    s=s.replace('unsigned sample=(++nps64_detail_counter[1]&127u)==0;', 'unsigned sample_bits=nps64_detail_counter[1];sample_bits^=sample_bits<<13;sample_bits^=sample_bits>>17;sample_bits^=sample_bits<<5;nps64_detail_counter[1]=sample_bits;\n    unsigned sample=(sample_bits&127u)==0;')
    s=s.replace('end-begin,memory_order_relaxed)', '(end-begin>nps64_detail_clock_overhead?end-begin-nps64_detail_clock_overhead:0),memory_order_relaxed)')
    p.write_text(s)

s=p.read_text()
for slot in (0,1):
    s=s.replace(f'unsigned r=nps64_detail_counter[{slot}];r^=r<<13;r^=r>>17;r^=r<<5;nps64_detail_counter[{slot}]=r;',f'unsigned sample_bits=nps64_detail_counter[{slot}];sample_bits^=sample_bits<<13;sample_bits^=sample_bits>>17;sample_bits^=sample_bits<<5;nps64_detail_counter[{slot}]=sample_bits;')
s=s.replace('unsigned sample=(r&31u)==0;', 'unsigned sample=(sample_bits&31u)==0;').replace('unsigned sample=(r&127u)==0;', 'unsigned sample=(sample_bits&127u)==0;')
p.write_text(s)
