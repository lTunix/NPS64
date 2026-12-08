/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef NPS64_HLE_CBFD_DIRECT_H
#define NPS64_HLE_CBFD_DIRECT_H
/* CBFD vertices already contain every input consumed by the exact RSP writer.
 * Avoid constructing BridgeVertex and EmitVertex copies along that path. */
static uint64_t nps64_cbfd_direct_calls,nps64_cbfd_direct_culled;
void nps64_next_geometry_take(uint64_t *direct,uint64_t *culled)
{
    *direct=nps64_cbfd_direct_calls;*culled=nps64_cbfd_direct_culled;
    nps64_cbfd_direct_calls=nps64_cbfd_direct_culled=0;
}
static int nps64_cbfd_direct_triangle(const GSPState *s,int32_t *cmd,
    const GSPVertex *a,const GSPVertex *b,const GSPVertex *c,int textured,int zb)
{
    const GSPVertex *v[3];
    RspTriVtx r[3];
    int i,cull;
    int64_t cr;
    int32_t cross;
    static const uint32_t magic[4]={0xffff8000u,0x80000000u,0u,0x8000u};
    if(!s->cbfd || !a->rsp_ok || !b->rsp_ok || !c->rsp_ok) return -1;
    v[0]=a;v[1]=b;v[2]=c;
    for(i=0;i<3;i++) {
        int32_t x=v[i]->scr_x>>14,y=v[i]->scr_y>>14;
        if(x<-32768||x>32767||y<-32768||y>32767) return -1;
        r[i].x=(int16_t)x;r[i].y=(int16_t)y;
    }
    ++nps64_cbfd_direct_calls;
    cr=(int64_t)(r[0].x-r[1].x)*(r[0].y-r[2].y)
       +(int64_t)(r[0].x-r[2].x)*(r[1].y-r[0].y);
    cross=cr>32767?32767:cr<-32768?-32768:(int32_t)cr;
    cull=s->rs_clip_model?0:(int)((s->geometry_mode>>9)&3u);
    if(!((magic[cull]+(uint32_t)cross)&0x80000000u)||!cross) {++nps64_cbfd_direct_culled;return 0;}
    for(i=0;i<3;i++) {
        r[i].z=v[i]->scr_z;
        r[i].r=(v[i]->r>>16)&255;r[i].g=(v[i]->g>>16)&255;
        r[i].b=(v[i]->b>>16)&255;r[i].a=(v[i]->a>>16)&255;
        r[i].s=v[i]->sv;r[i].t=v[i]->tv;
        r[i].invw=v[i]->rsp_invw;r[i].pw=v[i]->rs_pw;r[i].flat2d=v[i]->flat2d;
    }
    return rsp_tri_write(cmd,r,r+1,r+2,textured,zb,
        !!(s->geometry_mode&4u),!!(s->geometry_mode&0x00200000u),s->tex_tile,s->tex_level,
        s->viewport.tri_dx_scale?s->viewport.tri_dx_scale:0x4000,
        s->viewport.tri_idy_scale?s->viewport.tri_idy_scale:8,
        s->viewport.tri_frac_mask?s->viewport.tri_frac_mask:(int32_t)0xffff,
        s->viewport.tri_vcr_bound?s->viewport.tri_vcr_bound:0x1cc);
}

#endif
