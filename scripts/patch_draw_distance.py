#!/usr/bin/env python3
"""Add a guarded optional SM64 radius profile without user-cheat entries."""
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
def patch(path):
    root=Path(path)
    header=root/'mupen64plus-core/src/main/draw_distance_sm64.h'
    source=ROOT/'src/draw_distance_sm64.h'
    if not header.exists() or header.read_bytes()!=source.read_bytes():header.write_bytes(source.read_bytes())
    p=root/'mupen64plus-core/src/main/cheat.c';s=p.read_text()
    if '/* NPS64 distance writer */' not in s:
        anchor='void cheat_apply_cheats('
        assert s.count(anchor)==1
        s=s.replace(anchor,'''/* NPS64 distance writer */
    static void nps64_distance_write(void *context,uint32_t address,uint16_t value){
        execute_cheat((struct r4300_core*)context,address,value,NULL);
    }
    int nps64_sm64_distance_update(struct r4300_core *cpu,int expanded){
        if(!cpu||!cpu->rdram)return 0;
        return nps64_sm64_distance_apply(cpu->rdram->dram,cpu->rdram->dram_size,expanded,nps64_distance_write,cpu);
    }

    '''+anchor)
    if '#include "draw_distance_sm64.h"' not in s:s='#include "draw_distance_sm64.h"\n'+s
    if p.read_text()!=s:p.write_text(s)
    p=root/'libretro/libretro.c';s=p.read_text()
    api='''/* NPS64 distance API */
    static int nps64_distance_supported,nps64_distance_expanded;
    void nps64_draw_distance_set(int supported,int expanded){
        nps64_distance_supported=supported!=0;nps64_distance_expanded=expanded!=0;
    }
    int nps64_draw_distance_update(void){
        extern int nps64_sm64_distance_update(struct r4300_core*,int);
        if(!nps64_distance_supported)return 0;
        return nps64_sm64_distance_update(&g_dev.r4300,nps64_distance_expanded);
    }
    /* NPS64 distance API end */
    '''
    if '/* NPS64 distance API */' not in s:
        anchor='\nvoid vbo_disable' if '\nvoid vbo_disable' in s else '\nvoid retro_init(void)'
        assert s.count(anchor)==1;s=s.replace(anchor,'\n'+api+anchor)
    if p.read_text()!=s:p.write_text(s)
    print('Prepared optional SM64 draw distance profile in',root)

if __name__=="__main__":patch(sys.argv[1])
