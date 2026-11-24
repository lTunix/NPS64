#include "cartridge3d.h"
#include "console3d.h"
#include <assert.h>
#include <stdio.h>
static uint32_t a[SCREEN_W*SCREEN_H],b[SCREEN_W*SCREEN_H];
static uint32_t pixel(int x,int y){
    y+=NPS64_CONSOLE_Y-285;
    assert(x>=nps64_console_left&&x<nps64_console_left+nps64_console_width);
    assert(y>=nps64_console_top&&y<nps64_console_top+nps64_console_height);
    return nps64_console_layers[0][(y-nps64_console_top)*nps64_console_width+x-nps64_console_left];
}
int main(void){
    for(unsigned i=0;i<SCREEN_W*SCREEN_H;i++){a[i]=0xff102030;b[i]=0xffe0d0c0;}
    nps64_console_draw(a,false);assert(nps64_console_layers[0]&&nps64_console_layers[1]);
    assert(nps64_console_left>=48&&nps64_console_top>=90);
    assert(nps64_console_left+nps64_console_width<=SCREEN_W-48);
    assert(nps64_console_top+nps64_console_height>=420&&nps64_console_top+nps64_console_height<=424);
    /* Level, centered view: the console's outer silhouette is symmetric. */
    assert(abs(2*NPS64_CONSOLE_X-2*nps64_console_left-nps64_console_width)<=2);
    /* Solid front panels must not reveal background at triangle joins. */
    for(int y=306;y<331;y++)for(int x=910;x<1090;x++)assert(pixel(x,y)>>24==255);
    unsigned logo=0,ports=0;
    for(int y=295;y<335;y++)for(int x=960;x<1040;x++){
        uint32_t c=pixel(x,y);if((c>>8&255)>80&&(c>>8&255)>(c>>16&255)+30)logo++;
    }
    for(int y=340;y<373;y++)for(int x=870;x<1130;x++){
        uint32_t c=pixel(x,y);if((c&255)>170&&(c>>8&255)>170&&(c>>16&255)>170)ports++;
    }
    assert(logo>15&&ports>30); /* Original UV material, not flat mesh colors. */
    size_t n=(size_t)nps64_console_width*nps64_console_height;
    for(size_t i=0;i<n;i++)assert((nps64_console_layers[1][i]>>24)<=(nps64_console_layers[0][i]>>24));
    nps64_console_draw(b,false);
    for(int y=306;y<331;y++)for(int x=910;x<1090;x++)assert(a[(y+NPS64_CONSOLE_Y-285)*SCREEN_W+x]==b[(y+NPS64_CONSOLE_Y-285)*SCREEN_W+x]);
    nps64_console_clear();assert(!nps64_console_layers[0]&&!nps64_console_layers[1]);
    for(unsigned i=0;i<SCREEN_W*SCREEN_H;i++)b[i]=0xff102030;
    nps64_console_draw(b,false);assert(!memcmp(a,b,sizeof a));nps64_console_clear();
    puts("PASS console: centered silhouette, screen margins, opaque triangle joins, original logo/ports material, visible foreground, deterministic cache rebuild");
}
