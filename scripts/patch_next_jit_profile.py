#!/usr/bin/env python3
"""Native-only basic-block execution counts; not a PS4 performance build."""
from pathlib import Path
import sys


def patch(root):
    p=Path(root)/'mupen64plus-core/src/device/r4300/new_dynarec/new_dynarec.c'
    s=p.read_text()
    if 'NPS64 native MIPS block profiler' in s:return
    prefix='''
/* NPS64 native MIPS block profiler: preserves every host register and flags. */
#ifdef __ORBIS__
#error Native profiling instrumentation must never enter a PS4 package.
#endif
#define NPS64_PROFILE_SLOTS 65536u
struct Nps64ProfileBlock {uint32_t pc,signature,words[16],length;};
static struct Nps64ProfileBlock nps64_profile_blocks[NPS64_PROFILE_SLOTS];
static uint32_t nps64_profile_counts[NPS64_PROFILE_SLOTS];
static unsigned nps64_profile_dropped;
static int nps64_profile_enabled;
void nps64_jit_profile_reset(void) {memset(nps64_profile_counts,0,sizeof(nps64_profile_counts));}
static uint32_t *nps64_profile_slot(uint32_t pc,const uint32_t *code,unsigned left)
{
    unsigned length=left<16?left:16,i;uint32_t signature=2166136261u;
    for(i=0;i<length;i++)signature=(signature^code[i])*16777619u;
    unsigned slot=((pc>>2)*2654435761u^signature)&(NPS64_PROFILE_SLOTS-1);
    for(i=0;i<NPS64_PROFILE_SLOTS;i++,slot=(slot+1)&(NPS64_PROFILE_SLOTS-1)) {
        struct Nps64ProfileBlock *b=&nps64_profile_blocks[slot];
        if(!b->pc) {b->pc=pc;b->signature=signature;b->length=length;memcpy(b->words,code,length*4);return &nps64_profile_counts[slot];}
        if(b->pc==pc&&b->signature==signature)return &nps64_profile_counts[slot];
    }
    ++nps64_profile_dropped;return NULL;
}
__attribute__((destructor))static void nps64_profile_save(void)
{
    const char *path=getenv("NPS64_JIT_PROFILE_PATH");if(!path)return;
    FILE *f=fopen(path,"w");if(!f)return;unsigned i,j;
    fprintf(f,"DROPPED %u\\n",nps64_profile_dropped);
    for(i=0;i<NPS64_PROFILE_SLOTS;i++)if(nps64_profile_counts[i]) {
        struct Nps64ProfileBlock *b=&nps64_profile_blocks[i];
        fprintf(f,"%08x %u %u",b->pc,nps64_profile_counts[i],b->length);
        for(j=0;j<b->length;j++)fprintf(f," %08x",b->words[j]);
        fprintf(f,"\\n");
    }
    fclose(f);
}
'''
    anchor='static size_t dynarec_host_page_size(void)'
    assert s.count(anchor)==1
    s=s.replace(anchor,prefix+'\n'+anchor)
    anchor='void new_dynarec_init(void)\n{'
    assert s.count(anchor)==1
    s=s.replace(anchor,anchor+'\n  nps64_profile_enabled=getenv("NPS64_JIT_PROFILE_PATH")!=NULL;')
    anchor='      instr_addr[i]=(uintptr_t)out;'
    assert s.count(anchor)==1
    s=s.replace(anchor,anchor+'''
      if(nps64_profile_enabled && (i==0 || bt[i])) {
        uint32_t *counter=nps64_profile_slot(start+i*4,source+i,(unsigned)(slen-i));
        if(counter) {
          intptr_t rip=(intptr_t)out-(intptr_t)base_addr+(intptr_t)base_addr_rx;
          int64_t displacement=(intptr_t)counter-rip-7;
          if(displacement>=INT32_MIN&&displacement<=INT32_MAX) {
            output_byte(0x9c); /* pushfq */
            output_byte(0xff);output_byte(0x05);output_w32((uint32_t)(int32_t)displacement);
            output_byte(0x9d); /* popfq */
          }
        }
      }
''')
    p.write_text(s)


if __name__=='__main__':patch(Path(sys.argv[1]))
