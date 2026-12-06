/* Bounded UTF-8 decoding shared by file names and UI text. GPL-2.0-or-later */
#ifndef NPS64_UTF8_H
#define NPS64_UTF8_H
#include <stddef.h>
#include <string.h>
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
static inline void nps64_utf8_sanitize(char *text){
    const char *read=text;char *write=text;
    while(*read){
        const char *start=read;unsigned c=nps64_utf8_next(&read);size_t n=(size_t)(read-start);
        if(c<32||(c>=127&&c<160)||(c=='?'&&(*start!='?'||n!=1)))*write++='?';
        else {memmove(write,start,n);write+=n;}
    }
    *write=0;
}
#endif
