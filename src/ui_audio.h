/* One-shot UI effect, consumed only by AudioOut's existing thread. */
/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef NPS64_UI_AUDIO_H
#define NPS64_UI_AUDIO_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef struct {
    const int16_t *samples;size_t frames,position;
    unsigned request,seen,fade;bool active;
    int16_t last[2];
} Nps64UiAudio;
static inline void nps64_ui_audio_request(Nps64UiAudio *s,bool play){
    unsigned r=__atomic_load_n(&s->request,__ATOMIC_RELAXED);
    __atomic_store_n(&s->request,((r+2u)&~1u)|(play?1u:0u),__ATOMIC_RELEASE);
}
static inline void nps64_ui_audio_mix(Nps64UiAudio *s,int16_t *output,size_t frames){
    unsigned request=__atomic_load_n(&s->request,__ATOMIC_ACQUIRE);
    if(request!=s->seen){
        s->seen=request;s->fade=!(request&1u)&&s->active?64:0;
        s->active=(request&1u)&&s->samples&&s->frames;s->position=0;
    }
    if(!s->active&&!s->fade)return;
    for(size_t i=0;i<frames;i++){
        int add[2]={0,0};
        if(s->active){
            for(unsigned c=0;c<2;c++)add[c]=s->last[c]=s->samples[s->position*2+c];
            if(++s->position==s->frames)s->active=false;
        }else if(s->fade){
            for(unsigned c=0;c<2;c++)add[c]=(int)s->last[c]*(int)(s->fade-1)/64;
            s->fade--;
        }else break;
        for(unsigned c=0;c<2;c++){
            int value=(int)output[i*2+c]+add[c];
            output[i*2+c]=(int16_t)(value>32767?32767:value<-32768?-32768:value);
        }
    }
}
#endif
