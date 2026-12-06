#include "ui_audio.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int main(void){
 const int16_t clip[]={1000,-2000,3000,-4000,5000,-6000};Nps64UiAudio s={.samples=clip,.frames=3};
 int16_t out[512],original[512];for(unsigned i=0;i<512;i++)out[i]=original[i]=(int16_t)(i*37-9000);
 nps64_ui_audio_mix(&s,out,256);assert(!memcmp(out,original,sizeof out));
 nps64_ui_audio_request(&s,true);memset(out,0,sizeof out);nps64_ui_audio_mix(&s,out,256);assert(!memcmp(out,clip,sizeof clip));
 for(unsigned i=6;i<512;i++)assert(!out[i]);assert(!s.active);
 nps64_ui_audio_mix(&s,out,256);assert(!memcmp(out,clip,sizeof clip)); // one-shot, no replay
 nps64_ui_audio_request(&s,true);int16_t saturated[]={32760,-32760};nps64_ui_audio_mix(&s,saturated,1);assert(saturated[0]==32767&&saturated[1]==-32768);
 nps64_ui_audio_request(&s,false);memset(out,0,sizeof out);nps64_ui_audio_mix(&s,out,256);assert(out[0]>0&&out[1]<0);for(unsigned i=128;i<512;i++)assert(!out[i]);
 nps64_ui_audio_request(&s,true);memset(out,0,sizeof out);nps64_ui_audio_mix(&s,out,1);assert(out[0]==1000&&out[1]==-2000);
 nps64_ui_audio_request(&s,false);nps64_ui_audio_request(&s,true);memset(out,0,sizeof out);nps64_ui_audio_mix(&s,out,1);assert(out[0]==1000);
 Nps64UiAudio absent={0};nps64_ui_audio_request(&absent,true);memcpy(out,original,sizeof out);nps64_ui_audio_mix(&absent,out,256);assert(!memcmp(out,original,sizeof out));
 puts("PASS UI audio: immediate short effect, one-shot, restart, cancellation fade, saturation, idle/game PCM unchanged and absent asset");return 0;
}
