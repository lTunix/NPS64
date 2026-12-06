/* Antialiased cartridge renderer. SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef NPS64_CARTRIDGE3D_H
#define NPS64_CARTRIDGE3D_H
#include "platform.h"
#include "ui_gpu.h"
#include "cartridge_profile.h"
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef Nps64UiVertex Nps64ProjVtx;
static inline uint32_t nps64_c3d_shade(uint32_t c,float l){
    if(l==1.0f)return c;
    l=fmaxf(0,fminf(l,1.35f));uint32_t out=c&0xff000000u;
    for(unsigned s=0;s<24;s+=8)out|=(unsigned)fminf(255,((c>>s)&255)*l)<<s;
    return out;
}
static inline uint32_t nps64_c3d_blend(uint32_t dst,uint32_t src,unsigned a){
    if(a>=255)return 0xff000000u|(src&0xffffffu);
    uint32_t out=0xff000000u;for(unsigned s=0;s<24;s+=8)out|=((((src>>s)&255)*a+((dst>>s)&255)*(255-a)+127)/255)<<s;return out;
}
typedef struct {float ca,sa,cp,sp,cx,cy,scale,floor_y;bool mirror;} Nps64CartTransform;
static inline Nps64ProjVtx nps64_c3d_proj(const Nps64CartTransform *t,float x,float y,float z,float u,float v){
    float xx=x*t->ca+z*t->sa,zz=-x*t->sa+z*t->ca,yy=y*t->cp-zz*t->sp;
    float iz=1/fmaxf(.8f,3.8f+y*t->sp+zz*t->cp);
    float py=t->cy-yy*t->scale*iz*3.8f;if(t->mirror)py=2*t->floor_y-py;
    return (Nps64ProjVtx){t->cx+xx*t->scale*iz*3.8f,py,iz,u,v};
}

static inline float nps64_c3d_edge(float ax,float ay,float bx,float by,float x,float y){return (x-ax)*(by-ay)-(y-ay)*(bx-ax);}
static inline uint32_t nps64_c3d_sample(const uint32_t *tex,int w,int h,float u,float v){
    float x=fmaxf(0,fminf(1,u))*(w-1),y=fmaxf(0,fminf(1,v))*(h-1);
    int ix=(int)x,iy=(int)y,nx=ix+1<w?ix+1:ix,ny=iy+1<h?iy+1:iy;
    unsigned fx=(unsigned)((x-ix)*256),fy=(unsigned)((y-iy)*256);uint32_t c=0;
    uint32_t a=tex[iy*w+ix],b=tex[iy*w+nx],d=tex[ny*w+ix],e=tex[ny*w+nx];
    for(unsigned s=0;s<32;s+=8){unsigned top=((a>>s)&255)*(256-fx)+((b>>s)&255)*fx,bot=((d>>s)&255)*(256-fx)+((e>>s)&255)*fx;c|=((top*(256-fy)+bot*fy+32768)>>16)<<s;}return c;
}
/* Four coverage samples only along the outer quad edges. The internal
 * triangulation diagonal is never blended twice, avoiding dark seams. */
static void nps64_c3d_quad(uint32_t *fb,const Nps64ProjVtx v[4],uint32_t color,float lit,const uint32_t *tex,int tw,int th,bool mirror,float floor_y,float fade_px,float opacity){
    if(nps64_ui_active()){nps64_ui_quad(v,color,lit,tex,tw,th,mirror,floor_y,fade_px,opacity);return;}
    float minx=v[0].sx,maxx=minx,miny=v[0].sy,maxy=miny;
    for(int i=1;i<4;i++){minx=fminf(minx,v[i].sx);maxx=fmaxf(maxx,v[i].sx);miny=fminf(miny,v[i].sy);maxy=fmaxf(maxy,v[i].sy);}
    int x0=(int)fmaxf(0,floorf(minx)),x1=(int)fminf(SCREEN_W-1,ceilf(maxx));
    int y0=(int)fmaxf(mirror?floor_y:0,floorf(miny)),y1=(int)fminf(mirror?fminf(SCREEN_H-1,ceilf(floor_y+fade_px)-1):SCREEN_H-1,ceilf(maxy));
    float area=nps64_c3d_edge(v[0].sx,v[0].sy,v[1].sx,v[1].sy,v[2].sx,v[2].sy);
    if(fabsf(area)<.01f)return;
    float sign=area>0?1:-1,ea[4],eb[4],ec[4],radius[4];
    for(int i=0;i<4;i++){const Nps64ProjVtx *a=&v[i],*b=&v[(i+1)&3];ea[i]=(b->sy-a->sy)*sign;eb[i]=(a->sx-b->sx)*sign;ec[i]=-a->sx*ea[i]-a->sy*eb[i];radius[i]=.25f*(fabsf(ea[i])+fabsf(eb[i]));}
    bool textured=tex&&tw>0&&th>0;float planes[3][3]={{0}};
    if(textured){
        /* Label UVs lie on one planar surface. Build its projective planes
         * once, rather than divide barycentric coordinates for every pixel. */
        float inv=1/area,wa=(v[2].sy-v[1].sy)*inv,wb=(v[1].sx-v[2].sx)*inv;
        float wc=-v[1].sx*wa-v[1].sy*wb;
        float va=(v[0].sy-v[2].sy)*inv,vb=(v[2].sx-v[0].sx)*inv;
        float vc=-v[2].sx*va-v[2].sy*vb;
        for(int k=0;k<3;k++){
            float a=v[0].inv_z*(k==0?v[0].u:k==1?v[0].v:1);
            float b=v[1].inv_z*(k==0?v[1].u:k==1?v[1].v:1);
            float c=v[2].inv_z*(k==0?v[2].u:k==1?v[2].v:1);
            planes[k][0]=wa*(a-c)+va*(b-c);planes[k][1]=wb*(a-c)+vb*(b-c);planes[k][2]=c+wc*(a-c)+vc*(b-c);
        }
    }
    uint32_t solid=nps64_c3d_shade(color,lit);
    for(int y=y0;y<=y1;y++){
        float fade=opacity;if(mirror){float d=y-floor_y;if(d<0||d>=fade_px)continue;float k=1-d/fade_px;fade*=k*k;}
        float edges[4],attrs[3];for(int i=0;i<4;i++)edges[i]=ea[i]*(x0+.5f)+eb[i]*(y+.5f)+ec[i];
        for(int k=0;k<3;k++)attrs[k]=planes[k][0]*(x0+.5f)+planes[k][1]*(y+.5f)+planes[k][2];
        for(int x=x0;x<=x1;x++){
            bool full=true,out=false;float current[4],values[3];
            for(int i=0;i<4;i++){current[i]=edges[i];edges[i]+=ea[i];if(current[i]<-radius[i])out=true;if(current[i]<radius[i])full=false;}
            for(int k=0;k<3;k++){values[k]=attrs[k];attrs[k]+=planes[k][0];}
            if(out)continue;unsigned samples=4;float ox=0,oy=0;
            if(!full){samples=0;
                for(int k=0;k<4;k++){float dx=k&1?.25f:-.25f,dy=k&2?.25f:-.25f;bool in=true;
                    for(int i=0;i<4;i++)if(current[i]+ea[i]*dx+eb[i]*dy<0){in=false;break;}
                    if(in){samples++;ox+=dx;oy+=dy;}}
                if(!samples)continue;ox/=samples;oy/=samples;
            }
            uint32_t c=solid;
            if(textured){
                for(int k=0;k<3;k++)values[k]+=planes[k][0]*ox+planes[k][1]*oy;
                if(values[2]<=0)continue;float reciprocal=1/values[2];
                c=nps64_c3d_shade(nps64_c3d_sample(tex,tw,th,values[0]*reciprocal,values[1]*reciprocal),lit);
            }
            unsigned alpha=(unsigned)fminf(255,fade*(float)samples*.25f*(c>>24));
            if(alpha)fb[y*SCREEN_W+x]=nps64_c3d_blend(fb[y*SCREEN_W+x],c,alpha);
        }
    }
}

/* Convex shell silhouette: sub-row integration gives smooth curved outlines
 * without rendering the source model's 64k printing triangles. */
static void nps64_c3d_polygon(uint32_t *fb,const Nps64ProjVtx *v,int n,uint32_t color,bool mirror,float floor_y,float opacity){
    if(nps64_ui_active()){nps64_ui_polygon(v,n,color,mirror,floor_y,opacity);return;}
    float lo=v[0].sy,hi=lo;for(int i=1;i<n;i++){lo=fminf(lo,v[i].sy);hi=fmaxf(hi,v[i].sy);}
    int y0=(int)fmaxf(mirror?floor_y:0,floorf(lo)),y1=(int)fminf(mirror?fminf(SCREEN_H-1,ceilf(floor_y+92)-1):SCREEN_H-1,ceilf(hi));
    for(int y=y0;y<=y1;y++){
        float left[2]={1e9f,1e9f},right[2]={-1e9f,-1e9f};
        for(int k=0;k<2;k++){float sy=y+.25f+.5f*k;
            for(int i=0;i<n;i++){const Nps64ProjVtx *a=&v[i],*b=&v[(i+1)%n];if((a->sy<=sy&&b->sy>sy)||(b->sy<=sy&&a->sy>sy)){float x=a->sx+(sy-a->sy)*(b->sx-a->sx)/(b->sy-a->sy);left[k]=fminf(left[k],x);right[k]=fmaxf(right[k],x);}}}
        int x0=(int)fmaxf(0,floorf(fminf(left[0],left[1]))),x1=(int)fminf(SCREEN_W-1,ceilf(fmaxf(right[0],right[1])));
        if(x0>x1)continue;
        float fade=opacity;if(mirror){float k=1-(y-floor_y)/92;if(k<=0)continue;fade*=k*k;}
        /* Fill the fully covered interior as a span; sample only its edges. */
        int full_left=(int)fmaxf(x0,fminf(x1+1,ceilf(fmaxf(left[0],left[1]))));
        int full_right=(int)fmaxf(full_left-1,fminf(x1,floorf(fminf(right[0],right[1]))-1));
        unsigned interior_alpha=(unsigned)fminf(255,fade*255);
        uint32_t *row=fb+y*SCREEN_W;
        if(interior_alpha==255){for(int x=full_left;x<=full_right;x++)row[x]=color;}
        else if(interior_alpha){for(int x=full_left;x<=full_right;x++)row[x]=nps64_c3d_blend(row[x],color,interior_alpha);}
        int starts[2]={x0,full_right+1},ends[2]={full_left-1,x1};
        for(int side=0;side<2;side++)for(int x=starts[side];x<=ends[side];x++){
            float coverage=0;for(int k=0;k<2;k++)coverage+=fmaxf(0,fminf(1,right[k]-x)-fmaxf(0,fminf(1,left[k]-x)))*.5f;
            unsigned a=(unsigned)fminf(255,coverage*fade*255);if(a)row[x]=nps64_c3d_blend(row[x],color,a);
        }
    }
}
static inline uint32_t nps64_c3d_shell_color(const char *name){
    if(name&&(strstr(name,"Zelda")||strstr(name,"Majora")||strstr(name,"Ocarina")))return 0xffc49a2c;
    if(name&&strstr(name,"Donkey Kong"))return 0xffc9a828;
    if(name&&strstr(name,"Spider-Man"))return 0xffa63434;
    if(name&&(strstr(name,"Rayman")||strstr(name,"Tonic")))return 0xff3b7a4c;
    return 0xff6b727e;
}
static void nps64_c3d_draw_cartridge(uint32_t *fb,float cx,float cy,float scale,float yaw,float pitch,uint32_t shell,uint32_t accent,const uint32_t *cover,int cw,int ch,bool mirror,float floor_y,float opacity){
    (void)accent;const float depth=.105f;
    const Nps64CartTransform transform={cosf(yaw),sinf(yaw),cosf(pitch),sinf(pitch),cx,cy,scale,floor_y,mirror};
    Nps64ProjVtx front[NPS64_SHELL_POINTS],outer[NPS64_SHELL_POINTS],back[NPS64_SHELL_POINTS];
    for(int i=0;i<NPS64_SHELL_POINTS;i++){float x=nps64_shell_profile[i][0],y=nps64_shell_profile[i][1];
        front[i]=nps64_c3d_proj(&transform,x*.978f,y*.968f,-depth,0,0);
        outer[i]=nps64_c3d_proj(&transform,x,y,-depth+.032f,0,0);
        back[i]=nps64_c3d_proj(&transform,x,y,depth,0,0);}
    if(mirror){float lo=1e9f,hi=-1e9f;
        for(int i=0;i<NPS64_SHELL_POINTS;i++){lo=fminf(lo,fminf(front[i].sy,fminf(outer[i].sy,back[i].sy)));hi=fmaxf(hi,fmaxf(front[i].sy,fmaxf(outer[i].sy,back[i].sy)));}
        if(lo>=floor_y+92 || hi<floor_y)return;
    }
    for(int i=0;i<NPS64_SHELL_POINTS;i++){int j=(i+1)%NPS64_SHELL_POINTS;
        Nps64ProjVtx side[4]={back[j],back[i],outer[i],outer[j]},bevel[4]={outer[j],outer[i],front[i],front[j]};
        float dx=nps64_shell_profile[j][0]-nps64_shell_profile[i][0],dy=nps64_shell_profile[j][1]-nps64_shell_profile[i][1];
        float len=sqrtf(dx*dx+dy*dy),light=.69f+(len>0?dx/len*.15f:0);
        float area=nps64_c3d_edge(side[0].sx,side[0].sy,side[1].sx,side[1].sy,side[2].sx,side[2].sy);
        if((mirror?area>0:area<0))nps64_c3d_quad(fb,side,shell,light,NULL,0,0,mirror,floor_y,92,opacity);
        nps64_c3d_quad(fb,bevel,shell,light+.30f,NULL,0,0,mirror,floor_y,92,opacity);
    }
    nps64_c3d_polygon(fb,front,NPS64_SHELL_POINTS,nps64_c3d_shade(shell,.99f),mirror,floor_y,opacity);
    /* Molded vertical grip seams and connector recess. */
    for(int k=0;k<3;k++){
        float x0=k==2?-.40f:(k? .52f:-.526f),x1=k==2?.40f:x0+.006f;
        float y0=k==2?-.443f:-.38f,y1=k==2?-.407f:.32f;
        Nps64ProjVtx q[4]={nps64_c3d_proj(&transform,x0,y1,-depth-.002f,0,0),nps64_c3d_proj(&transform,x1,y1,-depth-.002f,1,0),nps64_c3d_proj(&transform,x1,y0,-depth-.002f,1,1),nps64_c3d_proj(&transform,x0,y0,-depth-.002f,0,1)};
        nps64_c3d_quad(fb,q,k==2?0xff272b30:0xff444950,1,NULL,0,0,mirror,floor_y,92,opacity*.65f);
    }
    float w=.488f,h=.288f,mid=-.025f;
    for(int layer=0;layer<2;layer++){
        float ww=w,hh=h;if(layer&&cover&&cw>0&&ch>0){float ratio=(float)cw/ch;if(ratio>ww/hh)hh=ww/ratio;else ww=hh*ratio;}
        Nps64ProjVtx q[4]={nps64_c3d_proj(&transform,-ww,mid+hh,-depth-.004f-layer*.001f,0,0),nps64_c3d_proj(&transform,ww,mid+hh,-depth-.004f-layer*.001f,1,0),nps64_c3d_proj(&transform,ww,mid-hh,-depth-.004f-layer*.001f,1,1),nps64_c3d_proj(&transform,-ww,mid-hh,-depth-.004f-layer*.001f,0,1)};
        nps64_c3d_quad(fb,q,0xff191d24,1,layer?cover:NULL,cw,ch,mirror,floor_y,92,opacity);
    }
}
#endif
