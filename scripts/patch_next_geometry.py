#!/usr/bin/env python3
"""Exact HLE geometry fast paths for the isolated Next candidate.

Keep the generic microcode path and every clipping/saturation operation.
CBFD can feed stored vertex snapshots straight to the same RSP writer.
"""
from pathlib import Path
import re, sys, shutil, hashlib

def function_end(s, a):
    i = s.index('{', a) + 1
    depth = 1
    while depth:
        depth += (s[i] == '{') - (s[i] == '}')
        i += 1
    return i

def patch(root):
    root = Path(root) / 'mupen64plus-video-angrylion'
    p = root / 'rdp_emit_rsp.c'
    s = p.read_text()
    if 'int rsp_get_vtx_invw_raw(void)' not in s:
        s = s.replace('void rsp_set_vtx_invw_raw(int on)', 'int rsp_get_vtx_invw_raw(void) { return s_vtx_invw_raw; }\nvoid rsp_set_vtx_invw_raw(int on)', 1)
        for tls_var in ['s_rs_last_ndc2z', 's_rs_last_pw', 's_rs_last_outcode']:
            s = s.replace('static int32_t ' + tls_var + ';', 'static _Thread_local int32_t ' + tls_var + ';', 1)
    if 'void rsp_vtx_get_last3(' not in s:
        s = s.replace('int32_t rsp_vtx_last_outcode(void)', 'void rsp_vtx_get_last3(int32_t *a,int32_t *b,int32_t *c){*a=s_rs_last_ndc2z;*b=s_rs_last_pw;*c=s_rs_last_outcode;}\nint32_t rsp_vtx_last_outcode(void)', 1)
        p.write_text(s)
    p = root / 'rdp_emit_bridge.c'
    s = p.read_text()
    old_wraw = '*w_raw = v->cw > 0 ? ((int64_t)(int)pn << 41) / v->cw : 0;'
    new_wraw = '*w_raw = 0; /* w_raw unused when rsp_ok==1 outside Turbo3D */\n        extern int rsp_get_vtx_invw_raw(void);\n        if (v->cw > 0 && rsp_get_vtx_invw_raw()) *w_raw = ((int64_t)(int)pn << 41) / v->cw;'
    if old_wraw in s:
        p.write_text(s.replace(old_wraw, new_wraw, 1))
    p = root / 'rdp_emit_frontend.c'
    src = p.read_text()
    if 'nps64_cbfd_attenuation' not in src:
        a = src.index('void gsp_vertex(')
        s = src
        helper = '\nstatic inline int64_t nps64_cbfd_attenuation(int32_t ca,int64_t len)\n{\n    if(len<=0)return 0x7fff;\n    if(ca==0)return 0;\n    int64_t numerator=(int64_t)ca*2048, q;\n    if(numerator>0){\n        if(len>numerator)return 0;\n        if(len<=(numerator>>15))return 0x7fff;\n    }\n    if((uint64_t)numerator<=UINT32_MAX && (uint64_t)len<=UINT32_MAX)\n        q=(uint32_t)numerator/(uint32_t)len;\n    else q=numerator/len;\n    return q>0x7fff?0x7fff:q;\n}\n'
        s = s[:a] + helper + s[a:]
        old = '                    if (len <= 0)\n                        inten = 0x7fff;\n                    else\n                    {\n                        inten = ((int64_t)s->cbfd_lca[li] << 11) / len;\n                        if (inten > 0x7fff) inten = 0x7fff;\n                    }'
        assert old in s
        s = s.replace(old, '                    inten=nps64_cbfd_attenuation(s->cbfd_lca[li],len);', 1)
        start = s.index('                for (li = last - 1; li >= 0; li--)')
        end = s.index('                if (litr > 255)', start)
        loop = s[start:end]
        for axis, k in zip('xyz', range(3)):
            old = f'                    v{axis} = ((int64_t)o{axis} + s->cbfd_cmod[{8 + k}]) * s->cbfd_cmod[{12 + k}];\n                    v{axis} = (v{axis} >> 16) - s->cbfd_lpos[li][{k}];'
            loop = loop.replace(f'                    v{axis} = ((int64_t)o{axis} + s->cbfd_cmod[{8 + k}]) * s->cbfd_cmod[{12 + k}];\n', '')
            loop = loop.replace(f'                    v{axis} = (v{axis} >> 16) - s->cbfd_lpos[li][{k}];', f'                    v{axis} = p{axis} - s->cbfd_lpos[li][{k}];')
        coords = '                if(last>0)\n                {\n                    int64_t px=(((int64_t)ox+s->cbfd_cmod[8])*s->cbfd_cmod[12])>>16;\n                    int64_t py=(((int64_t)oy+s->cbfd_cmod[9])*s->cbfd_cmod[13])>>16;\n                    int64_t pz=(((int64_t)oz+s->cbfd_cmod[10])*s->cbfd_cmod[14])>>16;\n'
        s = s[:start] + coords + loop + '                }\n' + s[end:]
        old_pos = '''                for (li = last - 1; li >= 0; li--)
                {
                    int64_t vx, vy, vz, len, inten;
                    vx = px - s->cbfd_lpos[li][0];
                    vy = py - s->cbfd_lpos[li][1];
                    vz = pz - s->cbfd_lpos[li][2];
                    len = (2 * (vx * vx + vy * vy + vz * vz)) >> 16;
                    inten=nps64_cbfd_attenuation(s->cbfd_lca[li],len);
                    if ((s->geometry_mode & 0x00400000u) && inten > 0)
                    {
                        int32_t nd = rsp_light_dirdot(nrm, s->light_dir[li]);
                        inten = (inten * nd) >> 15;
                    }'''
        new_pos = '''                for (li = last - 1; li >= 0; li--)
                {
                    int64_t vx, vy, vz, len, inten;
                    int32_t nd = 0;
                    if (s->geometry_mode & 0x00400000u)
                    {
                        nd = rsp_light_dirdot(nrm, s->light_dir[li]);
                        if (nd <= 0) continue;
                    }
                    vx = px - s->cbfd_lpos[li][0];
                    vy = py - s->cbfd_lpos[li][1];
                    vz = pz - s->cbfd_lpos[li][2];
                    len = (2 * (vx * vx + vy * vy + vz * vz)) >> 16;
                    inten=nps64_cbfd_attenuation(s->cbfd_lca[li],len);
                    if (s->geometry_mode & 0x00400000u)
                        inten = (inten * nd) >> 15;'''
        if old_pos in s:
            s = s.replace(old_pos, new_pos, 1)
        a = s.index('void gsp_vertex(')
        b = function_end(s, a)
        t = s[a:b]
        helper = '\n#include <smmintrin.h>\nstatic __m128i nps64_cbfd_add_light(__m128i sum,const int32_t *rgb,int32_t factor)\n{\n    const __m128i color=_mm_and_si128(_mm_set_epi32(0,rgb[2],rgb[1],rgb[0]),_mm_set1_epi32(255));\n    const __m128i weighted=_mm_madd_epi16(color,_mm_set1_epi32(factor));\n    return _mm_add_epi32(sum,_mm_srli_epi32(weighted,15));\n}\n'
        old = '                litr = s->light_rgb[amb][0] & 0xff;\n                litg = s->light_rgb[amb][1] & 0xff;\n                litb = s->light_rgb[amb][2] & 0xff;'
        new = '                __m128i packed_light=_mm_and_si128(_mm_set_epi32(0,s->light_rgb[amb][2],s->light_rgb[amb][1],s->light_rgb[amb][0]),_mm_set1_epi32(255));'
        assert old in t
        t = t.replace(old, new)
        for who, factor in [('last', 'dot'), ('li', 'inten')]:
            old = f'                    litr += (int32_t)(((int64_t)(s->light_rgb[{who}][0] & 0xff)\n                                       * {factor}) >> 15);\n                    litg += (int32_t)(((int64_t)(s->light_rgb[{who}][1] & 0xff)\n                                       * {factor}) >> 15);\n                    litb += (int32_t)(((int64_t)(s->light_rgb[{who}][2] & 0xff)\n                                       * {factor}) >> 15);'
            if who == 'li':
                old = '                        litr += (int32_t)(((int64_t)(s->light_rgb[li][0] & 0xff)\n                                           * inten) >> 15);\n                        litg += (int32_t)(((int64_t)(s->light_rgb[li][1] & 0xff)\n                                           * inten) >> 15);\n                        litb += (int32_t)(((int64_t)(s->light_rgb[li][2] & 0xff)\n                                           * inten) >> 15);'
            assert old in t, who
            t = t.replace(old, f'                    packed_light=nps64_cbfd_add_light(packed_light,s->light_rgb[{who}],(int32_t){factor});')
        a1 = t.index('                if (litr > 255) litr = 255;')
        b1 = t.index('            }\n            else', a1)
        t = t[:a1] + '                packed_light=_mm_min_epi16(packed_light,_mm_set1_epi32(255));\n                packed_light=_mm_blend_epi16(packed_light,_mm_set1_epi32(255),0xc0);\n                const __m128i colors=_mm_set_epi32(read_u8_n64(rdram,base+15),cb,cg,cr);\n                const __m128i products=_mm_mullo_epi16(colors,packed_light);\n                const __m128i quotient=_mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(products,_mm_set1_epi16(1)),_mm_srli_epi16(products,8)),8);\n                _mm_storeu_si128((__m128i*)&vt->r,_mm_slli_epi32(quotient,16));\n' + t[b1:]
        t = t.replace('int32_t nrm[3], litr, litg, litb, dot;', 'int32_t nrm[3], dot;')
        s = s[:a] + helper + t + s[b:]
        p.write_text(s)
    p = root / 'rdp_emit_rsp.c'
    s = p.read_text()
    if 'nps64_rsp_tri_common' not in s:
        a = s.index('int rsp_tri_write(')
        o = s.index('{', a)
        b = o + 1
        d = 1
        while d:
            d += (s[b] == '{') - (s[b] == '}')
            b += 1
        orig = s[a:b]
        flags = ['s_affine_tex', 's_attr_lowp', 's_d64_lut_sort', 's_keep_degenerate', 's_persp_skip', 's_rs_lut_sort', 's_tri_attr_rs', 's_tri_attr_zboss']
        special = orig.replace('int rsp_tri_write(', 'static int nps64_rsp_tri_standard(', 1)
        for f in flags:
            special = re.sub('\\b' + f + '\\b', '0', special)
        sig = orig[:orig.index('{')]
        wrapper = sig + '{\n    if(!(' + '|'.join(flags) + '))return nps64_rsp_tri_standard(ew,v1c,v2c,v3c,textured,z_buffered,shaded,smooth,tile,level,dx_scale,idy_scale,frac_mask,vcr_bound);\n    return nps64_reference_rsp_tri_write(ew,v1c,v2c,v3c,textured,z_buffered,shaded,smooth,tile,level,dx_scale,idy_scale,frac_mask,vcr_bound);\n}'
        common = special.replace('nps64_rsp_tri_standard', 'nps64_rsp_tri_common', 1)
        co = common.index('{')
        for flag in ['textured', 'z_buffered', 'shaded', 'smooth']:
            common = common[:co] + re.sub('\\b' + flag + '\\b', '1', common[co:])
        wrapper = wrapper.replace('))return nps64_rsp_tri_standard', ')){if(textured&&z_buffered&&shaded&&smooth)return nps64_rsp_tri_common(ew,v1c,v2c,v3c,textured,z_buffered,shaded,smooth,tile,level,dx_scale,idy_scale,frac_mask,vcr_bound);return nps64_rsp_tri_standard')
        wrapper = wrapper.replace('vcr_bound);\n    return nps64_reference', 'vcr_bound); }\n    return nps64_reference')
        s = s[:a] + orig.replace('int rsp_tri_write(', 'int nps64_reference_rsp_tri_write(', 1) + '\n' + special + '\n' + common + '\n' + wrapper + s[b:]
        p.write_text(s)
    direct = Path(__file__).resolve().parents[1] / 'src/hle_cbfd_direct.h'
    shutil.copyfile(direct, root / 'nps64_hle_cbfd_direct.h')
    p = root / 'rdp_emit_frontend.c'
    s = p.read_text()
    old_mvp = 'static int32_t gsp_mvp_readback(int64_t total, int64_t last_int_term)\n{\n    int64_t part = total - (last_int_term << 16);'
    new_mvp = 'static inline int32_t gsp_mvp_readback(int64_t total, int64_t last_int_term)\n{\n    int64_t part = total - (last_int_term << 16);\n    if ((int64_t)(int32_t)total == total && (int64_t)(int32_t)part == part)\n        return (int32_t)total;'
    if old_mvp in s:
        s = s.replace(old_mvp, new_mvp, 1)
    old_s16 = 'static int read_s16_be(const unsigned char *rdram, unsigned int addr)\n{\n    const unsigned short *p = (const unsigned short *)(rdram + (addr ^ RDRAM_S16));\n    int v = (int)*p;\n    if (v & 0x8000) v -= 0x10000;\n    return v;\n}'
    new_s16 = 'static inline int read_s16_be(const unsigned char *rdram, unsigned int addr)\n{\n    return (int)*(const int16_t *)(rdram + (addr ^ RDRAM_S16));\n}'
    if old_s16 in s:
        s = s.replace(old_s16, new_s16, 1)
    old_last3 = '''    vt->rs_ndc2z = rsp_vtx_last_ndc2z();
    vt->rs_pw = rsp_vtx_last_pw();
    vt->rs_outcode = rsp_vtx_last_outcode();'''
    new_last3 = '''    { extern void rsp_vtx_get_last3(int32_t *,int32_t *,int32_t *); rsp_vtx_get_last3(&vt->rs_ndc2z,&vt->rs_pw,&vt->rs_outcode); }'''
    if old_last3 in s:
        s = s.replace(old_last3, new_last3, 1)
    old_mtx = '''        cx = (int64_t)ox * s->combined[0][0] + (int64_t)oy * s->combined[1][0]
           + (int64_t)oz * s->combined[2][0] + (int64_t)s->combined[3][0];
        cy = (int64_t)ox * s->combined[0][1] + (int64_t)oy * s->combined[1][1]
           + (int64_t)oz * s->combined[2][1] + (int64_t)s->combined[3][1];
        cz = (int64_t)ox * s->combined[0][2] + (int64_t)oy * s->combined[1][2]
           + (int64_t)oz * s->combined[2][2] + (int64_t)s->combined[3][2];
        cw = (int64_t)ox * s->combined[0][3] + (int64_t)oy * s->combined[1][3]
           + (int64_t)oz * s->combined[2][3] + (int64_t)s->combined[3][3];'''
    new_mtx = '''        {
            const __m128i m0 = _mm_loadu_si128((const __m128i *)s->combined[0]);
            const __m128i m1 = _mm_loadu_si128((const __m128i *)s->combined[1]);
            const __m128i m2 = _mm_loadu_si128((const __m128i *)s->combined[2]);
            const __m128i m3 = _mm_loadu_si128((const __m128i *)s->combined[3]);
            const __m128i vx = _mm_set1_epi32(ox);
            const __m128i vy = _mm_set1_epi32(oy);
            const __m128i vz = _mm_set1_epi32(oz);
            __m128i c02 = _mm_add_epi64(
                _mm_add_epi64(_mm_mul_epi32(vx, m0), _mm_mul_epi32(vy, m1)),
                _mm_add_epi64(_mm_mul_epi32(vz, m2), _mm_cvtepi32_epi64(_mm_shuffle_epi32(m3, _MM_SHUFFLE(2,0,2,0)))));
            __m128i c13 = _mm_add_epi64(
                _mm_add_epi64(_mm_mul_epi32(vx, _mm_srli_epi64(m0, 32)), _mm_mul_epi32(vy, _mm_srli_epi64(m1, 32))),
                _mm_add_epi64(_mm_mul_epi32(vz, _mm_srli_epi64(m2, 32)), _mm_cvtepi32_epi64(_mm_shuffle_epi32(m3, _MM_SHUFFLE(3,1,3,1)))));
            cx = (int64_t)_mm_cvtsi128_si64(c02);
            cz = (int64_t)_mm_cvtsi128_si64(_mm_srli_si128(c02, 8));
            cy = (int64_t)_mm_cvtsi128_si64(c13);
            cw = (int64_t)_mm_cvtsi128_si64(_mm_srli_si128(c13, 8));
        }'''
    # Restrict SIMD to the main vertex transform, as in accepted 00.29.
    # Reapplying the patch must not also modify gsp_vertex_cbfd snapshots.
    a = s.index('void nps64_gsp_vertex_range(') if 'void nps64_gsp_vertex_range(' in s else s.index('void gsp_vertex(')
    b = function_end(s, a)
    s = s[:a] + s[a:b].replace(old_mtx, new_mtx, 1) + s[b:].replace(new_mtx, old_mtx)
    if '#include "nps64_hle_cbfd_direct.h"' not in s:
        anchor = 'static int nps64_gsp_emit_triangle('
        assert s.count(anchor) == 1
        s = s.replace(anchor, '#include "nps64_hle_cbfd_direct.h"\n' + anchor)
        anchor = '    BridgeVertex v0,v1,v2;int nc;'
        assert s.count(anchor) == 1
        s = s.replace(anchor, anchor + '\n    nc=nps64_cbfd_direct_triangle(s,cmd,a,b,c,textured,z_buffered);\n    if(nc>=0)return nc;')
    if '__attribute__((target("sse4.1"))) void gsp_vertex(' not in s and 'nps64_gsp_vertex_range' not in s:
        # Both native reference and PS4 are x86-64. Keep SSE4.1 local rather
        # than enabling it for the whole reference core.
        anchor = 'void gsp_vertex(GSPState *s, const unsigned char *rdram, unsigned int addr,'
        assert s.count(anchor) == 1
        s = s.replace(anchor, '__attribute__((target("sse4.1"))) ' + anchor, 1)
    p.write_text(s)
    digest = hashlib.sha256(Path(__file__).read_bytes() + direct.read_bytes()).hexdigest()
    stamp = root / '.nps64-geometry-profile'
    if not stamp.exists() or stamp.read_text().strip() != digest:
        # The upstream Makefile does not track these added header dependencies.
        for unit in ['rdp_emit_frontend.o', 'rdp_emit_rsp.o', 'rdp_emit_bridge.o']:
            (root / unit).unlink(missing_ok=True)
        stamp.write_text(digest + '\n')
    print('Prepared exact HLE lighting, standard triangles and CBFD direct path in', root)
if __name__ == '__main__':
    patch(sys.argv[1])
