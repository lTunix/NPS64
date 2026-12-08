#include "rdp_emit_frontend.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern void nps64_hle_detail_take(double*,double*,unsigned*,unsigned*);
extern int nps64_reference_gsp_triangle(GSPState*,int32_t*,int,int,int,int,int);
static GSPState s;static unsigned char ram[1024];
int main(void){
 double vertex,triangle;unsigned vs,ts;int32_t a[GSP_TRI_CMD_WORDS],b[GSP_TRI_CMD_WORDS];
 nps64_hle_detail_take(&vertex,&triangle,&vs,&ts);assert(vertex==0&&triangle==0&&!vs&&!ts);
 gsp_init(&s);s.viewport.rsp_screen_model=1;s.geometry_mode=0x200005;
 for(unsigned n=0;n<96;n++)gsp_vertex(&s,ram,0,3,0);
 for(unsigned i=0;i<3;i++){GSPVertex*v=s.vtx+i;v->cw=65536;v->rsp_ok=1;v->rsp_invw=0x20000000;v->rs_pw=0x100000;v->scr_x=(i==1?600:100)*16384;v->scr_y=(i==2?600:100)*16384;v->scr_z=0x100000;}
 for(unsigned i=0;i<512;i++){int n=gsp_triangle(&s,a,0,1,2,1,1),m=nps64_reference_gsp_triangle(&s,b,0,1,2,1,1);assert(n==m&&n>0&&!memcmp(a,b,(size_t)n*4));}
 nps64_hle_detail_take(&vertex,&triangle,&vs,&ts);assert(vertex>0&&triangle>0&&vs>0&&vs<10&&ts>0&&ts<15);
 nps64_hle_detail_take(&vertex,&triangle,&vs,&ts);assert(vertex==0&&triangle==0&&!vs&&!ts);
 puts("PASS HLE profiling: sampled counts, timer accumulation/reset, identical emitted commands");
}
