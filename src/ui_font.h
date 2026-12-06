/* UTF-8 decoding and bounded, little-endian UIF2 bitmap atlas. GPL-2.0-or-later */
#ifndef NPS64_UI_FONT_H
#define NPS64_UI_FONT_H
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define NPS64_UI_GLYPH (48*56+1)
#define NPS64_UI_RECORD (4+4*NPS64_UI_GLYPH+1+16*16)
static inline unsigned nps64_utf8_next(const char **text){
    const unsigned char *s=(const unsigned char *)*text;
    unsigned c=*s++,n=0,min=0;
    if(c<128){*text=(const char *)s;return c;}
    if(c>=0xc2&&c<=0xdf){c&=31;n=1;min=0x80;}
    else if(c>=0xe0&&c<=0xef){c&=15;n=2;min=0x800;}
    else if(c>=0xf0&&c<=0xf4){c&=7;n=3;min=0x10000;}
    else {*text=(const char *)s;return '?';}
    for(unsigned i=0;i<n;i++){
        if((s[i]&0xc0)!=0x80){*text=(const char *)s;return '?';}
        c=(c<<6)|(s[i]&63);
    }
    *text=(const char *)(s+n);
    return c<min||c>0x10ffff||(c>=0xd800&&c<=0xdfff)?'?':c;
}
static inline unsigned nps64_font_u32(const unsigned char *p){return (unsigned)p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;}
static inline unsigned char *nps64_font_load(const char *path){
    FILE *f=fopen(path,"rb");if(!f)return NULL;
    unsigned char head[8],*data=NULL;
    if(fread(head,1,8,f)==8&&!memcmp(head,"UIF2",4)){
        unsigned n=nps64_font_u32(head+4);
        if(n>=96&&n<=8192){
            size_t bytes=8+(size_t)n*NPS64_UI_RECORD;
            data=malloc(bytes);
            if(data){
                memcpy(data,head,8);
                if(fread(data+8,1,bytes-8,f)!=bytes-8||fgetc(f)!=EOF){free(data);data=NULL;}
                if(data)for(unsigned i=0;i<n;i++){
                    const unsigned char *g=data+8+(size_t)i*NPS64_UI_RECORD;
                    if((i&&nps64_font_u32(g)<=nps64_font_u32(g-NPS64_UI_RECORD))||
                       (i<96&&nps64_font_u32(g)!=32+i)||g[4]>48||g[4+NPS64_UI_GLYPH]>48||
                       g[4+2*NPS64_UI_GLYPH]>48||g[4+3*NPS64_UI_GLYPH]>48||g[4+4*NPS64_UI_GLYPH]>16){free(data);data=NULL;break;}
                }
            }
        }
    }
    fclose(f);return data;
}
static inline const unsigned char *nps64_font_record(const unsigned char *font,unsigned c){
    if(c>=32&&c<128)return font+8+(size_t)(c-32)*NPS64_UI_RECORD;
    unsigned lo=96,hi=nps64_font_u32(font+4);
    while(lo<hi){unsigned mid=lo+(hi-lo)/2;const unsigned char *g=font+8+(size_t)mid*NPS64_UI_RECORD;
        unsigned code=nps64_font_u32(g);if(code==c)return g;if(code<c)lo=mid+1;else hi=mid;
    }
    return font+8+('?' -32)*NPS64_UI_RECORD;
}
static inline const unsigned char *nps64_font_glyph(const unsigned char *font,unsigned c,unsigned size){
    return nps64_font_record(font,c)+4+(size<4?size:3)*NPS64_UI_GLYPH;
}
#endif
