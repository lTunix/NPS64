/* Menu-only textured console. Rasterized once with depth and 2x coverage;
 * cached layers avoid triangle seams and per-frame mesh rendering. */
#ifndef NPS64_CONSOLE3D_H
#define NPS64_CONSOLE3D_H
#include "console_mesh.h"
#include <stdlib.h>
enum { NPS64_CONSOLE_X=1000,NPS64_CONSOLE_Y=330 };
#define NPS64_CONSOLE_YAW 0.0f
#define NPS64_CONSOLE_PITCH (-.38f)
static uint32_t *nps64_console_layers[2];
static int nps64_console_left,nps64_console_top,nps64_console_width,nps64_console_height;
static bool nps64_console_tried;
static void nps64_console_clear(void){
    free(nps64_console_layers[0]);free(nps64_console_layers[1]);
    nps64_console_layers[0]=nps64_console_layers[1]=NULL;nps64_console_tried=false;
}
static bool nps64_console_prepare(void){
    enum { N=sizeof(nps64_console_mesh)/sizeof(nps64_console_mesh[0]),T=NPS64_CONSOLE_TEX_SIZE };
    const Nps64CartTransform t={cosf(NPS64_CONSOLE_YAW),sinf(NPS64_CONSOLE_YAW),cosf(NPS64_CONSOLE_PITCH),sinf(NPS64_CONSOLE_PITCH),NPS64_CONSOLE_X,NPS64_CONSOLE_Y,140,424,false};
    Nps64ProjVtx projected[N][3];
    float lx=SCREEN_W,ly=SCREEN_H,hx=0,hy=0;
    for(unsigned i=0;i<N;i++)for(unsigned j=0;j<3;j++){
        const float *p=nps64_console_mesh[i].p[j];
        Nps64ProjVtx v=nps64_c3d_proj(&t,p[0],p[1],p[2],p[3],p[4]);projected[i][j]=v;
        lx=fminf(lx,v.sx);ly=fminf(ly,v.sy);hx=fmaxf(hx,v.sx);hy=fmaxf(hy,v.sy);
    }
    int left=(int)fmaxf(0,floorf(lx)),top=(int)fmaxf(0,floorf(ly));
    int width=(int)fminf(SCREEN_W,ceilf(hx))-left,height=(int)fminf(SCREEN_H,ceilf(hy))-top;
    if(width<=0||height<=0)return false;
    size_t samples=(size_t)width*height*4;
    uint32_t *tex=malloc(T*T*sizeof(*tex)),*colors=calloc(samples,sizeof(*colors));
    float *depth=calloc(samples,sizeof(*depth));unsigned char *front=calloc(samples,1);
    uint32_t *layers[2]={calloc((size_t)width*height,4),calloc((size_t)width*height,4)};
    if(!tex||!colors||!depth||!front||!layers[0]||!layers[1]){
        free(tex);free(colors);free(depth);free(front);free(layers[0]);free(layers[1]);return false;
    }
    size_t at=0;
    for(unsigned r=0;r<sizeof(nps64_console_texture_runs)/sizeof(nps64_console_texture_runs[0]);r++){
        unsigned count=nps64_console_texture_runs[r].count;
        if(at+count>T*T){free(tex);free(colors);free(depth);free(front);free(layers[0]);free(layers[1]);return false;}
        for(unsigned k=0;k<count;k++)tex[at++]=nps64_console_texture_runs[r].color;
    }
    if(at!=T*T){free(tex);free(colors);free(depth);free(front);free(layers[0]);free(layers[1]);return false;}
    for(unsigned i=0;i<N;i++){
        const Nps64ProjVtx *v=projected[i];
        float area=nps64_c3d_edge(v[0].sx,v[0].sy,v[1].sx,v[1].sy,v[2].sx,v[2].sy);
        if(area>=-.00001f)continue;
        int x0=(int)fmaxf(left,floorf(fminf(v[0].sx,fminf(v[1].sx,v[2].sx))));
        int x1=(int)fminf(left+width-1,ceilf(fmaxf(v[0].sx,fmaxf(v[1].sx,v[2].sx))));
        int y0=(int)fmaxf(top,floorf(fminf(v[0].sy,fminf(v[1].sy,v[2].sy))));
        int y1=(int)fminf(top+height-1,ceilf(fmaxf(v[0].sy,fmaxf(v[1].sy,v[2].sy))));
        float inv_area=1/area;
        for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++)for(unsigned k=0;k<4;k++){
            float sx=x+(k&1?.75f:.25f),sy=y+(k&2?.75f:.25f);
            float b[3]={nps64_c3d_edge(v[1].sx,v[1].sy,v[2].sx,v[2].sy,sx,sy)*inv_area,
                        nps64_c3d_edge(v[2].sx,v[2].sy,v[0].sx,v[0].sy,sx,sy)*inv_area,0};
            b[2]=1-b[0]-b[1];if(b[0]<-1e-6f||b[1]<-1e-6f||b[2]<-1e-6f)continue;
            float iz=0,u=0,w=0,z=0;
            for(unsigned j=0;j<3;j++){float q=b[j]*v[j].inv_z;iz+=q;u+=q*v[j].u;w+=q*v[j].v;z+=q*nps64_console_mesh[i].p[j][2];}
            size_t index=((size_t)(y-top)*width+x-left)*4+k;
            if(iz<=depth[index])continue;
            depth[index]=iz;
            colors[index]=nps64_c3d_shade(nps64_c3d_sample(tex,T,T,u/iz,w/iz),nps64_console_mesh[i].light);
            /* Only the visible portion in front of the physical slot occludes
             * the inserted connector; hidden/rear triangles never paint over it. */
            front[index]=z/iz<-.10f;
        }
    }
    for(size_t p=0;p<(size_t)width*height;p++)for(unsigned layer=0;layer<2;layer++){
        unsigned r=0,g=0,b=0,n=0;
        for(unsigned k=0;k<4;k++){
            size_t index=p*4+k;uint32_t c=colors[index];
            if(!(c>>24)||(layer&&!front[index]))continue;
            r+=c>>16&255;g+=c>>8&255;b+=c&255;n++;
        }
        if(n)layers[layer][p]=((n*255+2)/4)<<24|(r/n)<<16|(g/n)<<8|b/n;
    }
    free(tex);free(colors);free(depth);free(front);
    nps64_console_left=left;nps64_console_top=top;nps64_console_width=width;nps64_console_height=height;
    nps64_console_layers[0]=layers[0];nps64_console_layers[1]=layers[1];return true;
}
static void nps64_console_draw(uint32_t *fb,bool foreground){
    if(!nps64_console_tried){nps64_console_tried=true;if(!nps64_console_prepare())return;}
    const uint32_t *layer=nps64_console_layers[foreground?1:0];if(!layer)return;
    if(nps64_ui_active()){nps64_ui_image(nps64_console_left,nps64_console_top,nps64_console_width,nps64_console_height,layer,nps64_console_width,nps64_console_height,false);return;}
    for(int y=0;y<nps64_console_height;y++)for(int x=0;x<nps64_console_width;x++){
        uint32_t c=layer[y*nps64_console_width+x];unsigned alpha=c>>24;if(!alpha)continue;
        uint32_t *dst=&fb[(y+nps64_console_top)*SCREEN_W+x+nps64_console_left];
        *dst=alpha==255?c:nps64_c3d_blend(*dst,c,alpha);
    }
}
#endif
