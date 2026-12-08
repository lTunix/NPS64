#!/usr/bin/env python3
"""Stream exact, stateless CBFD triangle jobs without changing RDP ordering."""
from pathlib import Path
import hashlib
import shutil


def function_end(text,start):
    pos=text.index('{',start)+1
    depth=1
    while depth:
        depth+=(text[pos]=='{')-(text[pos]=='}')
        pos+=1
    return pos


def patch(core):
    core=Path(core);project=Path(__file__).resolve().parents[1]
    emitter=core/'mupen64plus-video-angrylion'
    shutil.copyfile(project/'src/triangle_batch.h',emitter/'triangle_batch.h')
    shutil.copyfile(project/'src/triangle_batch.c',emitter/'rdp_emit_triangle_batch.c')
    p=emitter/'rdp_emit_rsp.c';s=p.read_text()
    if 'int nps64_triangle_compute(' not in s:
        start=s.index('static int nps64_rsp_tri_common(');end=function_end(s,start)
        pure=s[start:end].replace('nps64_rsp_tri_common','nps64_rsp_tri_parallel',1)
        # These registers only occur inside branches already specialized to
        # false. Localize them as an additional thread-isolation guarantee.
        pure=pure.replace('s_rs_stale_w_i','private_w_i').replace('s_rs_stale_w_f','private_w_f').replace('s_rs_stale_l_sf','private_sf').replace('s_rs_stale_l_tf','private_tf')
        pos=pure.index('{')+1
        pure=pure[:pos]+'\n    int32_t private_w_i[3]={0},private_w_f[3]={0},private_sf=0,private_tf=0;\n'+pure[pos:]
        assert 's_rs_stale' not in pure
        s+='\n#include "triangle_batch.h"\n'+pure+'''
int nps64_triangle_standard(void)
{
    return !(s_affine_tex|s_attr_lowp|s_d64_lut_sort|s_keep_degenerate|s_persp_skip|s_rs_lut_sort|s_tri_attr_rs|s_tri_attr_zboss);
}
int nps64_triangle_compute(int32_t *out,const Nps64TriangleInput *in)
{
    return nps64_rsp_tri_parallel(out,in->vertex,in->vertex+1,in->vertex+2,
        1,1,1,1,in->tile,in->level,in->dx,in->idy,in->frac,in->bound);
}
'''
        p.write_text(s)
    p=emitter/'nps64_hle_cbfd_direct.h';s=p.read_text()
    if 'nps64_triangle_enqueue' not in s:
        s='#include "triangle_batch.h"\n#include <string.h>\n'+s
        anchor='    return rsp_tri_write(cmd,r,r+1,r+2,textured,zb,'
        assert s.count(anchor)==1
        s=s.replace(anchor,'''    if(textured && zb && (s->geometry_mode&4u) && (s->geometry_mode&0x00200000u) && nps64_triangle_standard()) {
        uint64_t seq;Nps64TriangleInput *input=nps64_triangle_begin(&seq);
        if(input) {
            memcpy(input->vertex,r,sizeof r);input->tile=s->tex_tile;input->level=s->tex_level;
            input->dx=s->viewport.tri_dx_scale?s->viewport.tri_dx_scale:0x4000;
            input->idy=s->viewport.tri_idy_scale?s->viewport.tri_idy_scale:8;
            input->frac=s->viewport.tri_frac_mask?s->viewport.tri_frac_mask:(int32_t)0xffff;
            input->bound=s->viewport.tri_vcr_bound?s->viewport.tri_vcr_bound:0x1cc;
            nps64_triangle_commit(cmd,seq);return 44;
        }
    }
'''+anchor)
        p.write_text(s)
    p=emitter/'rdp_emit_hle.c';s=p.read_text()
    if 'nps64_triangle_resolve' not in s:
        s='#include "triangle_batch.h"\n#include <stdlib.h>\n'+s
        anchor='    s_backend->submit(f->storage, f->base, f->used);'
        assert s.count(anchor)==1
        s=s.replace(anchor,'''    unsigned int bytes=f->used;
    if(!nps64_triangle_resolve(f->storage,&bytes))abort();
    if(bytes)s_backend->submit(f->storage,f->base,bytes);''')
        p.write_text(s)
    p=core/'mupen64plus-rsp-hle/src/hle_plugin.c';s=p.read_text()
    if 'nps64_triangle_shutdown' not in s:
        anchor='EXPORT void CALL hleRomClosed(void)\n{'
        assert s.count(anchor)==1
        s='extern void nps64_triangle_shutdown(void);\n'+s.replace(anchor,anchor+'\n    nps64_triangle_shutdown();')
        p.write_text(s)
    p=emitter/'rdp_emit_frontend.c';s=p.read_text()
    if 'nps64_vertex_dispatch' not in s:
        vtx_hdr='''__attribute__((target("sse4.1"))) void gsp_vertex(GSPState *s, const unsigned char *rdram, unsigned int addr,
                int n, int v0)
{
    int i;
    if (!s->combined_valid)
        gsp_combine_matrices(s);

    for (i = 0; i < n; i++)'''
        vtx_rep='''#include "triangle_batch.h"
typedef struct { GSPState *s; const unsigned char *rdram; unsigned int addr; int v0; } Nps64GspVtxCtx;
static __attribute__((target("sse4.1"))) void nps64_gsp_vertex_range(GSPState *s, const unsigned char *rdram, unsigned int addr, int v0, int begin, int end)
{
    int i;
    for (i = begin; i < end; i++)'''
        assert s.count(vtx_hdr)==1
        s=s.replace(vtx_hdr,vtx_rep,1)
        vtx_end='''        vt->flat2d = 0;
    }
}

#define GEOM_ZBUFFER'''
        vtx_wrap='''        vt->flat2d = 0;
    }
}
static __attribute__((target("sse4.1"))) void nps64_gsp_vertex_trampoline(void *p, int begin, int end)
{
    Nps64GspVtxCtx *c = (Nps64GspVtxCtx *)p;
    nps64_gsp_vertex_range(c->s, c->rdram, c->addr, c->v0, begin, end);
}
__attribute__((target("sse4.1"))) void gsp_vertex(GSPState *s, const unsigned char *rdram, unsigned int addr,
                int n, int v0)
{
    if (!s->combined_valid)
        gsp_combine_matrices(s);
    if ((s->geometry_mode & 0x00020000u) && !s->lights_valid)
        gsp_light_dir_xfrm(s);
    if (n >= 8) {
        int mid = n >> 1;
        Nps64GspVtxCtx ctx = { s, rdram, addr, v0 };
        if (nps64_vertex_dispatch(nps64_gsp_vertex_trampoline, &ctx, mid, n)) {
            nps64_gsp_vertex_range(s, rdram, addr, v0, 0, mid);
            nps64_vertex_wait();
            return;
        }
    }
    nps64_gsp_vertex_range(s, rdram, addr, v0, 0, n);
}

#define GEOM_ZBUFFER'''
        assert s.count(vtx_end)==1
        s=s.replace(vtx_end,vtx_wrap,1)
        p.write_text(s)
    digest=hashlib.sha256(Path(__file__).read_bytes()+(project/'src/triangle_batch.c').read_bytes()+(project/'src/triangle_batch.h').read_bytes()).hexdigest()
    stamp=emitter/'.nps64-triangle-batch-profile'
    if not stamp.exists() or stamp.read_text().strip()!=digest:
        for name in ['rdp_emit_frontend.o','rdp_emit_rsp.o','rdp_emit_hle.o','rdp_emit_triangle_batch.o']:(emitter/name).unlink(missing_ok=True)
        (core/'mupen64plus-rsp-hle/src/hle_plugin.o').unlink(missing_ok=True)
        stamp.write_text(digest+'\n')


if __name__=='__main__':
    import sys
    patch(Path(sys.argv[1]))
